"""Check ESP8266 values budgets on the host with production OpenTherm fields.

ArduinoJson 6 uses a 16-byte VariantSlot on the 32-bit ESP8266 ABI. The host
uses larger slots. Convert the actual host pool usage to the target slot size;
this checks the JSON capacity, not the free heap or allocation on a real board.
"""
from configparser import ConfigParser
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
source = (root / 'src/module/opentherm.h').read_text()
base = (root / 'src/base/base_module.h').read_text()
pre = (root / 'src/base/base_module_pre.h').read_text()
json_src = root / '.pio/libdeps/wemos_d1_mini_opentherm/ArduinoJson/src'


def section(text, start, end):
    first = text.index(start)
    return text[first:text.index(end, first)]


def method(signature):
    start = source.index('  ' + signature)
    end = source.index('\n  }', start) + len('\n  }')
    return source[start:end].replace(' override', '') + '\n'


# Check the real platform configuration and C++ preprocessor branches.
ini = ConfigParser(interpolation=None)
ini.read(root / 'platformio.ini')
profiles = {'nodemcu'}
while True:
    children = {env[4:] for env in ini.sections() if env.startswith('env:')
                and ini[env].get('extends', '') in {f'env:{p}' for p in profiles}}
    if children <= profiles:
        break
    profiles.update(children)
budget = section(pre, '#ifdef ESP32\n// Keep enough room', '#ifdef WEB_VALUES_STATIC_BUFFER')
for profile in sorted(profiles):
    expected = 5120 if profile == 'wemos_d1_mini_opentherm' else 4096
    flags = ini[f'env:{profile}'].get('build_flags', '')
    include = []
    if '-include ' in flags:
        include = ['-include', flags.split('-include ', 1)[1].split()[0]]
    code = '#include <cstddef>\n' + budget + f'\nstatic_assert(WEB_VALUES_PAGE_CAPACITY == {expected});\n'
    run(['g++', '-std=c++17', '-DESP8266', *include, '-fsyntax-only', '-x', 'c++', '-'],
        input=code, text=True, cwd=root, check=True)
    print(f'{profile}: page capacity {expected} bytes', flush=True)

assert profiles == {'nodemcu', 'didgi_clock', 'didgi_big_clock', 'wemos_d1_mini_opentherm'}

# The ESP32 default and an existing profile override must remain unchanged.
for include, expected in [([], 24576), (['-DWEB_VALUES_PAGE_CAPACITY=4096'], 4096)]:
    code = '#include <cstddef>\n' + budget + f'\nstatic_assert(WEB_VALUES_PAGE_CAPACITY == {expected});\n'
    run(['g++', '-std=c++17', '-DESP32', *include, '-fsyntax-only', '-x', 'c++', '-'],
        input=code, text=True, cwd=root, check=True)
print('ESP32: default and profile override unchanged', flush=True)

# Extract the actual value tree, strings, readings and readback rules. Replace
# only Arduino String operations with equivalent host operations.
code = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <set>
#include <sstream>
#include <string>
using String = std::string;
using std::isfinite;
uint32_t millis() { return 2000; }
String fixed2(float value) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(2) << value;
  return out.str();
}
'''
code += section(source, 'struct OTReading', 'class OpenThermModel')
code += 'struct Model {\n  String name = "OpenTherm", url = "opentherm";\n'
code += section(source, '  uint32_t exchange_stamp', '  float onlineFlag')
code += section(source, '  OTReading readings[', '  static const uint8_t reading_count')
code += section(source, '  uint8_t cursor =', '  String writeText(')
for signature in ('bool connected()', 'int16_t currentFaultCode()', 'static String faultCodeText(',
                  'float onlineFlag(', 'void control(', 'void val(', 'String writeText(', 'float decode('):
    code += method(signature)
code += '};\n'
code += section(base, 'void normalizeValueTree(JsonVariant value)', 'bool valueTreeHasCode(')
code = (code.replace('String(code)', 'std::to_string(code)')
        .replace('String(result.echoed / 256.0f, 2)', 'fixed2(result.echoed / 256.0f)')
        .replace('type.replace(".didgi", ".digital");', '''
          for (size_t i = 0; (i = type.find(".didgi", i)) != String::npos; i += 8)
            type.replace(i, 6, ".digital");'''))
code += r'''
size_t slotCount(JsonVariantConst value) {
  size_t count = 0;
  if (value.is<JsonArrayConst>()) {
    for (JsonVariantConst item : value.as<JsonArrayConst>()) count += 1 + slotCount(item);
  } else if (value.is<JsonObjectConst>()) {
    for (JsonPairConst item : value.as<JsonObjectConst>()) count += 1 + slotCount(item.value());
  }
  return count;
}

