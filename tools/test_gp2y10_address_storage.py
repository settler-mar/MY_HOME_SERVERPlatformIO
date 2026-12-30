"""Проверка хранения конфигурации GP2Y10 на ПК без платы."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_resender_dispatch import ROOT, part
from test_storage import host

BASE = ROOT / 'src/base'
MODULE = ROOT / 'src/module/GP2Y10.h'

FIXTURE = r'''
#include "signal_address.h"
using boolean = bool;
struct BaseModule { String url = "GP2Y10"; };
struct { void println(const char*) {} } Serial;
void to_debug(int, const char*, const char*) {}
'''

CHECKS = r'''
int main() {
  const String path = "/config/GP2Y10.json";
  const String old = R"({"interval":21,"voMeasured_adr":"lGP2Y10.measured","calcVoltage_adr":"m/custom/voltage","dustDensity_adr":"n/dust"})";
  disk[path] = old;
  GP2Y10_Model sensor;
  assert(sensor.load());
  assert(sensor.interval == 21);
  assert(sensor.voMeasured_adr.localId());
  assert(sensor.calcVoltage_adr == "m/custom/voltage");
  assert(sensor.dustDensity_adr == "n/dust");
  assert(sensor.save());
  assert(disk[path + ".bak"] == old);
  DynamicJsonDocument doc(1024);
  assert(!deserializeJson(doc, disk[path]));
  assert(doc["interval"] == 21);
  assert(doc["voMeasured_adr"][0] == -701);
  assert(doc["calcVoltage_adr"][0] == -702);
  assert(doc["dustDensity_adr"][0] == -702);

  GP2Y10_Model next;
  assert(next.load());
  assert(next.interval == sensor.interval);
  assert(next.voMeasured_adr == sensor.voMeasured_adr);
  assert(next.calcVoltage_adr == sensor.calcVoltage_adr);
  assert(next.dustDensity_adr == sensor.dustDensity_adr);
  unsigned count = writes;
  assert(next.save() && writes == count);

  const String packed = disk[path];
  next.interval = 36;
  full = true;
  assert(!next.save() && disk[path] == packed);
  full = false;
  failRename = renames + 2;
  assert(!next.save() && disk[path] == packed);
  assert(!FileFS.exists(path + ".tmp"));

  assert(next.save() && disk[path + ".bak"] == packed);
  disk[path] = "!";
  GP2Y10_Model restored;
  assert(restored.load() && restored.recovered);
  const String backup = disk[path + ".bak"];
  assert(restored.interval == 21);
  full = true;
  assert(!restored.save() && restored.recovered && disk[path + ".bak"] == backup);
  full = false;
  assert(restored.save() && !restored.recovered);
  assert(disk[path + ".bak"] == backup && disk[path] == packed);
  disk[path] = R"({"interval":21,"voMeasured_adr":"m/GP2Y10/voMeasured","calcVoltage_adr":"m/GP2Y10/calcVoltage","dustDensity_adr":"m/GP2Y10/dustDensity"})";
  assert(restored.load() && restored.voMeasured_adr.empty() && restored.calcVoltage_adr.empty() && restored.dustDensity_adr.empty());
  std::cout << "GP2Y10: PASS\n";
}
'''

if __name__ == '__main__':
    source = host.split('#include "storage_status.h"')[0]
    source += part(BASE / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += FIXTURE
    source += part(MODULE, 'class GP2Y10_Model', 'GP2Y10_Model::GP2Y10_Model(').replace('private:', 'public:')
    source += 'GP2Y10_Model::GP2Y10_Model(String) {}\n'
    source += part(MODULE, 'bool GP2Y10_Model::load()', 'bool GP2Y10_Model::configJson()')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-I', BASE, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=source + CHECKS, text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
