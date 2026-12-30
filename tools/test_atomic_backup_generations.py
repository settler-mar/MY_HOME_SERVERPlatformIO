"""Check that a failed first rename preserves both existing JSON generations."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_resender_dispatch import ROOT, part
from test_storage import host

base = ROOT / 'src/base'
checks = r'''
int main() {
  const String path = "/state";
  const String backup = path + ".bak";
  DynamicJsonDocument doc(256);
  doc["generation"] = 1;
  assert(saveJsonFileAtomic(path, doc));
  doc["generation"] = 2;
  assert(saveJsonFileAtomic(path, doc));
  const Disk before = disk;
  assert(before.count(path) && before.count(backup));
  assert(before.at(path) != before.at(backup));
  doc["generation"] = 3;
  failRename = renames + 1;
  cuts.clear();
  assert(!saveJsonFileAtomic(path, doc));
  if (disk != before) {
    std::cerr << "FAIL: first rename lost previous backup\n";
    return 1;
  }
  for (const auto& cut : cuts) {
    assert(cut.at(path) == before.at(path));
    assert(cut.at(backup) == before.at(backup));
  }
  failRename = renames + 2;
  cuts.clear();
  assert(!saveJsonFileAtomic(path, doc));
  assert(disk.at(path) == before.at(path));
  for (const auto& cut : cuts) {
    const auto primary = cut.find(path), saved = cut.find(backup);
    assert((primary != cut.end() && primary->second == before.at(path)) ||
           (saved != cut.end() && saved->second == before.at(path)));
  }
  failRename = 0;
  disk = before;
  cuts.clear();
  assert(saveJsonFileAtomic(path, doc));
  assert(disk.at(backup) == before.at(path));
  assert(disk.at(path) == "{\"generation\":3}");
  for (const auto& cut : cuts) {
    const auto primary = cut.find(path), saved = cut.find(backup);
    assert((primary != cut.end() && primary->second == before.at(path)) ||
           (saved != cut.end() && saved->second == before.at(path)));
  }
  std::cout << "PASS: first rename fault preserves both generations; later faults preserve latest\n";
}
'''

if __name__ == '__main__':
    source = host.split('#include "storage_status.h"')[0]
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-fsanitize=undefined',
                        '-fno-sanitize-recover=all', '-I', base, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=source + checks,
                       text=True, check=True)
        raise SystemExit(subprocess.run([binary], cwd=tmp).returncode)
