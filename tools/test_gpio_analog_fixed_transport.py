"""Check the actual Analog settings handler and persisted transport without a board.

The GPIO counterpart uses tools/test_gpio_read_guard.py.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part
from test_sensor_publication_settings import fixture, checks


source = host.split('#include "storage_status.h"')[0].replace('explicit File(String p):', 'explicit File(String p = ""):')
source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
source += fixture
source += part(base / 'define.h', '#ifndef loadStr', '#ifndef loadIntMin')
source += part(base / 'define.h', '#ifndef varToDict', '#ifndef varToDictArr')
source += part(base / 'define.h', '#ifndef tryLoad', '#ifndef add_log')
source += r'''
#define VCC 3.3
int StringToInt(const String& value) { return atoi(value.c_str()); }
int analogRead(int) { return 123; }
'''
source += (ROOT / 'src/module/analog.h').read_text().split('void AnalogModel_init()')[0].replace(
    'String(pin)', 'std::to_string(pin)')
source += checks.split('template<typename T>\nvoid read(')[0]
source += r'''
int main() {
  const String path = "/config/analog-34.json";
  const String route = "m/custom/analog";
  disk["/pages_base/blank.json"] = R"({"type":"form","data":[]})";
  disk[path] = R"({"mqtt":"m/custom/analog","interval":7})";
  AnalogModel analog(34);
  auto before = disk;
  unsigned count = writes;
  request(analog, HTTP_GET, {{"interval","11"},{"mqtt","m/other"}});
  assert(response["interval"] == 7 && !response.containsKey("mqtt"));
  assert(response["local_name"] == "analog-34" && disk == before && writes == count);
  for (auto fields : std::vector<std::vector<std::pair<String,String>>>{
    {{"mqtt","m/other"}}, {{"interval","11"},{"mqtt","m/other"}},
    {{"interval","11"},{"mqtt",route},{"mqtt",route}},
    {{"interval","11"},{"mqtt[]",route}}}) {
    request(analog, HTTP_POST, fields, 400);
    assert(disk == before && writes == count);
    request(analog, HTTP_GET, {});
    assert(response["interval"] == 7 && !response.containsKey("mqtt"));
  }
  request(analog, HTTP_POST, {{"interval","11"},{"mqtt",route}});
  assert(response["interval"] == 11 && !response.containsKey("mqtt"));
  DynamicJsonDocument saved(1024);
  assert(SignalStore::read(saved,disk[path]) && saved["mqtt"] == route && saved["interval"] == 11);
  AnalogModel reloaded(34);
  request(reloaded, HTTP_GET, {});
  assert(response["interval"] == 11 && !response.containsKey("mqtt"));
  request(reloaded, HTTP_POST, {{"interval","0"}});
  assert(response["interval"] == 3);
  assert(SignalStore::read(saved,disk[path]) && saved["mqtt"] == route && saved["interval"] == 3);
  DynamicJsonDocument values(2048);
  reloaded.val(values);
  assert(values[0]["data"][0]["code"] == "analog-34.adc");
  assert(values[0]["data"][1]["code"] == "analog-34" && values[0]["data"][1]["mqtt"] == route);
  t_sec += 100;
  assert(reloaded.sensor());
  assert((local == std::vector<String>{"analog-34.adc", "analog-34"}));
  assert((published == std::vector<String>{route}));
  for (const String& stored : std::vector<String>{"/old/analog", "m/home/room1/analog_test", "", "lcustom", "n/custom", "ehost:path"}) {
    const String effective = stored == "m/home/room1/analog_test" ? "" : stored;
    disk[path] = "{\"mqtt\":\"" + stored + "\",\"interval\":7}";
    AnalogModel device(34);
    request(device, HTTP_POST, {{"interval","8"}});
    assert(SignalStore::read(saved,disk[path]) && saved["mqtt"] == effective && saved["interval"] == 8);
    AnalogModel reload(34);
    values.clear();
    reload.val(values);
    assert(values[0]["data"][0]["code"] == "analog-34.adc");
    JsonObject port = values[0]["data"][1].as<JsonObject>();
    assert(port["code"] == "analog-34");
    if (effective.empty() || effective[0] == '/') assert(!port.containsKey("mqtt"));
    else assert(port["mqtt"] == effective);
  }
}
'''


if __name__ == '__main__':
    with TemporaryDirectory() as folder:
        binary = Path(folder) / 'analog'
        subprocess.run(['g++', '-std=c++11', '-I', base, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], text=True, input=source, check=True)
        subprocess.run([binary], cwd=folder, check=True)
