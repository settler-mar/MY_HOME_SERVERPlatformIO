"""Проверка устойчивых ID Modes. Использует код прошивки и хранилище адресов."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]
HOST = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
using String = std::string;
using byte = uint8_t;
using std::isfinite;
#include "signal_address.h"
#include "address_storage.h"
#define maxLineCount 30
#define MODES_NAME {"Test"}
#define COUNT(a) (sizeof(a)/sizeof(a[0]))
struct BaseModule { String url, name; };
void addModel(BaseModule *m) { delete m; }
struct Server {
  std::vector<std::pair<String,String>> values;
  int status = 0;
  String body;
  unsigned args() const { return values.size(); }
  String argName(unsigned i) const { return values[i].first; }
  String arg(unsigned i) const { return values[i].second; }
  String arg(String k) const {
    for (const auto& x : values) if (x.first == k) return x.second;
    return "";
  }
  bool hasArg(String k) const {
    for (const auto& x : values) if (x.first == k) return true;
    return false;
  }
  void send(int code, String, String result) { status = code; body = result; }
} server;
String disk;
struct FS {
  bool exists(const String& path) { return path.find("/config/") == 0 && !disk.empty(); }
} FileFS;
bool failWrite = false;
enum StorageGroup { StorageOther };
bool loadJsonFile(const String& path, JsonDocument& doc, bool* recovered = nullptr) {
  if (path.find("/config/") != 0) return !deserializeJson(doc, "{}");
  if (recovered) *recovered = false;
  return SignalStore::read(doc, disk);
}
bool saveJsonFileAtomic(const String& path, JsonDocument& doc, StorageGroup = StorageOther,
                        bool = false) {
  if (path.find("/config/") != 0) return true;
  if (failWrite) return false;
  return SignalStore::prepare(doc, disk);
}
void setMaxListLen(DynamicJsonDocument&, int) {}
void to_debug(int, const char*) {}
std::vector<std::pair<String,String>> published, local;
void ModelSetLocalStart(String key, String val) { local.emplace_back(key, val); }
void ModelSetLocalStart(String key, int val) { ModelSetLocalStart(key, std::to_string(val)); }
template<class T> void pub_value_t(const SignalAddress& addr, T val) {
  published.emplace_back(addr.text(), std::to_string(val));
}
void pub_value_t(const SignalAddress& addr, const String& val) {
  published.emplace_back(addr.text(), val);
}
int StringToInt(const String& s) { return atoi(s.c_str()); }
float StringToFloat(const String& s) { return atof(s.c_str()); }
'''
TESTS = r'''
const String controls = R"("mqtt_status":"m/status","mqtt_next":"m/next","mqtt_send":"m/send","mqtt_out":"m/out","mqtt_up":"m/up","mqtt_down":"m/down")";
const String path = "/modes-0";
void loadLegacy() {
  disk = "{" + controls + R"(,"mode":[1,2,1],"addr":["m/a","m/b","m/c"],"mode_min":[1,2,3],"mode_max":[10,20,30],"mode_delta":[1,1,1]})";
}
void startPost(unsigned next) {
  server.values = {{"id","mode"},{"mode_next",std::to_string(next)}};
}
void row(String id, String route, String type="1", String min="1", String max="10", String delta="1") {
  const String keys[] = {"mode_slot[]","mode[]","mode_mode[]","mode_min[]","mode_max[]","mode_delta[]"};
  const String values[] = {id,route,type,min,max,delta};
  for (int i=0;i<6;++i) server.values.emplace_back(keys[i],values[i]);
}
void configure(MODES& m, int status) {
  assert(m.config_http(path));
  assert(server.status == status);
}
void inspect(MODES& m, const std::vector<int>& ids, int next) {
  server.values.clear();
  configure(m,200);
  DynamicJsonDocument doc(8192);
  assert(!deserializeJson(doc, server.body));
  assert(doc["mode_next"] == next && doc["mode_slot"].size() == ids.size());
  for (unsigned i=0;i<ids.size();++i) assert(doc["mode_slot"][i] == ids[i]);
  doc.clear();
  doc.to<JsonArray>();
  m.val(doc);
  assert(doc[0]["data"].size() == ids.size()+1);
  assert(doc[0]["data"][0]["max"] == (ids.empty()?0:ids.size()-1));
  for (unsigned i=0;i<ids.size();++i)
    assert(doc[0]["data"][i+1]["code"] == "modes-0.val."+std::to_string(ids[i]));
}
void test() {
  loadLegacy();
  MODES m(0,"Modes");
  inspect(m,{0,1,2},3);
  m.dataIn("m/a","4");
  m.dataIn("m/b","8");
  m.dataIn("m/status","1");
  assert(local.back() == std::make_pair(String("modes-0.mode"),String("1")));
  // Reorder, add, delete, retain runtime values and the selected owner.
  startPost(3);
  row("2","m/c"); row("","m/d"); row("1","m/b","2");
  configure(m,200);
  assert(server.body.find("\"refresh\":true") != String::npos);
  assert(local.back() == std::make_pair(String("modes-0.mode"),String("2")));
  inspect(m,{2,3,1},4);
  DynamicJsonDocument check(8192);
  assert(SignalStore::read(check,disk));
  assert(check["mode_slot"][0] == 2 && check["mode_slot"][1] == 3);
  assert(check["mode"][2] == 2 && check["mode_min"][1] == 1);
  assert(check["mqtt_status"] == "m/status" && check["addr"][2] == "m/b");
  assert(disk.find("[-702,") != String::npos);
  m.dataIn("m/up","255");
  assert(local.back() == std::make_pair(String("modes-0.val.1"),String("9.000000")));
  m.dataIn("m/send","255");
  assert(published.back().first == "m/b");

  // Reload and resave preserves IDs and byte-identical disk content.
  MODES reloaded(0,"Modes");
  inspect(reloaded,{2,3,1},4);
  const String saved = disk;
  startPost(4);
  row("2","m/c"); row("3","m/d"); row("1","m/b","2");
  configure(reloaded,200);
  assert(disk == saved);

  // Unknown/deleted ID, duplicates, stale allocator, bad bounds or row count.
  auto unchanged = [&](){ configure(reloaded,400); assert(disk == saved); inspect(reloaded,{2,3,1},4); };
  startPost(4); row("0","m/a"); unchanged();
  startPost(4); row("2","m/c"); row("2","m/d"); unchanged();
  startPost(3); row("","m/new"); unchanged();
  startPost(4); row("2","m/c","1","10","1"); unchanged();
  startPost(4); row("2","m/c","1","0","1","0"); unchanged();
  startPost(4); row("2","m/c","1","nan"); unchanged();
  startPost(4); row("2","m/c","0"); unchanged();
  startPost(4); row("2","invalid"); unchanged();
  startPost(4); row("2","m/c"); server.values.pop_back(); unchanged();
  startPost(4); for(int i=0;i<31;++i) row("","m/new"); unchanged();

  // A route cannot call a control or refer to a port of the same owner.
  for (const auto& control : {"m/status","m/next","m/send","m/up","m/down"}) {
    startPost(4); row("2","m/c");
    server.values.emplace_back("mqtt_out",control);
    unchanged();
  }
  for (const auto& control : {"m/status","m/next","m/send","m/out","m/up","m/down"}) {
    startPost(4); row("2",control); unchanged();
  }
  startPost(4); row("2","m/c"); server.values.emplace_back("mqtt_up","m/down"); unchanged();
  for (const auto& self : {"lmodes-0.mode","lmodes-0.val.2","lmodes-0.val.255"}) {
    startPost(4); row("2",self); unchanged();
    startPost(4); row("2","m/c"); server.values.emplace_back("mqtt_out",self); unchanged();
    startPost(4); row("2","m/c"); server.values.emplace_back("mqtt_up",self); unchanged();
  }

  // Failed write must not mutate live state or the allocator.
  startPost(4); row("","m/new"); failWrite = true; configure(reloaded,500);
  failWrite = false; assert(disk == saved); inspect(reloaded,{2,3,1},4);

  // Clear all modes without reusing IDs; input is safe in the empty state.
  startPost(4); configure(reloaded,200); inspect(reloaded,{},4);
  local.clear(); published.clear();
  for(const auto& key: {"m/status","m/next","m/up","m/down","m/send"}) reloaded.dataIn(key,"255");
  assert(local.empty() && published.empty());
  startPost(4); row("","m/f","1","2","5","1"); configure(reloaded,200);
  inspect(reloaded,{4},5);
  reloaded.dataIn("m/f","2");
  reloaded.dataIn("m/down","255");
  assert(local.back() == std::make_pair(String("modes-0.val.4"),String("2.000000")));

  // Final allocation uses row 255; 256 is the exhausted sentinel.
  disk = "{" + controls + R"(,"mode_slot":[254],"mode_next":255,"mode":[1],"addr":["m/a"],"mode_min":[0],"mode_max":[10],"mode_delta":[1]})";
  MODES limit(0,"Modes");
  inspect(limit,{254},255);
  startPost(255); row("254","m/a"); row("","m/b"); configure(limit,200);
  inspect(limit,{254,255},256);
  startPost(256); row("","m/c"); configure(limit,400);
  startPost(256); row("255","m/b"); configure(limit,200); inspect(limit,{255},256);
  startPost(256); row("","m/c"); configure(limit,400);

  // The same validation runs at boot. No automatic repair or publication.
  for (int scenario=0; scenario<4; ++scenario) {
    loadLegacy();
    const String original = scenario==0 ? "m/out" : scenario==1 ? "m/a" :
                           scenario==2 ? "m/up" : "m/a";
    const String conflict = scenario==0 ? "m/status" : scenario==1 ? "m/next" :
                           scenario==2 ? "lmodes-0.mode" : "lmodes-0.val.0";
    disk.replace(disk.find(original), original.length(), conflict);
    const String invalid = disk;
    MODES blocked(0,"Modes");
    startPost(0); row("","m/a"); configure(blocked,409);
    local.clear(); published.clear();
    blocked.dataIn("m/a","255");
    blocked.dataIn("m/next","255");
    assert(local.empty() && published.empty() && disk == invalid);
  }
  // Other groups and intentionally unconfigured routes remain valid.
  loadLegacy();
  MODES other(0,"Modes");
  startPost(3); row("0","lmodes-1.val.255"); row("1","");
  server.values.emplace_back("mqtt_out","");
  server.values.emplace_back("mqtt_up","");
  configure(other,200);
  inspect(other,{0,1},3);

  // Invalid stored IDs are not silently reassigned or loaded.
  disk = "{" + controls + R"(,"mode_slot":[4,4],"mode_next":5,"mode":[1,1],"addr":["m/a","m/b"],"mode_min":[0,0],"mode_max":[10,10],"mode_delta":[1,1]})";
  const String invalid = disk;
  MODES bad(0,"Modes");
  startPost(0); row("","m/a"); configure(bad,409);
  assert(disk == invalid);
}
int main() { test(); std::cout << "Modes identity: PASS\n"; }
'''


def main():
    source = (ROOT / "src/module/modes.h").read_text()
    # Arduino String accepts numbers. The host uses std::string.
    for value in ("i", "row_id[i]", "val"):
        source = source.replace(f"String({value})", f"std::to_string({value})")
    with TemporaryDirectory(prefix="myhome-modes-") as temp:
        folder = Path(temp)
        cpp = folder / "test.cpp"
        cpp.write_text(HOST + source + TESTS)
        json_path = ROOT / ".pio/libdeps/industrial_panel_eth01/ArduinoJson/src"
        subprocess.run(["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror=return-type",
                        "-I", str(json_path), "-I", str(ROOT / "src/base"), str(cpp),
                        "-o", str(folder / "test")], check=True)
        subprocess.run([str(folder / "test")], check=True)


if __name__ == "__main__":
    main()
