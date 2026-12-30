"""Проверка селекторов HA Discovery без сети и плат."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
JSON = ROOT / '.pio/libdeps/wather_filter/ArduinoJson/src'

TEST = r'''
int main() {
  DynamicJsonDocument doc(4096);
  const char *legacy = R"([
    {"target":"path","code":"counter-39.rate","mqtt":"prefix/counter-39.rate","group":"separate"},
    {"target":"device","code":"counter-39","group":"custom"},
    {"target":"device_paths","code":"counter-39","paths":[
      {"path":"rate","component":"sensor"},
      {"path":"counter-39.rate_raw","component":"sensor"},
      {"path":"other","component":"binary_sensor"}]},
    {"target":"path","code":"external/object","mqtt":"lgpio.00"},
    {"target":"path","code":"gpio.00","mqtt":"lpanel.pressure","object_id":"legacy","unique_id":"keep"},
    {"target":"path","code":"my_485.dev3.open","mqtt":"ltds_in","component":"sensor","enabled":false}
  ])";
  assert(!deserializeJson(doc, legacy));
  String before; serializeJson(doc, before);
  using namespace HA_PublicationAddress;
  assert(normalize(doc.as<JsonVariant>(), false));
  assert(doc[0]["code"] == LocalAddress::parseAddress("counter-39.rate", true));
  assert(doc[1]["code"] == "counter-39");
  assert(doc[2]["paths"][0]["path"][0] == LocalAddress::parseAddress("counter-39.rate", true));
  assert(doc[2]["paths"][1]["path"] == LocalAddress::parseAddress("counter-39.rate_raw", true));
  assert(doc[2]["paths"][2]["path"] == "other");
  assert(doc[3]["code"] == "external/object");
  assert(doc[4]["code"] == "gpio.00");
  assert(doc[5]["code"] == LocalAddress::parseAddress("my_485.dev3.open", true));
  assert(text(doc[0]["code"]) == "counter-39.rate");
  assert(text(doc[2]["paths"][0]["path"],"counter-39") == "rate");
  assert(text(doc[2]["paths"][0]["path"],"counter-35").empty());
  assert(text(doc[2]["paths"][1]["path"],"counter-35") == "counter-39.rate_raw");
  String numeric; serializeJson(doc, numeric);
  assert(normalize(doc.as<JsonVariant>(), true));
  String again; serializeJson(doc, again); assert(numeric == again);
  DynamicJsonDocument config(4096);
  config["prefix"] = "homeassistant";
  config["publications"].set(doc.as<JsonArrayConst>());
  String disk;
  assert(SignalStore::prepare(config, disk, true));
  assert(disk.find("lgpio.00") != String::npos && disk.find("lpanel.pressure") != String::npos && disk.find("ltds_in") != String::npos);
  config.clear();
  assert(SignalStore::readHA(config,disk));
  assert(normalize(config["publications"],true));
  String restored;
  serializeJson(config["publications"], restored); assert(numeric == restored);
  for (JsonVariant rule : config["publications"].as<JsonArray>()) assert(toText(rule));
  restored.clear(); serializeJson(config["publications"], restored); assert(before == restored);
  assert(!normalize(doc.as<JsonVariant>(),false));
  assert(!deserializeJson(doc,"[{\"target\":\"path\",\"code\":17}]"));
  assert(!normalize(doc.as<JsonVariant>(),true));
  assert(!deserializeJson(doc,"[{\"target\":\"device\",\"code\":17}]"));
  assert(!normalize(doc.as<JsonVariant>(),true));
  assert(!deserializeJson(doc,"{}"));
  assert(!normalize(doc.as<JsonVariant>(),false));
  assert(!deserializeJson(doc,R"([{"target":"device_paths","code":"counter-39","paths":"rate,rate_raw"}])"));
  assert(normalize(doc.as<JsonVariant>(),true));
  assert(doc[0]["paths"] == "rate,rate_raw");
  assert(!normalize(doc.as<JsonVariant>(),false));
  assert(!deserializeJson(doc,R"([{"target":"device_paths","code":"counter-35","paths":[{"path":0}]}])"));
  doc[0]["paths"][0]["path"].to<JsonArray>().add(LocalAddress::parseAddress("counter-39.rate",true));
  assert(!normalize(doc.as<JsonVariant>(),true));
  assert(!deserializeJson(doc,"[42]"));
  assert(!normalize(doc.as<JsonVariant>(),false));
  std::cout << "HA publication selectors: PASS\n";
}
'''

if __name__ == '__main__':
    cpp = ('#include <ArduinoJson.h>\n#include <cassert>\n#include <iostream>\n#include <string>\n'
           'using String = std::string;\n#include "address_storage.h"\n' + TEST)
    with TemporaryDirectory() as folder:
        path = Path(folder) / 'ha.cpp'
        path.write_text(cpp)
        binary = path.with_suffix('')
        for flags in ([], ['-DPANEL_SIGNAL_MIGRATION'], ['-DWATHER_FILTER_SIGNAL_MIGRATION']):
            subprocess.run(['g++', '-std=c++11', *flags, '-I', str(ROOT / 'src/base'), '-I', str(JSON), str(path), '-o', str(binary)], check=True)
            subprocess.run([binary], check=True, timeout=10)
