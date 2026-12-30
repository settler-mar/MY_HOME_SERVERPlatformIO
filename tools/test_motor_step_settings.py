"""Exercise the actual MOTOR_STEP source with RAM storage and an SDK-shaped mock. No hardware."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_settings_storage import ROOT, base, host, part

module = ROOT / 'src/module/motor_step.h'
page = ROOT / 'data/pages_base/motor_step.json'
fixture = r'''
#include "signal_address.h"
using boolean = bool;
using byte = uint8_t;
using word = uint16_t;
#define MOTOR_STEP_TYPE 0
#define MOTOR_STEP {{}}
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
enum GS_runMode { FOLLOW_POS, KEEP_SPEED };
enum GS_posType { ABSOLUTE, RELATIVE };
struct Event { String name; double value; unsigned writeCount; };
std::vector<Event> commands;
template<int> struct GStepper {
  bool active=false;
  int32_t current=0,target=0;
  void event(const String& name,double value=0) { commands.push_back({name,value,writes}); }
  bool getState() { return active; }
  bool tick() { return active; }
  void reverse(bool v) { event("reverse",v); }
  void setRunMode(GS_runMode v) { event("mode",v); }
  void setMaxSpeed(double v) { event("maxSpeed",v); }
  void setAcceleration(uint16_t v) { event("acceleration",v); }
  void setSpeed(float v) { event("speed",v); active=v!=0; }
  void enable() { event("enable"); active=true; }
  void disable() { event("disable"); } // SDK disable() leaves getState true.
  void brake() { event("brake"); active=false; }
  void stop() { event("stop"); active=false; }
  void setTarget(int32_t v,GS_posType type=ABSOLUTE) {
    event(type==ABSOLUTE ? "target" : "relative",v);
    target=type==RELATIVE ? current+v : v;
    if (target!=current) active=true;
  }
  void setCurrent(int32_t v) { event("current",v); current=v; }
  int32_t getCurrent() { return current; }
  int32_t getTarget() { return target; }
};
struct BaseModule { String name,url; virtual void dataIn(const String&, const String&) {} };
void addModel(BaseModule*) {}
template<class... T> void to_debug(int,T...) {}
String PrintBytes(byte v) { char b[3]; snprintf(b,sizeof(b),"%02x",v); return b; }
long StringToInt(const String& value) { return strtol(value.c_str(),nullptr,10); }
float StringToFloat(const String& value) { return strtof(value.c_str(),nullptr); }
struct { void println(const char*) {} } Serial;
bool operator==(const String& text,const SignalAddress& addr) { return addr.matches(text); }
bool operator!=(const String& text,const SignalAddress& addr) { return !addr.matches(text); }
BaseModule* feedbackTarget=nullptr;
std::vector<std::pair<String,String>> publications;
std::map<String,String> localCache;
void dispatch(const String& route,const String& val) {
  if (!feedbackTarget || publications.size()>=64) return;
  feedbackTarget->dataIn(route,val);
}
void pub_value(const SignalAddress& route,const String& val) {
  publications.push_back({route.text(),val});
  if (!feedbackTarget) return;
  if (route.route()==SignalAddress::Route::Local) dispatch(route.text(),val);
  if (route.route()==SignalAddress::Route::Module) {
    String text=route.text();
    size_t begin=text[1]=='/' ? 2 : 1,colon=text.find(':');
    if (colon!=String::npos && colon>begin && colon+1<text.size() && text.substr(begin,colon-begin)==feedbackTarget->url)
      dispatch("l"+text.substr(colon+1),val);
  }
}
void ModelSetLocalStart(const String& route,const String& value) {
  // The real local-task store dispatches synchronously only when the value changes.
  if (localCache.count(route) && localCache[route]==value) return;
  localCache[route]=value; publications.push_back({route,value}); dispatch("l"+route,value);
}
template<typename T> void ModelSetLocalStart(const String& route,T value) { ModelSetLocalStart(route,std::to_string(value)); }
template<typename T> void pub_value(const SignalAddress& route,T value) { pub_value(route,std::to_string(value)); }
enum Method { HTTP_GET,HTTP_POST };
struct Request {
  Method verb=HTTP_GET;
  std::vector<std::pair<String,String>> fields;
  String body;
  int status=0;
  Method method() { return verb; }
  int args() { return fields.size(); }
  String argName(int i) { return fields.at(i).first; }
  String arg(int i) { return fields.at(i).second; }
  String arg(const String& key) {
    for (const auto& f:fields) if (f.first==key) return f.second;
    return "";
  }
  bool hasArg(const String& key) {
    for (const auto& f:fields) if (f.first==key) return true;
    return false;
  }
  void send(int code,const char*,String result) { status=code; body=result; }
} server;
bool shortResponse=false;
template<class... Args> size_t serializeModelJson(Args&&... args) { return serializeJson(std::forward<Args>(args)...); }
size_t serializeModelJson(DynamicJsonDocument& doc,String& out) {
  size_t size=serializeJson(doc,out);
  if (shortResponse && size) { out.resize(out.size()-1); return size-1; }
  return size;
}
#define serializeJson serializeModelJson
'''
common = r'''
const String path="/config/motorstep00.json", url="/motorstep00", backup=path+".bak";
const String legacy=R"JSON({"addr_pos":"m/legacy/pos","addr_status":"m/legacy/status","addr_gcode":"m/legacy/gcode","addr_param":"m/legacy/params","addr_stop":"m/legacy/stop","addr_setpos":"m/legacy/setpos","addr_move":"m/legacy/move","addr_move_to":"m/legacy/target","addr_brake":"m/legacy/brake","max_speed":1000,"speed":300,"reverse":0,"mode":0,"mode_en":0,"axel":100,"step_per_unit":450})JSON";
DynamicJsonDocument response(8192);
void setup(const String& config=legacy) {
  disk.clear(); cuts.clear(); localCache.clear(); publications.clear(); commands.clear(); feedbackTarget=nullptr;
  step_motors[0].motor=GStepper<MOTOR_STEP_TYPE>{};
  if (!config.empty()) disk[path]=config;
  disk["/pages_base/motor_step.json"]=schema;
  failRead=failOpen=full=corrupt=shortResponse=false; failRename=0;
}
void idle() { step_motors[0].motor.active=false; commands.clear(); publications.clear(); localCache.clear(); }
int request(MotorStep_Model& d,Method method,std::initializer_list<std::pair<String,String>> fields) {
  server.verb=method; server.fields=fields; server.status=0;
  assert(d.config_http(url));
  response.clear(); assert(!deserializeJson(response,server.body));
  return server.status;
}
unsigned calls(const String& name) {
  unsigned count=0; for(const auto& e:commands) if(e.name==name) count++; return count;
}
'''
baseline = r'''
int main() {
  setup(); MotorStep_Model d(0); idle();
  unsigned n=writes;
  request(d,HTTP_GET,{{"addr_status","m/changed"},{"max_speed","1000"},{"speed","300"},
    {"axel","100"},{"step_per_unit","450"}});
  std::cout << "GET writes=" << writes-n << " driver_calls=" << commands.size() << '\n';
  bool ok=writes==n && commands.empty();
  setup(); MotorStep_Model p(0); idle(); n=writes;
  failOpen=true;
  int code=request(p,HTTP_POST,{{"addr_status","m/legacy/status"},{"max_speed","1000"},{"speed","301"},
    {"axel","100"},{"step_per_unit","450"}});
  failOpen=false;
  std::cout << "Failed POST status=" << code << " speed=" << p.speed << " addr_pos=" << p.addr_pos.text() << '\n';
  ok=ok && code>=400 && p.speed==300 && p.addr_pos=="m/legacy/pos" && writes==n;
  setup(); MotorStep_Model m(0); idle();
  feedbackTarget=&m; m.status=1; step_motors[0].motor.current=1; step_motors[0].motor.target=2;
  m.loopFast();
  std::cout << "Completion feedback setCurrent=" << calls("current") << " setTarget=" << calls("target") << '\n';
  ok=ok && !calls("current") && !calls("target");
  return ok ? 0 : 1;
}
'''
checks = r'''
void settingsTest() {
  setup(); MotorStep_Model d(0); idle();
  unsigned n=writes;
  assert(disk.count("/pages/motorstep00.json"));
  DynamicJsonDocument form(4096); assert(!deserializeJson(form,disk["/pages/motorstep00.json"]));
  assert(form["url"]==url && form["ports"]==true);
  assert(!d.config_http("/other"));
  assert(request(d,HTTP_GET,{{"addr_status","m/new"},{"speed","301"}})==200);
  assert(writes==n && commands.empty() && response["addr_status"]=="m/legacy/status" && response["speed"]==300);
  assert(request(d,HTTP_POST,{{"addr_pos","m/changed"}})==400);
  assert(request(d,HTTP_POST,{{"speed","301"},{"en_mode","1"}})==200);
  assert(writes==n+1 && commands.empty() && d.speed==301 && d.mode_en==1 && d.settingsPending);
  assert(d.addr_pos=="m/legacy/pos" && d.addr_move=="m/legacy/move" && d.step_per_unit==450);
  assert(disk[path].find("[-702,")!=String::npos);
  n=writes;
  assert(request(d,HTTP_POST,{{"speed","301"},{"mode_en","1"}})==200);
  assert(commands.empty() && writes==n);
  assert(request(d,HTTP_POST,{{"mode_en","1"},{"en_mode","1"}})==400);
  assert(request(d,HTTP_POST,{{"speed","300"},{"speed","300"}})==400);
  assert(request(d,HTTP_POST,{{"addr_move","m/legacy/stop"}})==400);
  assert(request(d,HTTP_POST,{{"addr_move","e/motorstep00:motorstep00.brake"}})==400);
  assert(d.addr_move=="m/legacy/move" && commands.empty() && writes==n);
  assert(request(d,HTTP_POST,{{"addr_move",""}})==200);
  assert(d.addr_move.empty() && d.addr_move_to=="m/legacy/target");
  MotorStep_Model restored(0); idle();
  assert(request(restored,HTTP_GET,{})==200 && restored.speed==301 && restored.mode_en==1 && restored.addr_move.empty());
  assert(restored.addr_move_to=="m/legacy/target" && restored.addr_param=="m/legacy/params");
}
void faultTest() {
  setup(); MotorStep_Model d(0); idle();
  const auto old=disk[path];
  unsigned n=writes;
  for(const auto key : {"0","-1","65536","1001","2.5","nan","inf","3foo",""})
    assert(request(d,HTTP_POST,{{"speed",key}})==400);
  for(const auto key : {"0","-1","nan","inf","1e-40","1e30","bad"})
    assert(request(d,HTTP_POST,{{"step_per_unit",key}})==400);
  assert(request(d,HTTP_POST,{{"axel","146"}})==400);
  assert(request(d,HTTP_POST,{{"max_speed","9"}})==400);
  assert(request(d,HTTP_POST,{{"reverse","2"}})==400);
  assert(request(d,HTTP_POST,{{"mode","2"}})==400);
  assert(request(d,HTTP_POST,{{"mode_en","-1"}})==400);
  assert(request(d,HTTP_POST,{{"addr_move",String("m/a\0b",5)}})==400);
  assert(commands.empty() && d.speed==300 && disk[path]==old && writes==n);
  for(int fault=0;fault<5;fault++) {
    failOpen=fault==0; full=fault==1; corrupt=fault==2;
    if(fault==3) failRename=renames+1;
    if(fault==4) failRename=renames+2;
    assert(request(d,HTTP_POST,{{"speed","301"},{"addr_move","m/new"}})==500);
    failOpen=full=corrupt=false; failRename=0;
    assert(commands.empty() && d.speed==300 && d.addr_move=="m/legacy/move" && disk[path]==old);
  }
  shortResponse=true; n=writes;
  assert(request(d,HTTP_POST,{{"speed","301"}})==500);
  shortResponse=false;
  assert(writes==n && d.speed==300 && commands.empty() && disk[path]==old);
  // Request capacity rejects long routes before changing any state.
  assert(request(d,HTTP_POST,{{"addr_move","m/"+String(3000,'x')}})==500);
  assert(d.speed==300 && commands.empty() && disk[path]==old);
}
void recoveryTest() {
  setup("!"); disk[backup]=legacy; MotorStep_Model d(0); idle();
  assert(d.recovered && request(d,HTTP_GET,{})==200 && disk[path]=="!");
  unsigned n=writes;
  assert(request(d,HTTP_POST,{})==200 && writes==n+1 && disk[backup]==legacy && !d.recovered && commands.empty());
  MotorStep_Model e(0); idle(); assert(!e.recovered && e.speed==300);
  setup("!"); MotorStep_Model invalid(0);
  assert(commands.empty() && request(invalid,HTTP_GET,{})==409 && request(invalid,HTTP_POST,{{"speed","1"}})==409);
  invalid.dataIn("lmotorstep00.move","10"); assert(commands.empty());
  invalid.dataIn("lmotorstep00.stop","1"); invalid.dataIn("lmotorstep00.brake","1");
  assert(calls("stop")==1 && calls("brake")==1);
  setup(R"JSON({"speed":300,"step_per_unit":0})JSON"); MotorStep_Model invalidScale(0);
  assert(commands.empty() && request(invalidScale,HTTP_GET,{})==409);
  setup(R"JSON({"speed":123})JSON"); MotorStep_Model partial(0); idle();
  assert(request(partial,HTTP_GET,{})==200 && partial.speed==123 && partial.addr_pos.empty() && partial.step_per_unit==450);
  setup(R"JSON({"addr_pos":"m/motorstep/pos","addr_gcode":"m/workshop/gcode"})JSON");
  MotorStep_Model factoryRoute(0); idle();
  assert(request(factoryRoute,HTTP_GET,{})==200 && factoryRoute.addr_pos.empty() &&
         factoryRoute.addr_gcode=="m/workshop/gcode");
}
void motionTest() {
  setup(); MotorStep_Model m(0); idle(); feedbackTarget=&m;
  auto& motor=step_motors[0].motor;
  assert(LocalAddress::parseLocal("lmotorstep00.speed", true));
  unsigned n=writes;
  assert(request(m,HTTP_POST,{{"speed","302"},{"reverse","1"},{"step_per_unit","400"}})==200);
  assert(writes==n+1 && m.settingsPending && commands.empty());
  m.dataIn("lmotorstep00.stop","1"); m.dataIn("lmotorstep00.brake","1");
  assert(commands.size()==2 && calls("stop")==1 && calls("brake")==1 && m.settingsPending);
  commands.clear();
  // A saved speed is still only a setting, including when the explicit command equals it.
  m.dataIn("lmotorstep00.speed","302");
  assert(calls("mode")==1 && calls("maxSpeed")==1 && calls("reverse")==1 && calls("acceleration")==1 && calls("speed")==1);
  assert(commands.back().value==302*400 && motor.active && !m.status && !m.settingsPending);
  assert(publications.size()==1 && publications.back()==std::make_pair(String("motorstep00.speed"),String("302")));
  const auto before=disk[path]; n=writes;
  commands.clear();
  assert(request(m,HTTP_POST,{{"addr_move","m/new"}})==409);
  assert(request(m,HTTP_POST,{{"reverse","0"}})==409);
  assert(request(m,HTTP_POST,{{"step_per_unit","450"}})==409);
  assert(request(m,HTTP_POST,{{"speed","302"}})==200);
  assert(commands.empty() && disk[path]==before && writes==n);
  m.dataIn("lmotorstep00.speed","302"); assert(commands.empty() && publications.size()==1);
  m.dataIn("m/legacy/params.speed","500");
  assert(m.speed==500 && calls("speed")==1 && commands.back().value==500*400);
  assert(publications.size()==2 && publications.back()==std::make_pair(String("motorstep00.speed"),String("500")));
  m.dataIn("lmotorstep00.speed","500"); assert(calls("speed")==1 && publications.size()==2);
  for (const auto bad : {"0","-1","1001","65536","xyz","400x","2.5","nan","inf"})
    m.dataIn("lmotorstep00.speed",bad);
  assert(calls("speed")==1 && m.speed==500);
  m.dataIn("lmotorstep00.speed","1"); m.dataIn("lmotorstep00.speed","1000");
  assert(calls("speed")==3 && m.speed==1000);
  m.dataIn("lmotorstep00.axel","125.5"); assert(m.axel==125.5f && calls("acceleration")==1);
  m.dataIn("lmotorstep00.move","10"); assert(calls("relative")==1 && commands.back().value==4000);
  m.dataIn("lmotorstep00.move_to","20"); assert(calls("target")==1 && commands.back().value==8000);
  m.dataIn("lmotorstep00.setpos","5"); assert(calls("current")==1 && motor.current==2000);
  m.dataIn("unknown","5"); m.dataIn("","5");
  for(const auto bad : {"NaN","inf","1e300","999999999999999999999","bad","3junk"}) {
    m.dataIn("lmotorstep00.move",bad); m.dataIn("lmotorstep00.move_to",bad); m.dataIn("lmotorstep00.setpos",bad);
  }
  assert(calls("relative")==1 && calls("target")==1 && calls("current")==1);
  motor.current=INT32_MAX-10; m.dataIn("lmotorstep00.move","1"); m.dataIn("lmotorstep00.move_to","-1");
  assert(calls("relative")==1 && calls("target")==1);
  motor.current=INT32_MIN+10; m.dataIn("lmotorstep00.move","-1"); m.dataIn("lmotorstep00.move_to","1");
  assert(calls("relative")==1 && calls("target")==1);
  m.dataIn("lmotorstep00.brake","1"); idle();
  assert(request(m,HTTP_POST,{{"addr_param","lmotorstep00"}})==200);
  m.dataIn("lmotorstep00.speed","400"); assert(m.speed==400 && calls("speed")==1);
}
void feedbackTest() {
  // Direct local and e-module aliases should never re-run our own command when publishing status.
  for(const auto type : {"lmotorstep00.setpos","emotorstep00:motorstep00.setpos","e/motorstep00:motorstep00.setpos"}) {
    setup(); MotorStep_Model m(0); idle(); feedbackTarget=&m;
    assert(request(m,HTTP_POST,{{"addr_setpos",type}})==200);
    m.status=1; step_motors[0].motor.current=1; step_motors[0].motor.target=2;
    m.loopFast();
    assert(calls("current")==0 && calls("target")==0 && step_motors[0].motor.current==1 && step_motors[0].motor.target==2);
  }
  // New cross-collisions reject, legacy collisions remain readable but movement is disabled.
  setup(R"JSON({"addr_status":"e/motorstep00:motorstep00.move_to","addr_stop":"mshared","addr_brake":"mshared"})JSON");
  MotorStep_Model m(0); assert(commands.empty());
  m.dataIn("lmotorstep00.move_to","1"); assert(commands.empty());
  m.dataIn("mshared","1"); assert(calls("brake")==1 && calls("stop")==0);
  m.dataIn("lmotorstep00.stop","1"); assert(calls("stop")==1);
  setup(R"JSON({"addr_param":"lmotorstep00","addr_move_to":"lmotorstep00.speed","addr_stop":"lmotorstep00.brake","addr_brake":"lmotorstep00.stop"})JSON");
  MotorStep_Model conflicted(0); assert(commands.empty());
  conflicted.dataIn("lmotorstep00.speed","801"); assert(calls("speed")==0 && calls("target")==0);
  conflicted.dataIn("lmotorstep00.stop","1"); conflicted.dataIn("lmotorstep00.brake","1");
  assert(calls("stop")==1 && calls("brake")==1);
  setup(R"JSON({"addr_stop":"mshared","addr_move":"mshared"})JSON");
  MotorStep_Model stopPriority(0); idle(); stopPriority.dataIn("mshared","1");
  assert(calls("stop")==1 && calls("target")==0);
  setup(R"JSON({"addr_brake":"mshared","addr_move":"mshared"})JSON");
  MotorStep_Model brakePriority(0); idle(); brakePriority.dataIn("mshared","1");
  assert(calls("brake")==1 && calls("target")==0);
  setup(); MotorStep_Model regular(0); idle(); regular.dataIn("m/legacy/stop","1");
  assert(calls("stop")==1 && commands.size()==1);
}
int main() {
  settingsTest(); faultTest(); recoveryTest(); motionTest(); feedbackTest();
  std::cout << "PASS: MOTOR_STEP settings, atomic persistence, deferred driver, bounds, old routes and direct feedback\n";
}
'''


def run(baseline_only=False):
    source=host.split('#include "storage_status.h"')[0].replace('explicit File(String p):','explicit File(String p=""):')
    source=source.replace('int(disk[path][pos++])','int((unsigned char)disk[path][pos++])').replace('path == "/state.tmp"','path == "/config/motorstep00.json.tmp"')
    source+=part(base/'config_f.h','inline bool loadJsonFile','\n#endif')
    source+=part(base/'define.h','#ifndef loadStr','#ifndef loadIntMin')
    source+=part(base/'define.h','#ifndef varToDict','#ifndef varToDictArr')
    source+=part(base/'define.h','#ifndef serverGetInt','#ifndef serverGetArrInt')
    source+=part(base/'define.h','#ifndef tryLoad','#ifndef sensor_test')
    source+=fixture
    source+=f'const char* schema=R"JSON({page.read_text()})JSON";\n'
    actual=module.read_text().replace('#include <GyverStepper.h>','').replace('private:\n','public:\n',1)
    actual=actual.replace('String(uint32_t(speed))','std::to_string(uint32_t(speed))').replace('String position(stepper.getCurrent()/step_per_unit);','String position=std::to_string(stepper.getCurrent()/step_per_unit);').replace('String target(stepper.getTarget()/step_per_unit);','String target=std::to_string(stepper.getTarget()/step_per_unit);').replace('String(status)','std::to_string(status)').replace('String(stepper.getCurrent()/step_per_unit)','std::to_string(stepper.getCurrent()/step_per_unit)').replace('String(stepper.getTarget()/step_per_unit)','std::to_string(stepper.getTarget()/step_per_unit)')
    with TemporaryDirectory() as tmp:
        binary=Path(tmp)/'motor_step'
        subprocess.run(['g++','-std=c++11','-fsanitize=undefined','-fno-sanitize-recover=all','-I',base,
                        '-I',ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src','-x','c++','-','-o',binary],
                        input=source+actual+common+(baseline if baseline_only else checks),text=True,check=True)
        subprocess.run([binary],cwd=tmp,check=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--baseline',action='store_true')
    run(parser.parse_args().baseline)
