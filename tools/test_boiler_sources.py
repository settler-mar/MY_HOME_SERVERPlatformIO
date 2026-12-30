"""Проверка сохранения источников котла и загрузки старого файла на ПК."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_resender_dispatch import ROOT, part
from test_storage import host

boiler = ROOT / "src/module/boiler_ctrl.h"
code = host.split("#define SYSTEM_STATUS")[0]
code += f'#include "{ROOT}/src/base/signal_address.h"\n'
code += part(ROOT / "src/base/define.h", "#ifndef loadStr", "#ifndef varToDictArr")
code += part(boiler, "#ifndef BOILER_CTRL_MAX_SOURCES", "struct FloorBoilerManagerSourceRuntime")
code += r'''
void to_debug(int, String, String = "") {}
bool saveJsonFileAtomic(String path, JsonDocument& root) {
  if (root.overflowed()) return false;
  ++writes;
  disk[path].clear();
  return SignalStore::prepare(root, disk[path]);
}
struct FloorBoilerManagerModel {
  FloorBoilerManagerConfig cfg;
  void setDefaults(FloorBoilerManagerConfig&) const;
  void parseConfig(JsonDocument&, FloorBoilerManagerConfig&) const;
  void serializeConfig(JsonDocument&) const;
  bool validate(const FloorBoilerManagerConfig&, String&) const;
  bool load();
  bool save();
  bool saveState() { return true; }
};
'''
code += part(boiler, "void FloorBoilerManagerModel::setDefaults(", "void FloorBoilerManagerModel::configJson(")
code += part(boiler, "void FloorBoilerManagerModel::parseConfig(", "bool FloorBoilerManagerModel::loadState(")
code += part(boiler, "bool FloorBoilerManagerModel::validate(", "void FloorBoilerManagerModel::applyConfig(")
code += r'''
int main() {
  for (int count : {0, 1, 2, 4}) {
    FloorBoilerManagerModel before, after;
    before.setDefaults(before.cfg);
    before.cfg.source_count = count;
    for (int i = 0; i < count; ++i) {
      auto &s = before.cfg.sources[i];
      s.name = "source" + std::to_string(i);
      s.enable_addr = "lcustom." + std::to_string(i);
      s.enabled = i != 1;
    }
    assert(before.save());
    DynamicJsonDocument doc(FBM_JSON_BUF);
    assert(disk[FBM_CONFIG_PATH].find("[-702,") != String::npos);
    assert(SignalStore::read(doc, disk[FBM_CONFIG_PATH]));
    assert(doc["version"] == FBM_CONFIG_VERSION);
    assert(!doc.containsKey("enabled"));
    unsigned saved = writes;
    assert(after.load() && writes == saved);
    assert(after.cfg.source_count == count);
    for (int i = 0; i < count; ++i) {
      assert(after.cfg.sources[i].name == before.cfg.sources[i].name);
      assert(after.cfg.sources[i].enable_addr == before.cfg.sources[i].enable_addr);
      assert(after.cfg.sources[i].enabled == before.cfg.sources[i].enabled);
    }
    doc.remove("version");
    String old;
    serializeJson(doc, old);
    disk[FBM_CONFIG_PATH] = old;
    assert(after.load() && writes == saved && disk[FBM_CONFIG_PATH] == old);
    assert(after.cfg.source_count == (count < 2 ? 2 : count));
    assert(after.cfg.sources[1].enabled && after.cfg.sources[1].enable_addr == "lfloor_heating.remote.enable");
  }
}
'''
with TemporaryDirectory() as folder:
    binary = Path(folder) / "boiler"
    subprocess.run(["g++", "-std=c++11", "-I", ROOT / "src/base", "-I", ROOT / ".pio/libdeps/hkl_ea8_master/ArduinoJson/src",
                    "-x", "c++", "-", "-o", binary], input=code, text=True, check=True)
    subprocess.run([binary], cwd=folder, check=True)
