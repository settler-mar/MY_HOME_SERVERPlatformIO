"""Host boot of the actual water filter rule defaults, compact LOCAL_ADDRESS_ID."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from test_resender_dispatch import ROOT, part, program

SRC = ROOT / 'src'
BASE = SRC / 'module/reSender/base.h'
GROUP = SRC / 'module/resender.h'

TEST = r'''
void verify(ReSender &group, JsonArrayConst defaults) {
  assert(!group.unsupportedStoredRules && !group.cycleBlocked && group.nextSlot==10);
  const byte types[]={11,12,14,12,14,10,9,1,1,1};
  unsigned count=0;
  for(auto *r=group.model; r; r=r->next()) {
    assert(count<10 && r->enabled() && r->getIndex()==count && r->getType()==types[count]);
    assert(r->getAddr()==defaults[count]["addr"].as<String>() && RuleSlots::positional(r,count));
    if(r->getType()==9) {
      const auto &slots=static_cast<RSInterruptsModel*>(r)->channels;
      assert(slots.count==9 && slots.next==9);
      for(byte i=0;i<9;i++) assert(slots.ids[i]==i);
    }
    count++;
  }
  assert(count==10);
}
int main() {
  DynamicJsonDocument defaults(10000);
  const String raw=RESENDER_DEFAULT_CONFIG;
  assert(SignalStore::read(defaults,raw) && defaults.size()==10);
  ReSender fresh;
  fresh.load();
  verify(fresh,defaults.as<JsonArrayConst>());
  assert(stored.empty() && !writes);
  String withSlots;
  assert(RuleSlots::encode(withSlots,"rewriter-0",raw,fresh.model,fresh.nextSlot));
  delete fresh.model;
  ReSender saved;
  stored=withSlots;
  saved.load();
  verify(saved,defaults.as<JsonArrayConst>());
  assert(stored==withSlots && !writes);
  // Dispatch actual sensor addresses. Pass captured local publications to their consumers.
  const auto readValue=[](const std::vector<String>& list, String address) -> String {
    address += "=";
    for(const auto &entry:list)
      if(entry.find(address)==0) return entry.substr(address.length());
    assert(false); return "";
  };
  calls.clear(); publications.clear();
  ReSenderDataIn(saved.model,defaults[0]["addr"].as<String>(),"1.65");
  const String temp=readValue(publications,"rewriter-0-11:id=0");
  const String valid=readValue(publications,"rewriter-0-11:id=0.valid");
  assert(valid=="1" && std::isfinite(StringToFloat(temp)));
  ReSenderDataIn(saved.model,"lrewriter-0-11:id=0",temp);
  assert(readValue(calls,defaults[7]["param"]["addr_out"].as<String>())==temp);
  for(unsigned index : {1U,3U}) {
    calls.clear(); publications.clear();
    ReSenderDataIn(saved.model,defaults[index]["addr"].as<String>(),"1.65");
    const String rawCode=String("rewriter-0-12:id=")+String((int)index);
    const String tds=readValue(publications,rawCode);
    assert(std::isfinite(StringToFloat(tds)));
    ReSenderDataIn(saved.model,String("l")+rawCode,tds);
    const String trimCode=String("rewriter-0-14:id=")+String((int)index+1);
    const String filtered=readValue(publications,trimCode);
    assert(fabs(StringToFloat(filtered)-StringToFloat(tds))<0.01);
    ReSenderDataIn(saved.model,String("l")+trimCode,filtered);
    assert(readValue(calls,defaults[index==1?8:9]["param"]["addr_out"].as<String>())==filtered);
  }
  assert(stored==withSlots && !writes);
  delete saved.model;
  std::cout<<"Water filter: 10/10 actual rules, 9/9 channels, boot/restore, NTC/TDS chains PASS\n";
}
'''


def water_program():
    config = (SRC / 'configs/wather_filter.h').read_text()
    defaults = next(line for line in config.splitlines() if line.startswith('#define RESENDER_DEFAULT_CONFIG '))
    flags = '\n'.join(('#define LOCAL_ADDRESS_ID', '#define WATHER_FILTER_SIGNAL_MIGRATION', '#define VCC 3.3f',
        '#define RESENDER_DISABLE_SWITCH_RULES', '#define RESENDER_DISABLE_CALC_RULES',
        '#define RESENDER_DISABLE_ADVANCED_RULES', defaults)) + '\n'
    host = program(SRC).split('#define CaseReSenderModule')[0]
    host = host.replace('  int toInt() const', '''  String(float v, int digits=2) { char b[80]; snprintf(b,sizeof(b),"%.*f",digits,double(v)); assign(b); }
  void remove(size_t offset, size_t count=std::string::npos) { erase(offset,count); }
  int toInt() const''')
    host = host.replace('void to_debug(int, const char*) {}', '''void to_debug(int, const char*) {}
void to_debug(int, const char*, const String&) {}''')
    host = host.replace('void ModelSetLocalStart(String, String) {}', '''std::vector<String> publications;
void ModelSetLocalStart(String code, String value) { publications.push_back(code+"="+value); }
void ModelSetLocalStart(String code, int value) { ModelSetLocalStart(code,String(value)); }
void ModelSetLocalStart(String code, float value) { ModelSetLocalStart(code,String(value)); }''')
    group_host = r'''
struct ReSender {
  ReSenderMod *model = nullptr;
  bool ruleCycle=false, cycleBlocked=false, slotFull=false, unsupportedStoredRules=false;
  uint16_t nextSlot=0;
  String url="rewriter-0";
  bool init(JsonArray&,const String* = nullptr,JsonArrayConst = JsonArrayConst(),bool = false,const byte* = nullptr);
  void load();
  bool checkStoredTypes(JsonArrayConst);
  bool saveRules(const String&,bool*) { assert(false); return false; }
};
'''
    return ''.join((flags, host, '\nusing std::isfinite;\n', (BASE.parent / 'rule_types.h').read_text().replace('#pragma once', ''),
        *((BASE.parent / f'{name}.h').read_text() for name in ('interrupts', 'diferent', 'ntc', 'tds', 'trim_mean')),
        part(BASE, 'static ReSenderMod* createReSenderRule', 'ReSenderMod::ReSenderMod('), group_host,
        (BASE.parent / 'slots.h').read_text().replace('#pragma once', ''),
        part(SRC / 'base/config_f.h', 'inline bool loadJsonFile', '// Compare the serialized stream'),
        part(GROUP, 'static bool availableRuleTypes(', 'bool ReSender::rejectUnsupportedRules()'),
        part(GROUP, 'bool ReSender::init(', 'void ReSender::loop('),
        part(GROUP, '#ifdef WATHER_FILTER_SIGNAL_MIGRATION\n// Only the original filter layout', 'bool ReSender::save('),
        BASE.read_text()[BASE.read_text().index('void ReSenderVal(ReSenderMod *r, JsonDocument &root)'):],
        TEST))

if __name__ == '__main__':
    with TemporaryDirectory() as folder:
        binary = Path(folder) / 'water_boot'
        subprocess.run(['g++', '-std=c++11', '-I', ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=water_program(), text=True, check=True)
        subprocess.run([binary], check=True, timeout=10)
