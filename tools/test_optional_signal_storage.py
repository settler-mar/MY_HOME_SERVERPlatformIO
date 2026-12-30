"""Проверка файлов SCREEN_TYPE и WATCH_DOG на ПК без плат."""
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'src/base'
MODULE = ROOT / 'src/module'


def part(path, start, end):
    text = path.read_text()
    return text[text.index(start):text.index(end, text.index(start))]


def program():
    screen = MODULE / 'screen.h'
    watchdog = MODULE / 'watch_dog.h'
    code = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <iostream>
#include <set>
#include <string>
using String = std::string;
using boolean = bool;
using byte = uint8_t;
#include "signal_address.h"
#include "address_storage.h"
std::set<String> archive;
void addAddrArhive(String address) { archive.insert(address); }
String disk;
struct File {
  explicit operator bool() const { return true; }
  size_t size() const { return disk.size(); }
  size_t readBytes(char *p, size_t n) {
    size_t count = disk.copy(p, n, pos);
    pos += count;
    return count;
  }
  void close() {}
  size_t pos = 0;
};
struct Dir {
  bool next() { return !done++; }
  File openFile(const char *) { return File(); }
  int done = 0;
};
struct FS { Dir openDir(const char *) { return Dir(); } } FileFS;
#define while_dir() while (dir.next())
struct SCREEN {
  void initAddrArhive();
  void runCMD(String, byte);
  String opened;
  void loadScreen(String name) { opened = name; }
  int pageI=0, neadRedraw=0;
  byte cmdHere[1];
  float min[1], max[1], step[1];
  SignalAddress cmdStr[1];
  String cmdVal[1];
  void setParamBtn(byte, byte, JsonObject&);
};
float StringToFloat(JsonVariantConst value) { return value.as<float>(); }
float getAddrArhiveF(const SignalAddress&) { return 0; }
void pub_value_t(const SignalAddress&, const String&) { assert(false); }
'''
    code += part(screen, 'void SCREEN::runCMD(', 'void SCREEN::loadScreen(').replace('String(val)', 'std::to_string(val)')
    code += part(screen, 'void SCREEN::setParamBtn(', 'void SCREEN::init()')
    code += part(BASE / 'define.h', '#ifndef loadStr', '#ifndef varToDictArr')
    code += part(BASE / 'define.h', '#ifndef tryLoad', '#ifndef sensor_test')
    code += r'''
bool loadJsonFile(const String&, JsonDocument &doc) { return SignalStore::read(doc, disk); }
bool saveJsonFileAtomic(const String&, JsonDocument &doc) { return SignalStore::prepare(doc, disk); }
void to_debug(int, String, String) {}
struct BaseModule { String url; };
constexpr unsigned maxLineCount = 30;
'''
    code += part(watchdog, 'class WATCH_DOG_Model', 'WATCH_DOG_Model::WATCH_DOG_Model(').replace('private:', 'public:')
    code += 'WATCH_DOG_Model::WATCH_DOG_Model(String, byte) {}\n'
    code += part(watchdog, 'boolean WATCH_DOG_Model::load()', 'void WATCH_DOG_Model::init()')
    # PID array/load/HTTP bounds are tested against the complete module in
    # test_pid_settings.py, including 31 stored rows and 256 POST rows.
    return code + r'''
