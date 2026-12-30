"""Actual PID module host checks using RAM FS and recorded commands.

--baseline safely exposes the old GET write. The PID stub never reads the
old uninitialized PID variables in baseline mode. Full tests require the fix.
The stub tests the control gate, not the physical temperature algorithm.
No board, network, or PlatformIO access.
"""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part

fixture = r'''
#include <algorithm>
#include <cstdlib>
#include <float.h>
using byte = uint8_t;
using boolean = bool;
using std::min;
using std::max;
#define MQTT_CLIENT
#define T_PERIOD 10
#define COUNT(a) sizeof(a) / sizeof(*a)
#define MIN_INTERVAL 1
#define maxLineCount 30
#define AUTOMATIC 1
#define MANUAL 0
#define elif else if
unsigned long t_sec;
struct MqttTopicSet {
  std::vector<String> topics;
  void add(const SignalAddress& addr) { if (!addr.empty()) topics.push_back(addr.text()); }
};
struct BaseModule {
  String name, url;
  virtual void collectMqtt(MqttTopicSet&) {}
};
void to_debug(int,const char*) {}
void to_debug(int,const char*,const char*) {}
void to_debug(int,const char*,const String&) {}
long StringToInt(const String& s) { return atoi(s.c_str()); }
float StringToFloat(const String& s) { return s.empty() ? 0 : atof(s.c_str()); }
bool operator==(const String& s,const SignalAddress& a) { return a.matches(s); }
bool operator!=(const String& s,const SignalAddress& a) { return !a.matches(s); }
struct Event { String addr, value; };
std::vector<Event> published, localEvents;
unsigned refreshes, computes, limits, tunings, modes;
double lastInput, lastLower, lastUpper, lastP, lastI, lastD;
bool computeReady, checkInitialValues;
double computeValue = 40;
class PID {
  double *in=nullptr, *out=nullptr, *target=nullptr;
public:
  void config(double* i,double* o,double* z,double,double,double) { in=i; out=o; target=z; }
  void SetMode(int mode) {
    modes++;
    if (mode == AUTOMATIC && checkInitialValues) {
      // The actual library initializes from both input and output.
      // In full tests the object's storage is first filled with 0xff.
      assert(std::isfinite(*in) && std::isfinite(*out) && std::isfinite(*target));
    }
  }
  void SetOutputLimits(double low,double high) { limits++; lastLower=low; lastUpper=high; }
  void SetTunings(double p,double i,double d) { tunings++; lastP=p; lastI=i; lastD=d; }
  bool Compute() {
    computes++;
    lastInput=*in;
    assert(std::isfinite(lastInput));
    if (!computeReady) return false;
    *out=computeValue;
    return true;
  }
};
void mqttRequestTopics() { refreshes++; }
String textValue(const String& s) { return s; }
template<class T> String textValue(T v) { return std::to_string(v); }
template<class T> void pub_value(const SignalAddress& addr,T v) { published.push_back({addr.text(),textValue(v)}); }
template<class T> void pub_value_t(const SignalAddress& addr,T v) { pub_value(addr,v); }
template<class T> void pub_value(const String& addr,T v) { published.push_back({addr,textValue(v)}); }
template<class T> void pub_value_t(const String& addr,T v) { pub_value(addr,v); }
template<class T> void ModelSetLocalStart(const String& addr,T v) { localEvents.push_back({addr,textValue(v)}); }
enum Method { HTTP_GET, HTTP_POST };
struct Request {
  Method verb=HTTP_GET;
  std::vector<std::pair<String,String>> fields;
  String body;
  int status=0;
  Method method() { return verb; }
  int args() { return fields.size(); }
  String argName(int i) { return fields.at(i).first; }
  String arg(int i) { return fields.at(i).second; }
  String arg(const String& name) {
    for (const auto& f:fields) if(f.first==name) return f.second;
    return "";
  }
  bool hasArg(const String& name) {
    for(const auto& f:fields) if(f.first==name) return true;
    return false;
  }
  void send(int status_,const char*,String body_) { status=status_; body=body_; }
} server;
bool shortResponse=false;
template<class... Args> size_t serializePidJson(Args&&... args) { return serializeJson(std::forward<Args>(args)...); }
size_t serializePidJson(DynamicJsonDocument& doc,String& out) {
  size_t size=serializeJson(doc,out);
  if(shortResponse && size && doc.containsKey("pid_z")) { out.resize(out.size()-1); return size-1; }
  return size;
}
#define serializeJson serializePidJson
'''
common = r'''
const String path="/config/PID-0.json", url="/PID-0";
const String legacy=R"JSON({"pid_z":24,"pid_temp_in_v":"m/old/average","pid_out_relay_mqtt":"m/old/relay","pid_out_max":90,"pid_p":8.6,"pid_i":0.5,"pid_d":1.1,"pid_t":10,"pid_out_d":1,"pid_z_mqtt":"m/old/setpoint","pid_out_mqtt":"m/old/feedback","pid_out_mqtt_z":"m/old/output","pid_temp_in_mqtt":["lclock.timestamp","m/old/input"]})JSON";
DynamicJsonDocument response(16384);
void setup(const String& stored=legacy) {
  disk.clear(); cuts.clear();
  if(!stored.empty()) disk[path]=stored;
  // Terminate the in-memory schema explicitly so the baseline never reads past
  // its buffer when the old constructor passes the page as a C string.
  disk["/pages_base/pid.json"]=String(schema)+char(0);
  published.clear(); localEvents.clear();
  t_sec=0; computes=0; computeReady=false; shortResponse=false;
}
void get() { server.verb=HTTP_GET; server.fields.clear(); }
void post(std::initializer_list<std::pair<String,String>> fields) { server.verb=HTTP_POST; server.fields=fields; }
int call(PIDModel& d) {
  server.status=0;
  assert(d.config_http(url));
  assert(server.status && !deserializeJson(response,server.body));
  return server.status;
}
void request(PIDModel& d,int status) {
  int actual=call(d);
  if(actual!=status) std::cerr<<"HTTP "<<actual<<" expected "<<status<<": "<<server.body<<"\n";
  assert(actual==status);
}
void routes(PIDModel& d,std::initializer_list<String> expected) {
  MqttTopicSet out; d.collectMqtt(out);
  assert(out.topics==std::vector<String>(expected));
}
size_t relayCommands() {
  size_t count=0;
  for(const auto& event:published) if(event.addr=="m/old/relay" || event.addr=="m/new/relay" || event.addr=="m/pid/relay") count++;
  return count;
}
bool sent(const std::vector<Event>& events,const String& addr,const String& value) {
  for(const auto& e:events) if(e.addr==addr && atof(e.value.c_str())==atof(value.c_str())) return true;
  return false;
}
void tick(PIDModel& d,unsigned long time) { t_sec=time; d.loop(); }
void assertSettings(int period=10) {
  assert(response["pid_z"]==24 && response["pid_out_max"]==90 && response["pid_out_d"]==1);
  assert(response["pid_p"].as<double>()>8.59 && response["pid_p"].as<double>()<8.61);
  assert(response["pid_i"]==0.5 && response["pid_d"].as<double>()>1.09 && response["pid_d"].as<double>()<1.11);
  assert(response["pid_t"]==period);
  assert(response["pid_temp_in_v"]=="m/old/average" && response["pid_z_mqtt"]=="m/old/setpoint");
  assert(response["pid_out_mqtt"]=="m/old/feedback" && response["pid_out_mqtt_z"]=="m/old/output");
  assert(response["pid_out_relay_mqtt"]=="m/old/relay");
}
void allFields() {
  post({{"pid_z","24"},{"pid_temp_in_v","m/old/average"},{"pid_out_relay_mqtt","m/old/relay"},
    {"pid_out_max","90"},{"pid_p","8.6"},{"pid_i","0.5"},{"pid_d","1.1"},{"pid_t","10"},{"pid_out_d","1"},
    {"pid_z_mqtt","m/old/setpoint"},{"pid_out_mqtt","m/old/feedback"},{"pid_out_mqtt_z","m/old/output"},
    {"pid_temp_in_mqtt","lclock.timestamp"},{"pid_temp_in_mqtt","m/old/input"}});
}
'''
baseline = r'''
int main() {
  setup(); checkInitialValues=false;
  PIDModel d(0);
  auto before=disk; unsigned n=writes;
  allFields(); server.verb=HTTP_GET;
  for(auto& f:server.fields) if(f.first=="pid_z_mqtt") f.second="m/wrong/setpoint";
  int status=call(d);
  std::cout<<"GET /PID-0?pid_z_mqtt=... HTTP "<<status<<" writes="<<(writes-n)
           <<" changed="<<(disk!=before)<<" commands="<<published.size()<<std::endl;
  assert(published.empty() && localEvents.empty());
  assert(status==200 && before==disk && writes==n);
}
'''
checks = r'''
void settingsTest() {
  setup(); PIDModel d(0,"PID Test");
  assert(lastLower==20 && lastUpper==90 && lastP==0.5 && lastI==0.5 && std::abs(lastD-1.1)<0.001);
  unsigned n=writes, mqtt=refreshes, oldLimits=limits, oldTunings=tunings;
  auto before=disk;
  get(); server.fields={{"pid_z_mqtt","m/wrong/setpoint"},{"pid_t","255"},{"pid_temp_in_mqtt[]","m/wrong"}};
  request(d,200); assertSettings();
  assert(response["pid_temp_in_mqtt"].size()==2 && response["pid_temp_in_mqtt"][0]=="lclock.timestamp");
  routes(d,{"lclock.timestamp","m/old/input","m/old/setpoint","m/old/feedback"});
  assert(disk==before && writes==n && refreshes==mqtt && limits==oldLimits && tunings==oldTunings);
  assert(!d.config_http("/other"));
  allFields(); request(d,200);
  assert(disk==before && writes==n && refreshes==mqtt);
  post({}); request(d,200); assert(disk==before && writes==n);
  post({{"pid_t","1"}}); request(d,200); assertSettings(1);
  assert(response["pid_temp_in_mqtt"].size()==2);
  assert(lastLower==25 && lastUpper==90 && lastP==0.5 && lastI==0.5 && std::abs(lastD-1.1)<0.001);
  post({{"pid_t","255"}}); request(d,200); assertSettings(255);
  PIDModel reloaded(0); get(); request(reloaded,200); assertSettings(255);
  n=writes; before=disk; mqtt=refreshes;
  post({{"pid_t","255"}}); request(reloaded,200);
  assert(disk==before && writes==n && refreshes==mqtt);
  post({{"clear_pid_inputs","1"}}); request(reloaded,200);
  assert(response["pid_temp_in_mqtt"].size()==0);
  routes(reloaded,{"m/old/setpoint","m/old/feedback"});
  post({});
  for(int i=0;i<30;i++) server.fields.push_back({"pid_temp_in_mqtt[]","m/i"+std::to_string(i)});
  request(reloaded,200); assert(response["pid_temp_in_mqtt"].size()==30);
  for(int i=0;i<30;i++) assert(response["pid_temp_in_mqtt"][i]=="m/i"+std::to_string(i));
  n=writes; before=disk;
  server.fields.push_back({"pid_temp_in_mqtt[]","m/i30"}); request(reloaded,400);
  assert(disk==before && writes==n);
  while(server.fields.size()<256) server.fields.push_back({"pid_temp_in_mqtt[]","m/extra"});
  request(reloaded,400); assert(disk==before && writes==n);
  PIDModel maxRows(0); get(); request(maxRows,200);
  assert(response["pid_temp_in_mqtt"].size()==30);
  for(int i=0;i<30;i++) assert(response["pid_temp_in_mqtt"][i]=="m/i"+std::to_string(i));
  DynamicJsonDocument packed(16384);
  assert(!deserializeJson(packed,disk[path]) && packed["pid_temp_in_mqtt"][0].is<JsonArray>());
  post({{"clear_pid_inputs","1"}}); request(maxRows,200);
  PIDModel zero(0); get(); request(zero,200);
  assert(response["pid_temp_in_mqtt"].size()==0 && published.empty() && localEvents.empty());
}

void invalidTest() {
  setup(); PIDModel d(0);
  auto before=disk; unsigned n=writes, mqtt=refreshes;
  for(String invalid:{"0","-1","256","1.5","3x","","nan","inf","1e2"}) {
    post({{"pid_t",invalid}}); request(d,400);
  }
  for(String key:{"pid_z","pid_out_d","pid_out_max","pid_p","pid_i","pid_d"})
    for(String invalid:std::vector<String>{"nan","inf","-inf","1e400","2x","",String("1\0x",3)}) {
      post({{key,invalid}}); request(d,400);
    }
  post({{"pid_t","1"},{"pid_t","2"}}); request(d,400);
  post({{"clear_pid_inputs","0"}}); request(d,400);
  post({{"clear_pid_inputs","1"},{"pid_temp_in_mqtt[]","m/conflict"}}); request(d,400);
  post({{"pid_z_mqtt",String("m/x\0y",5)}}); request(d,400);
  post({{"pid_temp_in_v","m/new/average"}}); request(d,400);
  post({{"pid_out_mqtt_z","m/new/output"}}); request(d,400);
  assert(disk==before && writes==n && refreshes==mqtt);
  assert(published.empty() && localEvents.empty());
}
void incompleteLegacyTest() {
  setup(R"({"pid_z":24})");
  PIDModel d(0);
  get(); request(d,200);
  routes(d,{});
  for (String key : {"pid_z_mqtt","pid_out_mqtt","pid_out_relay_mqtt","pid_temp_in_v","pid_out_mqtt_z"})
    assert(response[key] == "");
  assert(response["pid_t"] == 3 && response["pid_z"] == 24);
  assert(published.empty() && localEvents.empty());
  DynamicJsonDocument tooMany(4096);
  JsonArray inputs=tooMany.createNestedArray("pid_temp_in_mqtt");
  for(int i=0;i<31;i++) inputs.add("lrssi");
  String stored; serializeJson(tooMany,stored);
  setup(stored); PIDModel invalid(0);
  unsigned n=writes;
  get(); request(invalid,409); routes(invalid,{});
  assert(writes==n && disk[path]==stored && published.empty());
}
void rollbackTest() {
  setup(); PIDModel d(0);
  auto before=disk; unsigned mqtt=refreshes, oldLimits=limits, oldTunings=tunings;
  post({{"pid_t","25"},{"pid_i","0.75"},{"pid_z_mqtt","m/new/setpoint"}});
  shortResponse=true; unsigned n=writes; request(d,500); shortResponse=false;
  assert(disk==before && writes==n);
  failOpen=true; request(d,500); failOpen=false;
  full=true; request(d,500); full=false;
  for(int i:{1,2}) {
    failRename=renames+i; request(d,500); failRename=0;
    assert(disk==before);
  }
  assert(disk==before && refreshes==mqtt && limits==oldLimits && tunings==oldTunings);
  get(); request(d,200); assertSettings();
  assert(published.empty() && localEvents.empty());
  setup("!"); disk[path+".bak"]=legacy;
  PIDModel fallback(0); get(); request(fallback,200); assertSettings();
  n=writes;
  post({{"pid_t","10"}}); request(fallback,200);
  assert(writes==n+1 && disk[path+".bak"]==legacy && disk[path]!="!");
  setup("!"); disk[path+".bak"]="!";
  PIDModel corrupt(0); n=writes;
  get(); request(corrupt,409);
  post({{"pid_t","10"}}); request(corrupt,409);
  assert(writes==n && disk[path]=="!" && relayCommands()==0);
}
void longRoutesTest() {
  // A host has larger JSON slots than the MCU. Accept a complete save/reload
  // or reject before storage. Never return success with a truncated response.
  for(size_t length:{20U,40U,60U,80U,100U,150U,300U,800U}) {
    setup(); PIDModel d(0);
    auto before=disk; unsigned n=writes, mqtt=refreshes;
    post({});
    std::vector<String> expected;
    for(int i=0;i<30;i++) {
      String route="m/"+String(length,'x')+std::to_string(i);
      expected.push_back(route); server.fields.push_back({"pid_temp_in_mqtt[]",route});
    }
    int status=call(d);
    if(status==200 && !response.containsKey("err")) {
      assert(response["pid_temp_in_mqtt"].size()==expected.size());
      for(size_t i=0;i<expected.size();i++) assert(response["pid_temp_in_mqtt"][i]==expected[i]);
      PIDModel restart(0); get(); request(restart,200);
      assert(response["pid_temp_in_mqtt"].size()==expected.size());
      for(size_t i=0;i<expected.size();i++) assert(response["pid_temp_in_mqtt"][i]==expected[i]);
    } else {
      assert(status==400 || status==500);
      assert(disk==before && writes==n && refreshes==mqtt);
      get(); request(d,200); assertSettings();
      assert(response["pid_temp_in_mqtt"].size()==2);
    }
    assert(published.empty() && localEvents.empty());
  }
}
void controlTest() {
  setup(); checkInitialValues=true;
  // Poison the raw storage before construction. Initialized finite PID values
  // must exist before the library enters automatic mode.
  alignas(PIDModel) unsigned char bytes[sizeof(PIDModel)];
  memset(bytes,0xff,sizeof(bytes));
  PIDModel& d=*new(bytes) PIDModel(0);
  d.dataIn("m/old/feedback","10"); assert(relayCommands()==0);
  tick(d,10); assert(computes==0 && relayCommands()==0);
  for(String invalid:{"nan","inf","2x",""}) d.dataIn("m/old/input",invalid);
  tick(d,110); assert(computes==0 && relayCommands()==0);
  d.dataIn("m/old/input","20");
  tick(d,210); assert(computes==1 && relayCommands()==0);
  computeReady=true;
  tick(d,310); assert(computes==2 && lastInput==20);
  assert(sent(published,"m/old/relay","255"));
  assert(sent(published,"m/old/output","40") && sent(published,"m/old/average","20"));
  assert(sent(published,"m/old/setpoint","24"));
  assert(sent(localEvents,"PID-0.temp_out","40") && sent(localEvents,"PID-0.temp_sr","20"));
  assert(sent(localEvents,"PID-0.temp_z","24") && sent(localEvents,"PID-0.relay","255"));
  size_t commands=relayCommands();
  auto before=disk; unsigned n=writes;
  post({{"pid_out_relay_mqtt","m/new/relay"}}); request(d,409);
  assert(disk==before && writes==n && relayCommands()==commands);
  get(); request(d,200); assertSettings();
  d.dataIn("m/old/feedback","60"); assert(sent(published,"m/old/relay","0"));
  commands=relayCommands();
  post({{"pid_out_relay_mqtt","m/new/relay"}}); request(d,200);
  assert(relayCommands()==commands);
  DynamicJsonDocument val(4096); val.to<JsonArray>(); d.val(val);
  const char* codes[]={"PID-0.temp_sr","PID-0.temp_z","PID-0.temp_out","PID-0.relay"};
  const char* addresses[]={"m/old/average","m/old/setpoint","m/old/output","m/new/relay"};
  for(int i=0;i<4;i++) assert(val[0]["data"][i]["code"]==codes[i] && val[0]["data"][i]["mqtt"]==addresses[i]);
  d.~PIDModel();

  setup(""); memset(bytes,0xff,sizeof(bytes));
  PIDModel& defaults=*new(bytes) PIDModel(0);
  DynamicJsonDocument defaultVals(4096); defaultVals.to<JsonArray>(); defaults.val(defaultVals);
  assert(std::isfinite(defaultVals[0]["data"][0]["val"].as<double>()));
  assert(std::isfinite(defaultVals[0]["data"][2]["val"].as<double>()));
  defaults.dataIn("m/pid/out_val","10"); tick(defaults,10);
  assert(relayCommands()==0);
  defaults.~PIDModel(); checkInitialValues=false;

  setup(); PIDModel absentFeedback(0);
  absentFeedback.dataIn("m/old/input","20");
  computeReady=true; tick(absentFeedback,10);
  assert(computes==1 && relayCommands()==0);
  for(String invalid:{"nan","inf","12x",""}) {
    absentFeedback.dataIn("m/old/feedback",invalid);
    assert(relayCommands()==0);
  }
  absentFeedback.dataIn("m/old/feedback","10");
  assert(sent(published,"m/old/relay","255"));

  setup(); PIDModel swapped(0);
  swapped.dataIn("lclock.timestamp","10");
  swapped.dataIn("m/old/input","30");
  computeReady=true; tick(swapped,10); assert(lastInput==20 && relayCommands()==0);
  post({{"pid_temp_in_mqtt[]","m/old/input"},{"pid_temp_in_mqtt[]","lclock.timestamp"}});
  request(swapped,200); unsigned count=computes;
  tick(swapped,110);
  // Safe reset or correct transfer by address are both valid. No stale
  // indexing after reorder: a removed address must never enter the average.
  assert(computes==count || lastInput==20);
  swapped.dataIn("lclock.timestamp","20");
  tick(swapped,210);
  // Reset samples give 20; transfer by address gives (30+20)/2.
  // Retaining samples by slot would give (10+20)/2, which is stale.
  assert(lastInput==20 || lastInput==25);
  post({{"pid_temp_in_mqtt[]","m/replacement"}});
  request(swapped,200); count=computes;
  tick(swapped,310); assert(computes==count);
  swapped.dataIn("lclock.timestamp","99"); tick(swapped,410); assert(computes==count);
  swapped.dataIn("m/replacement","35"); tick(swapped,510);
  assert(computes==count+1 && lastInput==35 && relayCommands()==0);

  setup(); PIDModel timer(0);
  post({{"pid_t","30"}}); request(timer,200);
  timer.dataIn("m/old/input","20"); computeReady=true;
  tick(timer,9); assert(computes==0);
  tick(timer,10); assert(computes==1);
  tick(timer,11); tick(timer,266); tick(timer,309); assert(computes==1);
  tick(timer,310); assert(computes==2);

  setup(); PIDModel oneSecond(0);
  post({{"pid_t","1"}}); request(oneSecond,200);
  oneSecond.dataIn("m/old/input","20"); computeReady=true;
  tick(oneSecond,9); assert(computes==0);
  tick(oneSecond,10); assert(computes==1);
  tick(oneSecond,11); assert(computes==1);
  tick(oneSecond,20); assert(computes==2);
}
int main() {
  settingsTest(); invalidTest(); incompleteLegacyTest(); rollbackTest(); longRoutesTest(); controlTest();
  std::cout<<"PASS: PID settings, legacy/packed, rows, ranges, rollback/recovery, routes, compute gate and timer\n";
}
'''

def program():
    source = host.split('#include "storage_status.h"')[0].replace(
        'int(disk[path][pos++])', 'int((unsigned char)disk[path][pos++])').replace(
        'explicit File(String p)', 'explicit File(String p = "")')
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += fixture
    source += part(base / 'helpers.h', 'void setMaxListLen(', 'void setParamToInput(')
    source += f'const char* schema = R"JSON({(ROOT / "data/pages_base/pid.json").read_text()})JSON";\n'
    source += part(ROOT / 'src/module/pid.h', 'class PIDModel', 'void PIDModel_init()')
    for expr in ('pin', 'pid_z', 'pid_out', 'pid_in'):
        source = source.replace(f'String({expr})', f'std::to_string({expr})')
    return source + common


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', action='store_true')
    parser.add_argument('--compile-only', action='store_true')
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++','-std=c++11','-fsanitize=undefined','-fno-sanitize-recover=all',
                        '-I',base,'-iquote',ROOT/'src/module','-I',
                        ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x','c++','-','-o',binary],
                       input=program()+(baseline if args.baseline else checks), text=True, check=True)
        if not args.compile_only:
            subprocess.run([binary],cwd=tmp,timeout=20,check=True)