size_t esp8266Size(JsonDocument &doc) {
  const size_t slots = slotCount(doc.as<JsonVariantConst>());
  const size_t hostSlot = JSON_ARRAY_SIZE(1);
  assert(hostSlot >= 16 && doc.memoryUsage() >= slots * hostSlot);
  // No slots are removed in OpenTherm normalization. Keep all allocated
  // strings, including any previous strings still allocated in the pool.
  size_t bytes = doc.memoryUsage() - slots * hostSlot + slots * 16;
  return (bytes + 3) & ~size_t(3);
}

int main() {
  Model model;
  model.status_stamp = model.exchange_stamp = model.enable_stamp = model.supply_stamp = 1000;
  model.ch_enable = model.dhw_set = model.modulation_set = true;
  model.dhw_bounds_received = true;
  model.dhw_bounds = (60 << 8) | 30;
  model.supply = 80;
  model.dhw = 60;
  model.modulation = 100;
  for (auto &reading : model.readings) {
    reading.stamp = 1000;
    reading.raw = 0xffff;
  }
  const uint16_t setpoint[] = {80 * 256, 100 * 256, 60 * 256};
  size_t maxBefore = 0, maxAfter = 0;
  // Independent fresh, stale, negative and different positive readbacks.
  // Include mutually different texts to exercise string deduplication.
  for (unsigned combination = 0; combination < 64; ++combination) {
    unsigned state = combination;
    for (unsigned i = 0; i < 3; ++i) {
      unsigned kind = state % 4;
      state /= 4;
      auto &result = model.write_results[i];
      result.stamp = kind == 0 ? 0 : 1000;
      result.requested = setpoint[i];
      result.echoed = kind == 3 ? 0xffff : setpoint[i];
      result.acknowledged = kind >= 2;
    }
    DynamicJsonDocument doc(16384);
    model.val(doc);
    assert(!doc.overflowed());
    maxBefore = std::max(maxBefore, esp8266Size(doc));
    normalizeValueTree(doc.as<JsonVariant>());
    assert(!doc.overflowed() && doc.size() == 1);
    JsonArray data = doc[0]["data"].as<JsonArray>();
    assert(doc[0]["title"] == "OpenTherm" && doc[0]["href"] == "/#opentherm");
    assert(data.size() == 43);
    std::set<String> codes, readbacks;
    for (JsonObject item : data) {
      assert(item.containsKey("val") && item.containsKey("code"));
      const char *type = item["type"];
      assert(type && !strstr(type, ".didgi"));
      codes.insert(item["code"].as<String>());
      if (item.containsKey("readback_code")) {
        assert(item["readback"].as<String>().size());
        readbacks.insert(item["readback_code"].as<String>());
      }
    }
    for (const auto &reading : model.readings)
      assert(codes.count(model.url + "." + reading.key));
    assert(codes.size() == 43 && readbacks.size() == 3);
    maxAfter = std::max(maxAfter, esp8266Size(doc));
  }
  printf("OpenTherm: estimated target pool before normalization %zu, after %zu bytes (64 states)\n",
         maxBefore, maxAfter);
  assert(maxBefore > 4096 && maxAfter > 4096 && maxAfter <= 5120);
}
'''
with TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'test'
    run(['g++', '-std=c++17', '-I', str(json_src), '-x', 'c++', '-', '-o', str(exe)],
        input=code, text=True, check=True)
    run([str(exe)], check=True)

print('PASS: ESP8266 page capacities and maximum OpenTherm JSON estimate; hardware heap not tested.')
