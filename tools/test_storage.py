"""Compile the actual atomic save and pending heating loop against a RAM filesystem."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
from test_resender_dispatch import ROOT, part

host = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
using std::isfinite;
#include <iostream>
#include <map>
#include <memory>
#include <vector>
#include <cstring>
using String = std::string;
using Disk = std::map<String,String>;
#include "address_storage.h"
Disk disk;
std::vector<Disk> cuts;
uint64_t clockUs;
uint64_t micros64() { return clockUs; }
uint32_t millis() { return clockUs / 1000; }
unsigned writes, transferred, renames, failRename;
bool failRead, failOpen, full, corrupt;
struct File {
  String path;
  size_t pos = 0;
  explicit File(String p): path(p) {}
  operator bool() const { return !path.empty(); }
  size_t size() { return disk[path].size(); }
  bool available() { return pos < size(); }
  String readStringUntil(char delim) {
    String line;
    while (available()) {
      char value=disk[path][pos++];
      if (value==delim) break;
      line+=value;
    }
    return line;
  }
  int read() { return pos < size() ? int(disk[path][pos++]) : -1; }
  size_t readBytes(char* buf, size_t n) {
    if (failRead && path == "/state") return 0;
    auto len = disk[path].copy(buf,n,pos);
    pos += len;
    return len;
  }
  size_t write(uint8_t c) { return write(&c,1); }
  size_t write(const uint8_t* p,size_t n) {
    if (full && size()+n > 5) return 0;
    disk[path].append((const char*)p,n);
    transferred += n;
    cuts.push_back(disk);
    return n;
  }
  void flush() {}
  void close() { if (corrupt && path == "/state.tmp") disk[path][0]='!'; }
};
struct FSInfo { unsigned totalBytes=4096, usedBytes=120; };
unsigned queries;
struct FS {
  bool info(FSInfo&) { return ++queries > 1; }
  bool exists(String p) { return disk.count(p); }
  File open(String p, String mode) {
    if (mode=="w") {
      if (failOpen) return File("");
      disk[p]=""; writes++; cuts.push_back(disk);
    }
    return File(exists(p)?p:"");
  }
  void remove(String p) { disk.erase(p); cuts.push_back(disk); }
  bool rename(String a,String b) {
    if (++renames==failRename || !exists(a)) return false;
    disk[b]=disk[a]; disk.erase(a); cuts.push_back(disk);
    return true;
  }
} FileFS;
#define SYSTEM_STATUS
#include "storage_stats.h"
#include "storage_status.h"
#define FLOOR_HEATING_STATE_PATH "/state"
#define FLOOR_HEATING_STATE_BAK "/legacy"
#define FLOOR_HEATING_CONFIG_PATH "/config"
#define FLOOR_HEATING_CONFIG_BAK "/old_config"
#define FLOOR_HEATING_JSON_BUF 24576
#define FLOOR_HEATING_MAX_ZONES 12
struct FloorHeatingZone {
  String name, valve_addr;
  float setpoint_c=10;
  bool enabled=false;
  int8_t backup_air_zone=-1, backup_floor_zone=-1;
};
struct FloorHeatingConfig {
  FloorHeatingZone zones[FLOOR_HEATING_MAX_ZONES];
  bool summer_mode=false, with_master=true;
  int zone_count=1, version=1;
};
using byte = uint8_t;
void to_debug(int,const char*) {}
void to_debug(int,const char*,const String&) {}
// Exercise the real file operations independently of the scheduler fault stubs.
struct StoredHeating {
  FloorHeatingConfig cfg;
  bool recoveredState=false, recoveredConfig=false, boundState=false;
  bool readState(const String& path, JsonDocument& root) const;
  bool loadState(FloorHeatingConfig* = nullptr, bool = false);
  bool saveState();
  bool readConfig(const String& path, JsonDocument& root, FloorHeatingConfig& tmp) const;
  bool load(bool = false);
  bool save();
  void setDefaults(FloorHeatingConfig& c) const { c=FloorHeatingConfig(); }
  void parseConfig(JsonDocument& doc, FloorHeatingConfig& c) const {
    c.version=doc["version"] | 1;
    c.with_master=doc["with_master"].as<bool>();
    c.zone_count=doc["zones"].size();
    for (int i=0;i<c.zone_count;i++) {
      c.zones[i].name=doc["zones"][i]["name"] | "";
      c.zones[i].valve_addr=doc["zones"][i]["valve_addr"] | "";
    }
  }
  bool validate(const FloorHeatingConfig& c, String&) const { return c.version==1; }
  void serializeConfig(JsonDocument& doc) const {
    doc["with_master"]=cfg.with_master;
    JsonArray arr=doc.createNestedArray("zones");
    for (int i=0;i<cfg.zone_count;i++) {
      auto z=arr.createNestedObject();
      z["name"]=cfg.zones[i].name;
      z["valve_addr"]=cfg.zones[i].valve_addr;
    }
  }
};
struct FloorHeatingModel : StoredHeating {
  bool save_config_pending=false, save_state_pending=false, save_error=false, concurrent=false;
  uint32_t save_revision=0, save_since_ms=0;
  int value=1, configs=0;
  bool config_ok=false;
  void startup();
  void removeZone(int zi);
  bool agg_valid=true;
  void dataIn(const String &local_addr, const String &v);
  void requestSave(bool=false);
  void flushPendingSave();
  bool save() { configs++; return false; }
  bool saveState() {
    DynamicJsonDocument doc(512);
    doc["state"]=value;
    if (concurrent) { concurrent=false; value++; requestSave(false); }
    return saveJsonFileAtomic("/state",doc, StorageHeating);
  }
};
'''
test = r'''
void checkBinding() {
  disk.clear();
  StoredHeating m;
  m.cfg.zone_count=FLOOR_HEATING_MAX_ZONES;
  for (int i=0;i<m.cfg.zone_count;i++) {
    m.cfg.zones[i].name=String(32,'a')+std::to_string(i);
    m.cfg.zones[i].valve_addr="l"+String(96,'v')+std::to_string(i);
    m.cfg.zones[i].setpoint_c=18+i;
  }
  assert(m.save() && m.saveState());
  StoredHeating restart;
  assert(restart.load() && restart.loadState());
  for (int i=0;i<m.cfg.zone_count;i++) assert(restart.cfg.zones[i].setpoint_c==18+i);
  std::swap(restart.cfg.zones[0].name,restart.cfg.zones[1].name);
  assert(!restart.loadState());
  const auto saved=disk["/state"];
  m.cfg.zones[0].name=String(4096,'a');
  assert(!m.saveState() && disk["/state"]==saved);
  std::cout<<"12 zones state "<<saved.size()<<" bytes; overflow preserved file"<<std::endl;
}
void checkMigration() {
  disk.clear();
  disk["/config"]=R"({"zones":[{"name":"A","valve_addr":"la"}]})";
  disk["/state"]=R"({"zones":[{"enabled":true,"setpoint_c":23}]})";
  StoredHeating old;
  assert(old.load() && !old.boundState && old.loadState());
  assert(old.saveState());
  StoredHeating cut;
  assert(cut.load() && !cut.boundState && cut.loadState());
  assert(cut.cfg.zones[0].enabled && cut.cfg.zones[0].setpoint_c==23);
  assert(cut.save());
  StoredHeating upgraded;
  assert(upgraded.load() && upgraded.boundState && upgraded.loadState());
  assert(upgraded.cfg.zones[0].setpoint_c==23 && upgraded.cfg.zones[0].enabled);
  disk["/state"]="{";
  const Disk migrated=disk;
  StoredHeating recovered;
  assert(recovered.load() && !recovered.loadState() && recovered.load(true));
  assert(recovered.recoveredState && recovered.cfg.zones[0].enabled && recovered.cfg.zones[0].setpoint_c==23);
  for (const String& other: {R"({"zones":[{"name":"B","valve_addr":"la"}]})",
                             R"({"zones":[{"name":"A","valve_addr":"lb"}]})",
                             R"({"zone_binding":1,"zones":[{"name":"A","valve_addr":"la"}]})","{"}) {
    disk=migrated;
    disk["/config.bak"]=other;
    StoredHeating mismatch;
    assert(mismatch.load() && !mismatch.loadState() && !mismatch.load(true));
    assert(!mismatch.cfg.zones[0].enabled);
  }
  disk=migrated;
  disk["/legacy"]=disk["/state.bak"];
  disk.erase("/state.bak");
  StoredHeating orphan;
  assert(orphan.load() && !orphan.loadState() && !orphan.load(true));
}
void checkZones(bool stateFirst, bool remove) {
  disk.clear();
  StoredHeating m;
  m.cfg.zone_count=2;
  auto& a=m.cfg.zones[0];
  auto& b=m.cfg.zones[1];
  a.name=b.name="Room";
  a.valve_addr="la"; a.setpoint_c=19; a.enabled=true;
  b.valve_addr="lb"; b.setpoint_c=24; b.enabled=false;
  assert(m.save() && m.saveState());
  std::swap(a,b);
  if (remove) m.cfg.zone_count=1;
  cuts.clear();
  assert(stateFirst ? (m.saveState() && m.save()) : (m.save() && m.saveState()));
  const Disk complete=disk;
  for (const auto& cut: cuts) {
    disk=cut;
    StoredHeating restart;
    assert(restart.load());
    assert(restart.loadState() || restart.load(true));
    for (int i=0;i<restart.cfg.zone_count;i++) {
      const auto& zone=restart.cfg.zones[i];
      if (zone.valve_addr=="la") assert(zone.enabled && zone.setpoint_c==19);
      else assert(zone.valve_addr=="lb" && !zone.enabled && zone.setpoint_c==24);
    }
  }
  disk=complete;
  StoredHeating restart;
  assert(restart.load() && restart.loadState());
  assert(restart.cfg.zone_count==m.cfg.zone_count && restart.cfg.zones[0].valve_addr=="lb");
  disk.erase("/state.bak");
  disk["/state"]=R"({"zones":[{"enabled":true,"setpoint_c":20},{"enabled":false,"setpoint_c":10}]})";
  assert(!restart.loadState());
  std::cout<<"zone snapshots "<<cuts.size()<<" state first "<<stateFirst<<" remove "<<remove<<std::endl;
}
void checkDelete() {
  FloorHeatingModel h;
  h.cfg.zone_count=3;
  h.cfg.zones[1].backup_air_zone=0;
  h.cfg.zones[1].backup_floor_zone=2;
  h.cfg.zones[2].backup_air_zone=1;
  h.cfg.zones[2].backup_floor_zone=0;
  h.removeZone(0);
  assert(h.cfg.zone_count==2 && h.cfg.zones[0].backup_air_zone==-1 && h.cfg.zones[0].backup_floor_zone==1);
  assert(h.cfg.zones[1].backup_air_zone==0 && h.cfg.zones[1].backup_floor_zone==-1);
  h.cfg.version=2;
  h.removeZone(1);
  assert(h.cfg.zone_count==2);
}
void checkBackup(bool state, const String& bad) {
  disk.clear();
  const String path=state?"/state":"/config", backup=path+".bak";
  StoredHeating boot;
  auto save=[&](){return state?boot.saveState():boot.save();};
  auto load=[&](StoredHeating& m){return state?m.loadState():m.load();};
  assert(save());
  const String first=disk.at(path);
  boot.cfg.with_master=false;
  boot.cfg.zones[0].setpoint_c=25;
  assert(save() && disk.at(backup)==first);
  assert(load(boot) && !boot.recoveredState && !boot.recoveredConfig);
  disk[path]=bad;
  cuts.clear();
  failRename=renames+1;
  assert(!save());
  failRename=0;
  std::cout<<path<<" preserved backup after failed rename: "<<(disk.count(backup) && disk.at(backup)==first)<<std::endl;
  assert(disk.count(backup) && disk.at(backup)==first);
  for (auto snapshot: cuts) {
    disk=snapshot;
    StoredHeating restart;
    assert(load(restart));
    assert(state ? restart.recoveredState && restart.cfg.zones[0].setpoint_c==10 :
                   restart.recoveredConfig && restart.cfg.with_master);
  }
  const Disk failed=disk;
  assert(save() && disk.at(backup)==first);
  StoredHeating restart;
  assert(load(restart));
  assert(state ? !restart.recoveredState && restart.cfg.zones[0].setpoint_c==25 :
                 !restart.recoveredConfig && !restart.cfg.with_master);
  disk=failed;
  StoredHeating recovered;
  assert(load(recovered));
  assert(state ? recovered.saveState() : recovered.save());
  assert(disk.at(backup)==first && disk.at(path)==first);
  assert(!recovered.recoveredState && !recovered.recoveredConfig);
}
int main() {
  DynamicJsonDocument small(128), reply(2048);
  addStorageStatus(small); assert(!small.containsKey("storage") && queries==0);
  addStorageStatus(reply); assert(reply["storage"].size()==12 && reply["storage"][0].isNull());
  reply.clear(); addStorageStatus(reply); assert(queries==1 && !writes);
  clockUs=300000000;
  reply.clear(); addStorageStatus(reply); assert(queries==2 && reply["storage"][0]==4096);
  FloorHeatingModel h;
  auto tick=[&](int ms){clockUs+=ms*1000ULL;h.flushPendingSave();};
  auto commit=[&](){h.requestSave(false);tick(10000);};
  clockUs=4294962000ULL*1000;
  h.requestSave(false); tick(9999); assert(!writes); tick(1); assert(writes==1);
  String first=disk["/state"];
  commit();
  h.value=2; h.requestSave(false); h.value=1; commit();
  std::cout<<"initial, repeat, A-B-A: "<<writes<<" writes, "<<transferred<<" bytes"<<std::endl;
  assert(writes==1);
  failRead=true; commit(); failRead=false; assert(writes==2 && !h.save_error);
  h.value=2; cuts.clear();
  for (int f=0;f<5;f++) {
    failOpen=f==0; full=f==1; corrupt=f==2;
    failRename=f>=3 ? renames+f-2 : 0;
    commit();
    assert(h.save_error && h.save_state_pending && disk["/state"]==first);
  }
  failRename=0; tick(10000); assert(!h.save_error && !h.save_state_pending);
  String second=disk["/state"]; assert(second!=first);
  for (auto &d: cuts) assert(d["/state"]==first || d["/state"]==second || d["/state.bak"]==first);
  disk["/state"][0]='?'; commit(); assert(disk["/state"]==second);
  h.concurrent=true; h.value=3; commit(); assert(h.save_state_pending);
  tick(10000); assert(!h.save_state_pending && disk["/state"]=="{\"state\":4}");
  h.value=5; h.requestSave(true); tick(10000);
  assert(h.save_config_pending && !h.save_state_pending && h.save_error && h.configs==1);
  auto &t=storageTotals[StorageHeating];
  assert(t.bytes==transferred && t.renames==renames && t.errors==5 && t.shortWrites==1 && t.skipped==2);
  assert(t.attempts==t.saved+t.errors+t.skipped);
  const unsigned initialWrites=writes;
  for (int i=0;i<100;i++) {
    reply.clear(); addStorageStatus(reply);
    assert(!reply.overflowed() && reply["storage"][2]==t.saved && reply["storage"][3]==transferred);
    assert(reply["storage"][8][5]==1 && reply["storage"][4]==0);
  }
  assert(writes==initialWrites);
  std::cout<<"storage JSON "<<measureJson(reply)<<" bytes, pool "<<reply.memoryUsage()<<std::endl;
  clockUs+=3600000000ULL;
  reply.clear(); addStorageStatus(reply);
  assert(reply["storage"][2]==0 && reply["storage"][3]==0 && reply["storage"][4]==3600);
  std::cout<<cuts.size()<<" snapshots, "<<t.saved<<" successful, "<<t.bytes<<" bytes, RAM tables "
           <<sizeof(storageTotals)+sizeof(storageHour)<<" bytes"<<std::endl;
  disk.clear();
  disk["/state.bak"]=R"({"zone_binding":1,"summer_mode":true,"zones":[{"name":"","valve_addr":"","enabled":true,"setpoint_c":23}]})";
  for (String invalid: {R"({"zones":[{"setpoint_c":18,"enabled":true},{"setpoint_c":19,"enabled":false}]})","","null","{}",R"({"zones":[{"enabled":2,"setpoint_c":18}]})",R"({"zones":[{"enabled":true,"setpoint_c":100}]})"}) {
    if (invalid.size()) disk["/state"]=invalid;
    FloorHeatingModel boot;
    boot.boundState=true;
    boot.startup();
    assert(boot.recoveredState && boot.cfg.summer_mode && boot.cfg.zones[0].setpoint_c==23);
    assert(writes==initialWrites);
  }
  disk["/state"]=R"({"zones":[{"setpoint_c":0,"enabled":false}]})";
  FloorHeatingModel legacy;
  legacy.startup();
  assert(!legacy.recoveredState && !legacy.cfg.zones[0].enabled && legacy.cfg.zones[0].setpoint_c==22);
  assert(writes==initialWrites+1);
  const auto migratedWrites=writes;
  disk.erase("/state.bak");
  disk["/state"]=R"({"zones":[{"setpoint_c":18,"enabled":true},{"setpoint_c":19,"enabled":false}]})";
  FloorHeatingModel mismatched;
  mismatched.startup();
  assert(mismatched.save_error && !mismatched.cfg.zones[0].enabled && writes==migratedWrites);
  FloorHeatingModel commands;
  commands.dataIn("floor_heating.summer_mode","1");
  commands.dataIn("floor_heating.summer_mode","1");
  assert(commands.cfg.summer_mode && commands.save_revision==1);
  commands.dataIn("floor_heating.summer_command","0");
  assert(!commands.cfg.summer_mode && commands.save_revision==2);
  commands.cfg.with_master=false;
  commands.dataIn("floor_heating.summer_command","1");
  assert(!commands.cfg.summer_mode && commands.save_revision==2);
  disk.clear(); failOpen=true;
  FloorHeatingModel migration;
  migration.startup();
  assert(migration.save_error && !migration.configs && migration.save_state_pending);
  failOpen=false;
  clockUs+=10000000;
  migration.flushPendingSave();
  assert(!migration.save_error && !migration.save_state_pending && disk.count("/state"));
  checkBackup(true,R"({"zones":[{"enabled":true,"setpoint_c":70}]})");
  checkBackup(false,R"({"version":2,"zones":[{}]})");
  checkBackup(false,R"({"zones":{}})");
  checkBackup(true,"{");
  checkBackup(false,"{");
  for (bool stateFirst: {false,true})
    for (bool remove: {false,true})
      checkZones(stateFirst,remove);
  checkDelete();
  checkBinding();
  checkMigration();
  disk.clear();
  const String path="/config/pid-0.json";
  DynamicJsonDocument doc(1024);
  doc["addr"]="lcounter-23.reacalc";
  assert(saveJsonFileAtomic(path,doc));
  const auto original=disk[path];
  assert(original.find("[-701,")!=String::npos);
  const auto count=writes;
  assert(saveJsonFileAtomic(path,doc) && count==writes);
  doc["addr"]="lgpio.3";
  full=true;
  assert(!saveJsonFileAtomic(path,doc) && disk[path]==original);
  full=false;
  failRename=renames+2;
  assert(!saveJsonFileAtomic(path,doc) && disk[path]==original);
  failRename=0;
  assert(saveJsonFileAtomic(path,doc) && disk[path+".bak"]==original);
  disk[path]="{";
  bool recovered=false;
  assert(loadJsonFile(path,doc,&recovered) && recovered && doc["addr"]=="lcounter-23.reacalc");
  assert(saveJsonFileAtomic(path,doc,StorageOther,recovered) && disk[path+".bak"]==original);
  std::cout<<"backup boot, malformed primary and migration failure passed"<<std::endl;
}
'''
if __name__=='__main__':
    path = ROOT/'src/base/config_f.h'
    body = part(path,'inline bool loadJsonFile','\n#endif')
    # The complete OneWire JSONL transaction (including old row preservation,
    # packed storage and write/rename failures) is covered by test_onewire_settings.py.
    heating = part(ROOT/'src/module/floor_heating.h','void FloorHeatingModel::requestSave','void FloorHeatingModel::loop()')
    floor = ROOT/'src/module/floor_heating.h'
    heating += 'void FloorHeatingModel::dataIn(const String &local_addr,const String &v) {\n'+part(floor,'  if (local_addr == "floor_heating.summer_command"', '  if (local_addr.startsWith("floor_heating.z"))')+'}\n'
    heating += 'void FloorHeatingModel::startup() {\n'+part(floor,'    // Read both backup names','    config_ok = true;')+'}\n'
    delete = part(floor,'  if (server.hasArg("delete_zone"))', '  if (server.hasArg("save_zone"))')
    heating += 'void FloorHeatingModel::removeZone(int zi) { DynamicJsonDocument reply(512); auto applyConfig=[](){};\n'
    heating += delete[delete.index('    if (zi < 0'):].rstrip()
    stored = part(floor,'bool FloorHeatingModel::readConfig(', 'void FloorHeatingModel::serializeConfig(')
    stored += part(floor,'bool FloorHeatingModel::readState(', 'void FloorHeatingModel::requestSave(')
    src = host.replace('void to_debug',body+'\nvoid to_debug',1)+heating+stored.replace('FloorHeatingModel::','StoredHeating::')+test
    with TemporaryDirectory() as temp:
        binary=Path(temp)/'test'
        subprocess.run(['g++','-std=c++11','-iquote',ROOT/'src/module','-I',ROOT/'src/base','-I',ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src','-x','c++','-','-o',binary],input=src,text=True,check=True)
        subprocess.run([binary],cwd=temp,check=True)
