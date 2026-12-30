"""Check the standalone water filter profile and its actual publication routes."""
from pathlib import Path
import json
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
PROFILE = ROOT / 'src/configs/wather_filter.h'
DISABLED = ('MQTT_CLIENT', 'HA_DISCOVERY', 'TIME_C', 'CRONE_NAME', 'LOGS')


def section(path, start, end):
    source = path.read_text()
    first = source.index(start)
    return source[first:source.index(end, first)]


def main():
    with TemporaryDirectory() as folder:
        temp = Path(folder)
        (temp / 'sdkconfig.h').touch()
        flags = ['g++', '-std=c++11', '-x', 'c++', '-I', str(temp),
                 '-include', str(PROFILE), *('-D' + key for key in DISABLED)]
        macros = subprocess.check_output([*flags, '-dM', '-E', '-'], input='', text=True)
        definitions = macros.splitlines()
        macros = {}
        for line in definitions:
            _, key, *value = line.split(maxsplit=2)
            macros[key] = value[0] if value else ''
        for key in (*DISABLED, 'RESENDER_OUTPUTS'):
            assert key not in macros, key
        for key in ('ANALOG_PINS', 'DIDGI_PINS', 'COUNTER_PINS',
                    'COUNTER_ADDR_COUNTER', 'COUNTER_ADDR_RECALC', 'COUNTER_ADDR_RATE',
                    'COUNTER_ADDR_RATE_RAW', 'ADS1115_ADDR', 'ADS1115_MODE',
                    'WATHER_FILTER_SIGNAL_MIGRATION', 'RESENDER',
                    'RESENDER_DISABLE_SWITCH_RULES', 'RESENDER_DISABLE_CALC_RULES',
                    'RESENDER_DISABLE_ADVANCED_RULES'):
            assert key in macros, key
        rules = json.loads(macros['RESENDER_DEFAULT_CONFIG'].split('R"json(')[1].rsplit(')json"', 1)[0])
        assert [rule['type'] for rule in rules] == [11,12,14,12,14,10,9,1,1,1]
        assert len(rules[6]['param']['values_out']) == 9
        assert all(rule['param']['addr_out'][0] == -702 for rule in rules[7:])

        source = r'''
#include <cassert>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
using byte = unsigned char;
struct String : std::string {
  using std::string::string;
  String(std::string s) : std::string(std::move(s)) {}
  String(byte v) : std::string(std::to_string(v)) {}
  String substring(size_t i) const { return substr(i); }
};
struct SignalAddress {
  enum class Route : char { Unknown=0, Local='l', Mqtt='m', Narodmon='n', Module='e' };
''' + section(ROOT / 'src/base/signal_address.h', 'static Route route(const String &source)',
              '  static bool valid(') + r'''
};
std::vector<std::string> seen;
void ModelSetLocalStart(String addr, String val, uint32_t key=0) {
  seen.push_back(addr + "=" + val + ":" + std::to_string(key));
}
void ModelSetLocalStart(String addr, String val, String base, byte j) {
  seen.push_back(addr + "=" + val + ":" + base + ":" + std::to_string(j));
}
''' + section(ROOT / 'src/base/base_module.h', 'void pub_value(String addr, byte j, String val, uint32_t key)\n{',
              'void pub_value(String addr, unsigned int val)') + section(
                  ROOT / 'src/base/base_module.h', 'void pub_value_retained(String addr, String val)\n{',
                  'void pub_value_retained(String addr, double val)') + r'''
int main() {
  pub_value("mmy_home/osmosis/temperature",255,"21",0);
  pub_value("mmy_home/osmosis/water/in_flow",0,"3",0);
  pub_value_retained("mmy_home/osmosis/water/in_total","20");
  pub_value("",255,"ignored",0);
  assert(seen.empty());
  pub_value("lcounter-23.reacalc",255,"20",123);
  pub_value("lcounter-23.rate",255,"3",0);
  pub_value("lrewriter-0-9:id=6",1,"21",0);
  pub_value_retained("lrewriter-0-11:id=0","21");
  assert(seen.size()==4);
  assert(seen[0]=="counter-23.reacalc=20:123");
  assert(seen[1]=="counter-23.rate=3:0");
  assert(seen[2]=="rewriter-0-9:id=6.1=21:rewriter-0-9:id=6:1");
  assert(seen[3]=="rewriter-0-11:id=0=21:0");
}
'''
        binary = temp / 'standalone'
        subprocess.run([*flags, '-', '-o', str(binary)], input=source, text=True, check=True)
        subprocess.run([binary], check=True, timeout=10)
        print('Standalone profile: 5 modules off, 10 rules and ADC/Counter retained; local routing PASS, MQTT silent PASS')


if __name__ == '__main__':
    main()