int main() {
  disk = R"({"tasks":[{"method":1,"name":"192.0.2.1"},{"method":2,"name":"example.org"},{"method":3,"name":"lrssi"},{"method":3,"name":"old","source_addr":"mtopic"}]})";
  WATCH_DOG_Model first{};
  assert(first.load() && first.task_cnt == 4 && first.task[2] == "lrssi" && first.task[3] == "mtopic");
  assert(first.host[0]=="192.0.2.1" && first.host[1]=="example.org");
  assert(first.task[0].empty() && first.task[1].empty());
  assert(first.host[2].empty() && first.host[3].empty());
  for (int i = 0; i < 4; ++i) {
    first.task_todo[i] = 0;
    first.task_params[i] = 10;
  }
  assert(first.save());
  DynamicJsonDocument raw(4096);
  assert(!deserializeJson(raw, disk));
  auto tasks = raw["tasks"].as<JsonArray>();
  assert(tasks[0]["name"] == "192.0.2.1" && tasks[1]["name"] == "example.org");
  assert(!tasks[0].containsKey("source_addr") && !tasks[1].containsKey("source_addr"));
  assert(tasks[2]["source_addr"][0] == -701 && tasks[3]["source_addr"][0] == -702);
  assert(!tasks[2].containsKey("name") && !tasks[3].containsKey("name"));
  WATCH_DOG_Model again{};
  assert(again.load() && again.task_cnt == 4);
  for (int i = 0; i < 4; ++i) {
    assert(first.task[i] == again.task[i]);
    assert(first.host[i] == again.host[i]);
  }

  for (const auto key : {"addres", "command_addr"}) {
    for (const auto addr : {"ltest", "lgpio.0"}) {
      DynamicJsonDocument oldScreen(1024), packedScreen(1024), newScreen(1024);
      JsonObject item = oldScreen.to<JsonObject>();
      item[key] = addr;
      item["val"] = "150";
      item["address"] = "name";
      item["screen"] = "main";
      String stored, repeated;
      assert(SignalStore::prepare(oldScreen, stored));
      assert(!deserializeJson(packedScreen, stored));
      assert(packedScreen[key][0] == (String(addr) == "ltest" ? -702 : -701));
      assert(packedScreen["val"] == "150" && packedScreen["screen"] == "main" && packedScreen["address"] == "name");
      assert(SignalStore::read(newScreen, stored));
      JsonObject decoded = newScreen.as<JsonObject>();
      SCREEN first, again;
      first.setParamBtn(0, 2, item);
      again.setParamBtn(0, 2, decoded);
      assert(first.cmdStr[0] == addr && again.cmdStr[0] == addr && again.cmdVal[0] == "150");
      assert(SignalStore::prepare(newScreen, repeated) && stored == repeated);
      decoded["screen"] = "lrewriter-0-3:id=0";
      again.setParamBtn(0, 3, decoded);
      assert(again.cmdStr[0].empty() && again.cmdVal[0] == "lrewriter-0-3:id=0");
      again.runCMD("enter", 0);
      assert(again.opened == "lrewriter-0-3:id=0");
      again.setParamBtn(0, 2, decoded);
      assert(again.cmdStr[0] == addr && again.cmdVal[0] == "150");
    }
  }
  String line;
  while (std::getline(std::cin, line)) {
    DynamicJsonDocument doc(2048);
    assert(SignalStore::read(doc, line));
    archive.clear();
    disk = line;
    SCREEN().initAddrArhive();
    for (JsonObject item : doc["menu"]["items"].as<JsonArray>()) {
      if (item.containsKey("command_addr") || item.containsKey("addres")) {
        SCREEN s;
        s.setParamBtn(0, 2, item);
        assert(s.cmdStr[0] == "ltest" && s.cmdVal[0] == "150");
      }
    }
    std::cout << archive.size();
    for (const auto &addr : archive) std::cout << ' ' << addr;
    std::cout << '\n';
  }
}
'''


if __name__ == '__main__':
    expected = {
        'clock': '4 lclock.date lclock.time_sh lrssi ltest',
        'global': '2 lclock.time_sh lrssi',
        'index': '5 lclock.date lclock.time lip lled ltest',
        'test': '1 ltest',
        'test2': '2 ltest lvl53l0x',
    }
    lines, results = [], []
    for name, result in expected.items():
        path = ROOT / 'data/screen' / (name + '.json')
        if name in ('test', 'test2') and not path.exists():
            continue
        def verify(item):
            for key in ('addr', 'command_addr'):
                if key in item:
                    assert item[key][0] in (-701, -702)
            return item
        data = json.loads(path.read_text(), object_hook=verify)
        if name == 'index':
            assert any('command_addr' in item for item in data['menu']['items'])
        lines.append(json.dumps(data, ensure_ascii=False, separators=(',', ':')))
        results.append(result)
    lines.append('{"menu":{"items":[{"addr":"lclock.time"},{"addres":"ltest","val":"150"}]}}')
    results.append('1 lclock.time')
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'optional'
        subprocess.run(['g++', '-std=c++11', '-I', BASE, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', exe], input=program(), text=True, check=True)
        run = subprocess.run([exe], input='\n'.join(lines), text=True, stdout=subprocess.PIPE,
                             cwd=tmp, check=True)
        assert run.stdout.splitlines() == results, run.stdout
    print('SCREEN:', len(lines), 'WATCH_DOG: 4; PID: run test_pid_settings.py')
