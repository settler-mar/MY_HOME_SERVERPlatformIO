#!/usr/bin/env python3
"""Run production boiler/link methods on host time and transport fixtures."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
boiler = (ROOT / 'src/module/boiler_ctrl.h').read_text()
link = (ROOT / 'src/module/my_home_link.h').read_text()
floor = (ROOT / 'src/module/floor_heating.h').read_text()


def function(source, signature):
    start = source.index(signature)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


code = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>
using std::max;
using std::isnan;
using std::isinf;
class String : public std::string {
public:
 using std::string::string;
 String() = default;
 String(const std::string& s) : std::string(s) {}
 String(int n) : std::string(std::to_string(n)) {}
 String(unsigned long n) : std::string(std::to_string(n)) {}
 String(unsigned int n) : std::string(std::to_string(n)) {}
 String(float n, int decimals) { char b[48]; snprintf(b,sizeof(b),"%.*f",decimals,n); assign(b); }
 bool startsWith(const String& prefix) const { return compare(0,prefix.size(),prefix)==0; }
 String substring(size_t n) const { return substr(n); }
 const char* c_str() const { return empty() ? nullptr : std::string::c_str(); }
};
struct JsonDocument {};
struct BaseModule { String name, url; };
struct { String my_ip = "test-board"; } config;
uint32_t now_ms = 1000000;
uint32_t millis() { return now_ms; }
bool networkManager_connected = true;
int StringToInt(const String& s) { return atoi(s.c_str()); }
void mqttRequestTopics() {}
void to_debug(int, String, String) {}
std::map<String,String> local, published;
std::vector<String> writes, result_refreshes;
int esp_reset_reason() { return 0; }
void pub_value_t(String addr, String value) { published[addr]=value; writes.push_back(addr); }
std::function<void(String,String)> dispatch;
void ModelSetLocalStart(String addr, String val) { if(dispatch) dispatch("l"+addr,val); }
void ModelRefreshLocalStart(String addr, String val) {
 if(addr=="boiler_ctrl.result") result_refreshes.push_back(val);
 if(dispatch) dispatch("l"+addr,val);
}
'''
code += '\n#define MY_HOME_LINK\n#define MY_HOME_LINK_MAX_CHANNELS 24\n#define MY_HOME_LINK_MAX_PEERS 12\n'
code += """
#define BOILER_CTRL_SMALL_DEMAND_LOAD 1.0f
#define BOILER_CTRL_SMALL_DEMAND_DELAY_S 180
float constrain(float value, float low, float high) {
 return value < low ? low : value > high ? high : value;
}
"""
code += '#define MY_HOME_LINK_PACKET_SIZE 64\n'
code += link[link.index('enum MyHomeLinkValueType'):link.index('struct MyHomeLinkDiscovered')]
code += r'''
struct MY_HOME_LINK_Model {
 static const int HEADER_SIZE=26, MAC_SIZE=8;
 uint8_t node_role = LINK_ROLE_BOILER_OWNER;
 uint16_t offline_timeout = 20;
 MyHomeLinkChannel channels[24];
 MyHomeLinkPeer peers[12];
 bool isBoilerOwner() const { return node_role == LINK_ROLE_BOILER_OWNER; }
 bool isFloorController() const { return node_role == LINK_ROLE_FLOOR; }
 bool isReceiveAddress(const String&) const;
 bool receiveFresh(const String&,uint16_t) const;
 bool receiveOnline(const String&) const;
 bool stateFits(uint32_t,uint8_t);
 void applyStatePayload(uint32_t,const uint8_t*,size_t);
 void invalidatePeerChannels(uint32_t);
 bool publishing_remote = false;
 MyHomeLinkChannel* findChannel(uint32_t peer,uint8_t id,uint8_t dir) {
  for(auto& c:channels) if(c.used && c.peer_id==peer && c.channel_id==id && c.direction==dir) return &c;
  return nullptr;
 }
 uint16_t getU16(const uint8_t* p,size_t i) { return p[i] | (p[i+1]<<8); }
 uint32_t getU32(const uint8_t* p,size_t i) { return getU16(p,i) | (uint32_t(getU16(p,i+2))<<16); }
 String formatChannelValue(uint8_t,int32_t);
 String formatMqttValue(uint8_t,int32_t);
};
MY_HOME_LINK_Model link_model;
MY_HOME_LINK_Model* my_home_link_model = &link_model;
'''
for name in ('bool MY_HOME_LINK_Model::isReceiveAddress(',
             'bool MY_HOME_LINK_Model::receiveFresh(',
             'bool MY_HOME_LINK_Model::receiveOnline(',
             'bool MY_HOME_LINK_Model::stateFits(',
             'void MY_HOME_LINK_Model::applyStatePayload(',
             'void MY_HOME_LINK_Model::invalidatePeerChannels(',
             'String MY_HOME_LINK_Model::formatChannelValue(',
             'String MY_HOME_LINK_Model::formatMqttValue('):
    code += function(link, name) + '\n'
code += boiler[boiler.index('#ifndef BOILER_CTRL_MAX_SOURCES'):boiler.index('FloorBoilerManagerModel::FloorBoilerManagerModel()')].replace('private:', 'public:')
code += r'''
FloorBoilerManagerModel::FloorBoilerManagerModel() {
 setDefaults(cfg); config_ok=true; last_tick_s=0;
 last_pub_mode=FBM_MODE_OFF; last_pub_turbo=FBM_TURBO_OFF;
 target_reason="startup"; applyConfig();
}
bool FloorBoilerManagerModel::saveState() const { return true; }
'''
for name in ('void FloorBoilerManagerModel::setDefaults(',
             'void FloorBoilerManagerModel::applyConfig(',
             'bool FloorBoilerManagerModel::parseNumber(',
             'void FloorBoilerManagerModel::dataIn(',
             'bool FloorBoilerManagerModel::fresh(',
             'bool FloorBoilerManagerModel::sourceDegraded(',
             'bool FloorBoilerManagerModel::sourceActive(',
             'bool FloorBoilerManagerModel::sourceValueFresh(',
             'bool FloorBoilerManagerModel::sourceTurbo(',
             'void FloorBoilerManagerModel::compute(',
             'bool FloorBoilerManagerModel::ownsTransport(',
             'uint8_t FloorBoilerManagerModel::resultCode(',
             'void FloorBoilerManagerModel::publish(',
             'void FloorBoilerManagerModel::loopSecond(',
             'const char* FloorBoilerManagerModel::modeName(',
             'const char* FloorBoilerManagerModel::turboName('):
    code += function(boiler, name) + '\n'
code += floor[floor.index('enum FloorHeatingZoneState'):floor.index('enum FloorHeatingQuality')]
code += floor[floor.index('enum FloorHeatingBlock'):floor.index('#define FH_MANUAL_MAX_S')]
code += r'''
void check_floor_safety(bool expected, bool with_master=true, const char* result_addr="",
                        int master_result=1, bool result_fresh=true, uint8_t initial_block=FH_BLK_NONE) {
 struct { bool summer_mode; bool with_master; String master_result_addr; } cfg{false, with_master, result_addr};
 auto masterResultFresh = [=](uint32_t) { return result_fresh; };
 uint32_t now_ms=millis();
 bool master_link_online=true, force_relays_off=false;
 bool boiler_feedback_configured=false, boiler_feedback_fresh=false, boiler_feedback_enable=false;
 uint32_t now_s=millis()/1000;
 struct { bool valve_cmd=true; uint8_t state=FH_ZS_HEATING, block=FH_BLK_NONE; uint32_t state_since_s=0; } r;
 r.block=initial_block;
'''
gate_start = floor.index('  bool master_online = true;')
gate_end = floor.index('\n\n  // One common reference', gate_start)
code += floor[gate_start:gate_end] + '\n'
code += function(floor, '    if (!boiler_allows_heat && r.valve_cmd)') + '\n'
code += r'''
 assert(r.valve_cmd==expected && force_relays_off==!expected);
 if(!expected) {
  assert(r.block==(initial_block==FH_BLK_SAFE ? FH_BLK_SAFE : FH_BLK_BOILER_INTERLOCK));
  assert(r.state==FH_ZS_WAIT_CLOSE);
 }
}
'''
code += r'''
void request(FloorBoilerManagerModel& b, const String& prefix, bool enabled, int temp=35) {
 b.dataIn(prefix+"enable",enabled?"1":"0"); b.dataIn(prefix+"supply",String(temp));
 b.dataIn(prefix+"heat_load",enabled?"2":"0"); b.dataIn(prefix+"quality","1");
}
void tick(FloorBoilerManagerModel& b, uint32_t seconds=1, bool floor_online=true) {
 now_ms+=seconds*1000;
 if (floor_online) {
  for (const auto& item : local)
   if (item.first.startsWith("lfloor_heating.") && !item.first.startsWith("lfloor_heating.remote.") &&
       item.first!="lfloor_heating.summer_command")
    b.dataIn(item.first,item.second);
 }
 b.loopSecond();
}
void assert_off(const FloorBoilerManagerModel& b) {
 assert(!b.target_enable && b.target_supply==0 && b.target_relative==0);
 assert(b.mode==FBM_MODE_OFF && b.hold_until_s==0);
 assert(published["lboiler_transport.enable"]=="0");
 assert(published["lboiler_ctrl.enable"]=="0");
 assert(published["lboiler_ctrl.heating_enable"]=="0");
 assert(published["eboiler_ctrl.enable"]=="0");
 assert(published["lboiler_ctrl.mode"]=="off");
 assert(published["lboiler_ctrl.supply"]=="0.0");
 assert(published["eboiler_ctrl.temperature"]=="0.0");
}
void setup_remote() {
 link_model = MY_HOME_LINK_Model();
 auto& p=link_model.peers[0]; p.used=true; p.node_id=7; p.last_udp_seen=now_ms;
 const char* addresses[]={"lfloor_heating.remote.enable","lfloor_heating.remote.supply","lfloor_heating.remote.heat_load","lfloor_heating.remote.quality","lfloor_heating.summer_command"};
 for(int i=0;i<5;i++) {
  auto& c=link_model.channels[i]; c.used=true; c.peer_id=7; c.channel_id=i+1;
  assert(c.address.set(addresses[i])); c.has_value=true; c.quality=1; c.last_update=now_ms;
 }
 link_model.channels[4].channel_id=42;
 auto& normal=link_model.channels[5]; normal.used=true; normal.peer_id=7;
 normal.channel_id=6; assert(normal.address.set("lfloor_heating.remote.normal_request")); normal.has_value=true;
 normal.quality=1; normal.last_update=now_ms;
}
int main() {
 setup_remote();
 FloorBoilerManagerModel b;
 b.dataIn("lfloor_heating.normal_request","1");
 b.dataIn("lfloor_heating.remote.normal_request","0");
 b.dataIn(String(), "108");
 assert(!b.rt[0].has_enable);
 b.cfg.sources[0].enabled=false;
 request(b,"lfloor_heating.remote.",true); tick(b); assert(b.target_enable);
 assert(!b.maintenance_mode);
 assert(b.resultCode()==2 && published["lboiler_ctrl.result"]=="2");
 writes.clear();
 result_refreshes.clear();
 uint32_t deadline=b.hold_until_s;
 for(int i=0;i<4;i++) { tick(b); assert(b.hold_until_s==deadline); }
 assert(result_refreshes.empty());
 tick(b); assert(b.hold_until_s==deadline);
 assert(result_refreshes.size()==1 && result_refreshes[0]=="2");
 assert(writes.end()==std::find(writes.begin(),writes.end(),String("lboiler_ctrl.result")));
 b.dataIn("lfloor_heating.normal_request","0"); tick(b); assert(b.maintenance_mode);
 b.dataIn("lfloor_heating.normal_request","1"); tick(b); assert(!b.maintenance_mode);
 // Lowering waits for the original deadline; unchanged ticks do not renew it.
 request(b,"lfloor_heating.remote.",true,30); tick(b); assert(b.target_supply==35 && b.mode==FBM_MODE_HOLD);
 // Loss of demand overrides both the 180 s minimum-on and the supply hold.
 request(b,"lfloor_heating.remote.",false); tick(b); assert_off(b);
 assert(b.resultCode()==1 && published["lboiler_ctrl.result"]=="1");
 request(b,"lfloor_heating.remote.",true); tick(b); assert(!b.target_enable); // minimum-off still applies
 b.state_since_s=now_ms/1000-b.cfg.min_off_s;
 request(b,"lfloor_heating.remote.",true); tick(b); assert(b.target_enable);
 // A fresh enable cannot request heat with explicit zero load.
 b.dataIn("lfloor_heating.remote.heat_load","0"); tick(b); assert_off(b);
 // A disconnected peer is excluded before source_stale_s, despite cached values.
 b.state_since_s=now_ms/1000-b.cfg.min_off_s;
 request(b,"lfloor_heating.remote.",true); tick(b); assert(b.target_enable);
 local["lfloor_heating.remote.enable"]="1"; local["lfloor_heating.remote.supply"]="35"; local["lfloor_heating.remote.heat_load"]="1";
 tick(b,21); assert_off(b);
 auto stamp=b.rt[1].enable_ms;
 tick(b,300); assert_off(b); assert(b.rt[1].enable_ms==stamp);
 // Online packets for another channel cannot refresh an omitted request channel.
 setup_remote(); b.applyConfig(); request(b,"lfloor_heating.remote.",true); tick(b); assert(b.target_enable);
 link_model.peers[0].last_udp_seen=now_ms+121000;
 tick(b,121); assert_off(b);
 // Identical real RX packets stay fresh even if notification dispatch is throttled.
 setup_remote(); b.applyConfig(); request(b,"lfloor_heating.remote.",true); tick(b); assert(b.target_enable);
 link_model.peers[0].last_udp_seen=now_ms+121000;
 for(auto& c:link_model.channels) if(c.used) c.last_update=now_ms+121000;
 tick(b,121); assert(b.target_enable);
 // Invalid channel quality, incompatible schema and missing peers all fail closed.
 setup_remote(); b.applyConfig(); request(b,"lfloor_heating.remote.",true);
 link_model.channels[0].quality=0; tick(b); assert_off(b);
 setup_remote(); b.applyConfig(); request(b,"lfloor_heating.remote.",true); tick(b); assert(b.target_enable);
 link_model.invalidatePeerChannels(7); tick(b); assert_off(b);
 setup_remote(); b.applyConfig(); request(b,"lfloor_heating.remote.",true);
 link_model.peers[0].compatible=false; tick(b); assert_off(b);
 setup_remote(); link_model.peers[0].used=false;
 assert(!link_model.receiveFresh("lfloor_heating.remote.enable",120));
 // Master liveness is independent of its boiler command, including at startup.
 setup_remote(); link_model.node_role=LINK_ROLE_FLOOR;
 assert(link_model.receiveOnline("lfloor_heating.summer_command"));
 assert(!link_model.receiveOnline("lmissing.channel"));
 check_floor_safety(true);
 check_floor_safety(true,true,"lmaster.result",1);
 check_floor_safety(true,true,"lmaster.result",2);
 check_floor_safety(false,true,"lmaster.result",0);
 check_floor_safety(false,true,"lmaster.result",0,true,FH_BLK_SAFE);
 check_floor_safety(false,true,"lmaster.result",1,false);
 now_ms+=21000; assert(!link_model.receiveOnline("lfloor_heating.summer_command"));
 check_floor_safety(false);
 check_floor_safety(true,false,"lmaster.result",0,false);
 setup_remote(); link_model.node_role=LINK_ROLE_FLOOR;
 link_model.channels[4].has_value=false; assert(!link_model.receiveOnline("lfloor_heating.summer_command"));
 check_floor_safety(false);
 setup_remote(); networkManager_connected=false;
 assert(!link_model.receiveOnline("lfloor_heating.summer_command")); networkManager_connected=true;
 // Even an enabled slave controller may not write to boiler transport.
 link_model.node_role=LINK_ROLE_FLOOR; b.cfg.enabled=true;
 writes.clear(); tick(b);
 assert(b.resultCode()==0 && published["lboiler_ctrl.result"]=="0");
 for(auto& addr:writes) assert(!addr.startsWith("lboiler_transport."));
 // A peer cannot overwrite the master's command/state/season via configured RX.
 setup_remote(); dispatch=[&](String addr,String val) { local[addr]=val; };
 for(const char* addr:{"lboiler_transport.enable","lboiler_ctrl.enable",
                       "lboiler_ctrl.summer_mode","eboiler_ctrl.enable",
                       "lfloor_heating.summer_command"}) {
  assert(link_model.channels[0].address.set(addr));
  uint8_t packet[]={1,1,LINK_VALUE_BOOL,1,1};
  local.clear(); link_model.applyStatePayload(7,packet,sizeof(packet));
  assert(local.empty());
 }
 // Local demand still works if the remote floor goes offline.
 setup_remote(); b.applyConfig(); b.cfg.sources[0].enabled=true;
 local.clear();
 local["lfloor_heating.boiler_enable"]="1";
 local["lfloor_heating.boiler_temperature"]="35";
 local["lfloor_heating.heat_load"]="3";
 local["lfloor_heating.quality"]="1";
 tick(b,21); assert(b.target_enable);
 // Finite lower hold: keep local producer live beyond the old deadline.
 local["lfloor_heating.boiler_temperature"]="30";
 tick(b); assert(b.target_supply==35);
 uint32_t hold=b.hold_until_s;
 tick(b,301); assert(b.target_supply==30 && b.hold_until_s==hold);
 assert(b.mode==FBM_MODE_NORMAL && published["lboiler_ctrl.mode"]=="normal");
 local["lfloor_heating.boiler_enable"]="0";
 local["lfloor_heating.heat_load"]="0";
 tick(b); assert_off(b);
 // A summer transition must send OFF even after an earlier valid ON publication.
 local["lfloor_heating.boiler_enable"]="1";
 local["lfloor_heating.heat_load"]="3";
 tick(b,181); assert(b.target_enable);
 b.cfg.summer_mode=true; tick(b); assert_off(b);
 b.cfg.summer_mode=false; tick(b,181); assert(b.target_enable);
 networkManager_connected=false; tick(b); assert_off(b);
 networkManager_connected=true;
 // Small demand must persist before starting and must clear immediately.
 setup_remote(); b.applyConfig();
 local["lfloor_heating.boiler_enable"]="1";
 local["lfloor_heating.boiler_temperature"]="25";
 local["lfloor_heating.heat_load"]="1";
 tick(b); assert(!b.target_enable && std::string(b.target_reason)=="small_demand_wait");
 tick(b,179); assert(!b.target_enable);
 local["lfloor_heating.boiler_enable"]="0";
 tick(b); assert_off(b);
 local["lfloor_heating.boiler_enable"]="1";
 tick(b); assert(!b.target_enable);
 tick(b,180); assert(b.target_enable);
 local["lfloor_heating.boiler_enable"]="0";
 tick(b); assert_off(b);
 b.applyConfig();
 local["lfloor_heating.boiler_enable"]="1";
 local["lfloor_heating.boiler_temperature"]="40";
 local["lfloor_heating.heat_load"]="3";
 tick(b); assert(b.target_enable);
 // A stable request keeps its command heartbeat without resending diagnostics each second.
 writes.clear();
 tick(b);
 assert(writes.end()==std::find(writes.begin(),writes.end(),String("lboiler_ctrl.uptime")));
 assert(writes.end()==std::find(writes.begin(),writes.end(),String("lboiler_ctrl.heat_load")));
 assert(writes.end()==std::find(writes.begin(),writes.end(),String("lboiler_ctrl.command_status")));
 tick(b,10);
 assert(writes.end()!=std::find(writes.begin(),writes.end(),String("lboiler_ctrl.uptime")));
 // A cached local value cannot keep heating alive when messages stop.
 const uint32_t stale=b.cfg.sources[0].stale_s;
 tick(b,stale-1,false); assert(b.target_enable);
 tick(b,2,false); assert_off(b);
 assert(local["lfloor_heating.boiler_enable"]=="1");
 // The five request channels plus one BOOL phase flag exactly fit 64 bytes.
 setup_remote();
 const uint8_t types[]={LINK_VALUE_BOOL,LINK_VALUE_CENTI,LINK_VALUE_CENTI,LINK_VALUE_BOOL,LINK_VALUE_INT32};
 for(int i=0;i<5;i++) { link_model.channels[i].direction=1; link_model.channels[i].value_type=types[i]; }
 assert(link_model.stateFits(7,1));
 auto& extra=link_model.channels[5]; extra.used=true; extra.peer_id=7;
 extra.direction=1; extra.value_type=LINK_VALUE_BOOL;
 assert(link_model.stateFits(7,1));
 extra.value_type=LINK_VALUE_INT32;
 assert(!link_model.stateFits(7,1));
}
'''
with tempfile.TemporaryDirectory(prefix='boiler-sync-') as directory:
    source = Path(directory) / 'test.cpp'
    binary = Path(directory) / 'test'
    source.write_text(code.replace('struct JsonDocument {};', '#include <ArduinoJson.h>\n#include "signal_address.h"'))
    subprocess.run(['g++', '-std=c++11', '-Wall', '-Wextra', '-I', ROOT / '.pio/libdeps/hkl_ea8_master/ArduinoJson/src', '-I', ROOT / 'src/base', str(source), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('PASS: shutdown, min-off, finite hold, stale/invalid/offline RX, owner isolation, master liveness, summer OFF')
