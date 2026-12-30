"""Host regression for optional ReSender types. No device access."""
from itertools import product
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_resender_dispatch import ROOT, part, program
from test_resender_group import HTTP

MODULE = ROOT / 'src/module/resender.h'
BASE = ROOT / 'src/module/reSender/base.h'
MASK = BASE.parent / 'rule_types.h'
GROUPS = {
    'RESENDER_DISABLE_SWITCH_RULES': (2, 4, 5, 7, 8),
    'RESENDER_DISABLE_CALC_RULES': (3, 6, 13),
    'RESENDER_DISABLE_ADVANCED_RULES': (15, 16),
}


def test_factory(temp):
    source = f'#include "{MASK}"\n#include <cassert>\n#include <new>\n#include <string>\n'
    source += 'using String = std::string; using byte = unsigned char;\n'
    source += 'struct ReSenderMod { byte type; ReSenderMod(String, byte, byte t): type(t) {} virtual ~ReSenderMod() {} };\n'
    for name in ('RSInvertModel RSMinMaxModel RSTrigerModel RSFadeModel RSFormulaModel RSCaseModel '
                 'RSMorzeModel RSInterruptsModel RSDiferent RSNTCModel RSTDSModel RSAverageModel '
                 'RSTrimMeanModel RSEventModel RSLogicModel').split():
        source += f'struct {name}: ReSenderMod {{ using ReSenderMod::ReSenderMod; }};\n'
    source += part(BASE, 'static ReSenderMod* createReSenderRule', '#define CaseReSenderModule')
    source += '''
int main() {
  for (unsigned type=0; type<=17; ++type) {
    const bool enabled = type && type<=16 && (EXPECTED & (1U<<(type-1)));
    assert(resenderSupportsType(type) == enabled);
    ReSenderMod* rule = createReSenderRule("la", 0, type);
    assert(!!rule == enabled);
    if (rule) { assert(rule->type == type); delete rule; }
  }
}
'''
    for selected in product((False, True), repeat=len(GROUPS)):
        args = []
        expected = 0xffff
        for enabled, (macro, types) in zip(selected, GROUPS.items()):
            if enabled:
                args += ['-D' + macro]
                for value in types:
                    expected &= ~(1 << (value - 1))
        binary = temp / 'factory'
        subprocess.run(['g++', '-std=c++11', *args, '-DEXPECTED=' + str(expected), '-x', 'c++', '-', '-o', binary],
                       input=source, text=True, check=True)
        subprocess.run([binary], check=True)
    print('ReSender rule mask and factory: 8/8 combinations PASS')


def test_handlers(temp):
    # Use the same memory FS and ArduinoJson as the other ReSender host tests.
    source = program(ROOT / 'src').split('int main()')[0]
    source = f'#include "{MASK}"\n' + source
    source = source.replace('bool saveRules(', 'bool unsupportedStoredRules; bool checkStoredTypes(JsonArrayConst); '
                            'bool rejectUnsupportedRules(); void load(); bool config_http_root(); '
                            'bool config_http_editor(); bool saveRules(')
    source = source.replace('bool ReSender::init(', part(MODULE, 'static bool availableRuleTypes(',
                            'bool ReSender::checkStoredTypes(') + 'bool ReSender::init(', 1)
    source += HTTP.replace('struct Server {', '''
enum {HTTP_GET, HTTP_POST};
struct Server {
  int verb;
  int method() { return verb; }
  void sendHeader(const char*, const char*) {}
  String arg(String key) {
    for (const auto &item:fields) if (item.first == key) return item.second;
    return "";
  }
''')
    source += '''
void to_debug(int, const char*, const String&) {}
bool loadJsonFile(const String&, JsonDocument &root) { return readStored(root); }
'''
    source += part(MODULE, 'bool ReSender::checkStoredTypes(', 'bool ReSender::init(').replace('\n#endif\n', '\n')
    source += part(MODULE, 'void ReSender::load()', 'bool ReSender::save(')
    source += part(MODULE, 'bool ReSender::canReplaceGroup(', 'void ReSender::configJson()')
    source += r'''
int main() {
  const String first = R"([{"type":1,"addr":"la","param":{"addr_out":"lb"}}])";
  const String blocked = R"([{"type":1,"addr":"la","param":{"addr_out":"lb"}},{"type":2,"addr":"lc","param":{"addr_out":"ld"}}])";
  const auto request = [](ReSender &group, int method, Fields fields, int status) {
    server.fields=fields; server.verb=method; server.status=0;
    assert(group.config_http_root() && server.status==status);
  };
  ReSender group{};
  stored=blocked;
  group.load();
  assert(group.unsupportedStoredRules && !group.model && stored==blocked && !writes);
  request(group,HTTP_GET,{},409);
  assert(server.response.find("Original rules preserved")!=String::npos);
  request(group,HTTP_POST,{{"id","rewriter-0"}},409);
  request(group,HTTP_POST,{{"editor","1"},{"editor_before",blocked},{"editor_after",first}},409);
  assert(stored==blocked && !writes);
  ReSender current{};
  stored=first;
  current.load();
  assert(!current.unsupportedStoredRules && current.model && current.model->getType()==1);
  request(current,HTTP_GET,{},200);
  DynamicJsonDocument reply(2048);
  assert(!deserializeJson(reply,server.response) && reply["rs_types"]==0x2f01 && reply["mode_type"][0]==1);
  request(current,HTTP_POST,{{"id","rewriter-0"},{"rs_revision",ruleRevision(current.url)},
    {"mode","la"},{"mode_type","2"},{"mode_param","{}"}},400);
  request(current,HTTP_POST,{{"editor","1"},{"editor_before",first},{"editor_after",blocked}},400);
  assert(stored==first && !writes && current.model->getType()==1);
  delete current.model;
}
'''
    include = ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src'
    binary = temp / 'handlers'
    subprocess.run(['g++', '-std=c++11', '-DESP32', *['-D'+m for m in GROUPS], '-I', include,
                    '-x', 'c++', '-', '-o', binary], input=source, text=True, check=True)
    subprocess.run([binary], check=True)
    print('ReSender restricted loader and both HTTP editors: PASS')


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        test_factory(Path(tmp))
        test_handlers(Path(tmp))
