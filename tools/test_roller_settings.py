"""Compile actual ROLLER_BLINDS with RAM FS and mock commands. No devices or network."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_settings_storage import ROOT, base, host, part

page = ROOT / 'data/pages_base/roller_binds.json'
module = ROOT / 'src/module/roller_binds.h'
fixture = r'''
#include "signal_address.h"
using boolean = bool;
using byte = uint8_t;
#define ROLLER_BLINDS_COUNT 1
#define ROLLER_BLINDS {{1,1,2,1,"Roller"}}
#define ISR_PREFIX
#define INPUT 0
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
void pinMode(int,int) {}
int digitalRead(int) { return 0; }
int digitalPinToInterrupt(int pin) { return pin; }
void attachInterrupt(int,void(*)(),int) {}
struct BaseModule { String name,url; virtual void dataIn(const String&, const String&) {} };
void addModel(BaseModule*) {}
template<class... T> void to_debug(int,T...) {}
String PrintBytes(byte value) {
  char buf[3]; snprintf(buf,sizeof(buf),"%02x",value); return buf;
}
int StringToInt(const String& value) { return atoi(value.c_str()); }
bool operator==(const String& text,const SignalAddress& addr) { return addr.matches(text); }
bool operator!=(const String& text,const SignalAddress& addr) { return !addr.matches(text); }
struct Event { String address; int value; unsigned writeCount; };
std::vector<Event> commands, local;
BaseModule* feedbackTarget = nullptr;
void pub_value(const SignalAddress& route,int value) {
  commands.push_back({route.text(),value,writes});
  if (!feedbackTarget || commands.size()>=16) return;
  if (route.route()==SignalAddress::Route::Local)
    feedbackTarget->dataIn(route.text(),std::to_string(value));
  // The module dispatcher strips the scope, then adds the local prefix.
  if (route.route()==SignalAddress::Route::Module) {
    String text=route.text();
    size_t begin=text[1]=='/' ? 2 : 1, colon=text.find(':');
    if (colon!=String::npos && colon>begin && colon+1<text.length() &&
        text.substr(begin,colon-begin)==feedbackTarget->url)
      feedbackTarget->dataIn("l"+text.substr(colon+1),std::to_string(value));
  }
}
void ModelSetLocalStart(const String& route,int value) { local.push_back({route,value,writes}); }
void ModelSendSocket(const String&, const String&) {}
enum Method { HTTP_GET, HTTP_POST };
struct Request {
  Method verb = HTTP_GET;
  std::vector<std::pair<String,String>> fields;
  String body;
  int status = 0;
  Method method() { return verb; }
  int args() { return fields.size(); }
  String argName(int i) { return fields.at(i).first; }
  String arg(int i) { return fields.at(i).second; }
  String arg(const String& key) {
    for (const auto& f : fields) if (f.first == key) return f.second;
    return "";
  }
  bool hasArg(const String& key) {
    for (const auto& f : fields) if (f.first == key) return true;
    return false;
  }
  void send(int code,const char*,String data) { status=code; body=data; }
} server;
DynamicJsonDocument JSON(2048),root(1024);
File configFile("");
void tryLoad(const char*,const String& path,JsonDocument& doc,size_t) { loadJsonFile(path,doc); }
void trySave(const char*,const String& path,JsonDocument& doc) { saveJsonFileAtomic(path,doc); }
void setParamToInput(JsonDocument& doc,const String& name,const char* key,const String& value) {
  for (JsonObject field : doc["data"].as<JsonArray>())
    if (field["name"] == name) field[key]=value;
}
bool shortResponse = false;
template<class... Args> size_t serializeModelJson(Args&&... args) {
  return serializeJson(std::forward<Args>(args)...);
}
size_t serializeModelJson(DynamicJsonDocument& doc,String& out) {
  size_t size=serializeJson(doc,out);
  if (shortResponse && size) { out.resize(out.size()-1); return size-1; }
  return size;
}
#define serializeJson serializeModelJson
'''
common = r'''
const String path="/config/roller-binds-00.json", url="/roller-binds-00", backup=path+".bak";
const String legacy=R"JSON({"max_pos":255,"pos":100,"addr_up":"lrelay.up","addr_down":"m/legacy/down","addr_pos":"e/legacy/pos"})JSON";
DynamicJsonDocument response(4096);
void setup(const String& config=legacy) {
  disk.clear(); JSON.clear(); root.clear();
  if (!config.empty()) disk[path]=config;
  disk["/pages_base/roller_binds.json"]=schema;
  commands.clear(); local.clear();
  feedbackTarget=nullptr; afterRename=nullptr;
}
ROLLER_BLINDS_STRUCT pins={1,1,2,1,"Roller"};
void request(ROLLER_BLINDS_MODULE& d,Method method,std::initializer_list<std::pair<String,String>> fields,int code=200) {
  server.verb=method; server.fields=fields; server.status=0;
  assert(d.config_http(url));
  if (server.status!=code) std::cerr << "Expected " << code << " got " << server.status << ": " << server.body << '\n';
  assert(server.status==code && !deserializeJson(response,server.body));
}
void read(ROLLER_BLINDS_MODULE& d,long maximum,int position,const String& up="lrelay.up",const String& down="m/legacy/down",const String& source="e/legacy/pos") {
  request(d,HTTP_GET,{});
  assert(response["max_pos"]==maximum && response["pos"]==position);
  assert(response["addr_up"]==up && response["addr_down"]==down && response["addr_pos"]==source);
}
void expect(const String& up,int a,const String& down,int b) {
  assert(commands.size()==2);
  assert(commands[0].address==up && commands[0].value==a);
  assert(commands[1].address==down && commands[1].value==b);
  commands.clear();
}
void boot(ROLLER_BLINDS_MODULE& d) {
  d.loopFast(); expect("lrelay.up",0,"m/legacy/down",0);
}
'''
baseline = r'''
int main() {
  setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  auto before=disk[path]; unsigned count=writes;
  request(d,HTTP_GET,{{"calibration","1"}});
  bool moved=!commands.empty();
  std::cout << "BASELINE GET calibration commands=" << commands.size() << '\n';
  commands.clear();
  request(d,HTTP_GET,{{"max_pos","128"},{"pos","255"},{"addr_up","lrelay.up"},
                     {"addr_down","m/legacy/down"},{"addr_pos","e/legacy/pos"}});
  std::cout << "BASELINE GET settings writes=" << writes-count << " commands=" << commands.size() << '\n';
  return moved && disk[path]!=before ? 1 : 0;
}
'''
review_checks = r'''
ROLLER_BLINDS_MODULE* endTarget=nullptr;
void endSignal() { endTarget->interrupt_end(); }
int reviewRequest(ROLLER_BLINDS_MODULE& d,std::initializer_list<std::pair<String,String>> fields) {
  server.verb=HTTP_POST; server.fields=fields; server.status=0;
  assert(d.config_http(url));
  assert(!deserializeJson(response,server.body));
  return server.status;
}
bool pendingStopTest() {
  setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  request(d,HTTP_POST,{{"pos","255"}});
  expect("lrelay.up",255,"m/legacy/down",0);
  endTarget=&d; afterRename=endSignal;
  int status=reviewRequest(d,{{"pos","50"}});
  DynamicJsonDocument saved(2048);
  assert(loadJsonFile(path,saved));
  bool ok=status==409 && d.nead_stop && d.is_move && commands.empty() && d.pos==50 && saved["pos"]==50;
  std::cout << "ISR during save: HTTP=" << status << ", pending STOP=" << d.nead_stop
    << ", movement commands=" << commands.size() << ", position RAM=" << int(d.pos) << '\n';
  commands.clear(); d.loopFast(); expect("lrelay.up",0,"m/legacy/down",0);
  assert(!d.is_move);
  read(d,255,50);
  return ok;
}
bool feedbackTest() {
  setup(R"JSON({"max_pos":255,"pos":100,"addr_up":"lrelay.up","addr_down":"lrelay.down","addr_pos":"lrelay.down"})JSON");
  ROLLER_BLINDS_MODULE d(pins,0);
  d.loopFast(); expect("lrelay.up",0,"lrelay.down",0);
  feedbackTarget=&d;
  int status=reviewRequest(d,{{"pos","50"}});
  bool ok=status==409 && commands.empty() && d.pos==100;
  std::cout << "Output feedback: HTTP=" << status << ", commands=" << commands.size()
    << ", position RAM=" << int(d.pos) << '\n';
  feedbackTarget=nullptr;
  return ok;
}
bool moduleFeedbackTest() {
  setup(R"JSON({"max_pos":255,"pos":100,"addr_up":"lrelay.up","addr_down":"e/roller-binds-00:roller-binds-00.pos","addr_pos":"e/legacy/pos"})JSON");
  ROLLER_BLINDS_MODULE d(pins,0);
  d.loopFast(); expect("lrelay.up",0,"e/roller-binds-00:roller-binds-00.pos",0);
  feedbackTarget=&d;
  int status=reviewRequest(d,{{"pos","50"}});
  bool ok=status==409 && commands.empty() && d.pos==100;
  std::cout << "Own module route feedback: HTTP=" << status << ", commands=" << commands.size()
    << ", position RAM=" << int(d.pos) << '\n';
  feedbackTarget=nullptr;
  return ok;
}
'''
review_baseline = r'''
int main() {
  bool a=pendingStopTest(), b=feedbackTest(), c=moduleFeedbackTest();
  return a && b && c ? 0 : 1;
}
'''
checks = r'''
void settingsTest() {
  setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  DynamicJsonDocument form(4096);
  assert(!deserializeJson(form,disk["/pages/roller-binds-00.json"]));
  assert(form["type"]=="group" && form["url"]==url && form["title"]=="Roller");
  assert(form["data"][0]["data"][0]["update"]=="roller-binds-00.mp");
  assert(form["data"][0]["data"][1]["direction"]=="out" && form["data"][0]["data"][2]["direction"]=="out");
  assert(form["data"][0]["data"][3]["direction"]=="in" && form["data"][1]["data"][0]["name"]=="pos");
  assert(form["data"][2]["data"][0]["vars"]["calibration"]==1);
  unsigned count=writes;
  assert(!d.config_http("/other"));
  request(d,HTTP_GET,{{"calibration","1"},{"max_pos","0"},{"pos","255"},{"addr_up","lwrong"}});
  assert(commands.empty() && disk[path]==legacy && writes==count);
  read(d,255,100);
  request(d,HTTP_POST,{{"max_pos","255"},{"pos","100"},{"calibration","0"},{"addr_up","lrelay.up"},
                       {"addr_down","m/legacy/down"},{"addr_pos","e/legacy/pos"}});
  assert(commands.empty() && disk[path]==legacy && writes==count);
  request(d,HTTP_POST,{{"max_pos","200"},{"pos","100"}});
  assert(commands.empty() && writes==count+1 && d.count==100);
  read(d,200,100);
  request(d,HTTP_POST,{{"max_pos","200"},{"pos","101"}},400);
  request(d,HTTP_POST,{{"max_pos","250"},{"calibration","1"}},400);
  request(d,HTTP_POST,{{"pos","10"},{"calibration","1"}},400);
  request(d,HTTP_POST,{{"addr_pos","lclock.timestamp"}});
  read(d,200,100,"lrelay.up","m/legacy/down","lclock.timestamp");
  assert(commands.empty());
  assert(disk[path].find("[-701,")!=String::npos && disk[path].find("[-702,")!=String::npos);
  count=writes;
  ROLLER_BLINDS_MODULE reloaded(pins,0); boot(reloaded);
  assert(writes==count);
  read(reloaded,200,100,"lrelay.up","m/legacy/down","lclock.timestamp");
  DynamicJsonDocument val(1024); val.to<JsonArray>(); reloaded.val(val);
  assert(val[0]["type"]=="out.analog" && val[0]["code"]=="roller-binds-00.pos" && val[0]["mqtt"]=="lclock.timestamp");
  request(reloaded,HTTP_POST,{{"addr_pos",""}});
  read(reloaded,200,100,"lrelay.up","m/legacy/down","");
  assert(commands.empty());
  for (const String invalid : {"-1","2147483648","99999999999999999","abc","1.5",""," 12","12x"})
    request(d,HTTP_POST,{{"max_pos",invalid}},400);
  for (const String invalid : {"-1","256","99999999999999","","1e2","1.5"," 12"}) {
    request(d,HTTP_POST,{{"pos",invalid}},400);
    d.dataIn("lroller-binds-00.pos",invalid);
  }
  request(d,HTTP_POST,{{"pos","1"},{"pos","2"}},400);
  request(d,HTTP_POST,{{"pos","1"},{"count","1"}},400);
  request(d,HTTP_POST,{{"calibration","2"}},400);
  request(d,HTTP_POST,{{"addr_up","lA"},{"addr_up","lB"}},400);
  request(d,HTTP_POST,{{"addr_pos",String("lA\0B",4)}},400);
  assert(commands.empty());
}
void motionTest() {
  setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  unsigned count=writes;
  request(d,HTTP_POST,{{"pos","100"}});
  assert(commands.empty() && writes==count);
  request(d,HTTP_POST,{{"pos","255"}});
  assert(commands[0].writeCount==count+1 && commands[1].writeCount==count+1);
  expect("lrelay.up",255,"m/legacy/down",0);
  assert(d.is_move && d.end_pos==255);
  request(d,HTTP_POST,{{"addr_up","lNEW"}},409);
  request(d,HTTP_POST,{{"addr_down","m/other"}},409);
  request(d,HTTP_POST,{{"addr_pos","lother"}},409);
  request(d,HTTP_POST,{{"max_pos","0"}},409);
  request(d,HTTP_POST,{{"calibration","1"}},409);
  request(d,HTTP_POST,{{"max_pos","255"},{"pos","255"}}); // unchanged legacy Save
  request(d,HTTP_POST,{{"pos","255"}}); // repeated command
  assert(commands.empty() && writes==count+1);
  for (int i=0;i<155;i++) d.interrupt_counter();
  request(d,HTTP_POST,{{"addr_up","lNEW"}},409); // STOP still pending
  d.loopFast(); expect("lrelay.up",0,"m/legacy/down",0);
  assert(!d.is_move && d.count==255);
  request(d,HTTP_POST,{{"addr_up","lNEW"}});
  assert(commands.empty());
  request(d,HTTP_POST,{{"count","0"}}); // legacy command alias
  expect("lNEW",0,"m/legacy/down",255);
  assert(d.pos==0 && d.end_pos==0);
  for (int i=0;i<255;i++) d.interrupt_counter();
  d.loopFast(); expect("lNEW",0,"m/legacy/down",0);
  d.dataIn("e/legacy/pos","10");
  expect("lNEW",255,"m/legacy/down",0);
  assert(local.back().address=="roller-binds-00.pos" && local.back().value==10);
  d.interrupt_end(); d.loopFast(); expect("lNEW",0,"m/legacy/down",0);
  size_t before=local.size(); d.dataIn("lroller-binds-00.pos","20");
  expect("lNEW",255,"m/legacy/down",0);
  assert(local.size()==before); // canonical local command does not re-publish
  d.interrupt_end(); d.loopFast(); expect("lNEW",0,"m/legacy/down",0);
  request(d,HTTP_POST,{{"addr_down",""}});
  request(d,HTTP_POST,{{"pos","255"}},409);
  request(d,HTTP_POST,{{"calibration","1"}},409);
  assert(commands.empty());
  request(d,HTTP_POST,{{"addr_down","lNEW"}}); // identical targets cannot move
  request(d,HTTP_POST,{{"pos","255"}},409);
}
void failureTest() {
  for (int fault=0;fault<5;fault++) {
    setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
    auto before=disk;
    if (fault==0) failOpen=true;
    if (fault==1) full=true;
    if (fault==2) failRename=renames+1;
    if (fault==3) failRename=renames+2;
    if (fault==4) shortResponse=true;
    request(d,HTTP_POST,{{"pos","255"}},500);
    failOpen=full=shortResponse=false;
    assert(commands.empty() && disk==before && !d.is_move && d.pos==100 && d.end_pos==100);
    if (fault==0) failOpen=true;
    if (fault==1) full=true;
    if (fault==2) failRename=renames+1;
    if (fault==3) failRename=renames+2;
    if (fault==4) shortResponse=true;
    request(d,HTTP_POST,{{"addr_up","lNEW"}},500);
    failOpen=full=shortResponse=false;
    assert(commands.empty() && disk==before);
    read(d,255,100);
  }
  setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  auto before=disk; failOpen=true;
  d.dataIn("e/legacy/pos","255");
  failOpen=false; assert(disk==before && commands.empty() && d.pos==100);
  shortResponse=true;
  request(d,HTTP_POST,{{"calibration","1"}},500);
  shortResponse=false; assert(commands.empty() && !d.on_test);
  request(d,HTTP_POST,{{"calibration","1"}}); expect("lrelay.up",0,"m/legacy/down",255);
  d.interrupt_end(); d.loopFast(); expect("lrelay.up",0,"m/legacy/down",0);
  failOpen=true; d.loop(); assert(d.calibrationPendingSave && commands.empty() && disk[path]==legacy);
  request(d,HTTP_POST,{{"pos","100"}},500); // same position after failed calibration must save first
  assert(commands.empty());
  failOpen=false;
  request(d,HTTP_POST,{{"pos","100"}});
  expect("lrelay.up",255,"m/legacy/down",0);
  assert(!d.calibrationPendingSave && disk[path]!=legacy);
}
void recoveryTest() {
  for (const String invalid : {"!", "[]", "{\"max_pos\":-1}", "{\"pos\":256}", "{\"addr_up\":7}"}) {
    setup(invalid); ROLLER_BLINDS_MODULE d(pins,0);
    unsigned count=writes; d.loopFast();
    request(d,HTTP_GET,{},409);
    request(d,HTTP_POST,{{"calibration","1"}},409);
    d.dataIn("lroller-binds-00.pos","255");
    assert(commands.empty() && disk[path]==invalid && writes==count);
  }
  setup("!"); disk[backup]=legacy; ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  read(d,255,100); assert(d.recovered);
  request(d,HTTP_POST,{{"addr_pos","e/new"}});
  assert(disk[backup]==legacy && disk[path]!="!" && !d.recovered);
  ROLLER_BLINDS_MODULE reloaded(pins,0); boot(reloaded);
  read(reloaded,255,100,"lrelay.up","m/legacy/down","e/new");
  setup(""); ROLLER_BLINDS_MODULE missing(pins,0);
  request(missing,HTTP_GET,{});
  assert(response["max_pos"]==0 && response["pos"]==0 && response["addr_up"]=="lgpio-20.6" && !disk.count(path));
  setup("{\"max_pos\":\"255\",\"pos\":\"0\"}"); ROLLER_BLINDS_MODULE partial(pins,0);
  request(partial,HTTP_GET,{}); assert(response["max_pos"]==255 && response["pos"]==0 && response["addr_down"]=="lgpio-20.7");
}
void boundaryTest() {
  setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  request(d,HTTP_POST,{{"max_pos","2147483647"}});
  assert(commands.empty() && d.count==100);
  request(d,HTTP_POST,{{"pos","255"}});
  expect("lrelay.up",255,"m/legacy/down",0);
  assert(d.end_pos==INT32_MAX);
  d.count=INT32_MAX-1; d.interrupt_counter(); d.interrupt_counter();
  assert(d.count==INT32_MAX);
  d.loopFast(); expect("lrelay.up",0,"m/legacy/down",0);
  ROLLER_BLINDS_MODULE reloaded(pins,0); boot(reloaded);
  assert(reloaded.count==INT32_MAX && reloaded.end_pos==INT32_MAX);
  request(reloaded,HTTP_POST,{{"pos","254"}});
  expect("lrelay.up",0,"m/legacy/down",255);
  assert(reloaded.end_pos==(int64_t(INT32_MAX)*254/255));
  reloaded.interrupt_end(); reloaded.loopFast(); expect("lrelay.up",0,"m/legacy/down",0);
  request(reloaded,HTTP_POST,{{"calibration","1"}});
  expect("lrelay.up",0,"m/legacy/down",255);
  reloaded.interrupt_counter(); assert(reloaded.max_pos==INT32_MAX && reloaded.nead_stop);
  reloaded.loopFast(); expect("lrelay.up",0,"m/legacy/down",0); reloaded.loop();
  assert(!reloaded.on_test);
  request(reloaded,HTTP_POST,{{"max_pos","0"}});
  request(reloaded,HTTP_POST,{{"pos","0"}}); assert(commands.empty() && reloaded.pos==0);
  request(reloaded,HTTP_POST,{{"pos","255"}}); assert(commands.empty() && reloaded.pos==255);
}
void longRouteTest() {
  setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  String route="m/"+String(1200,'x');
  request(d,HTTP_POST,{{"addr_pos",route}});
  read(d,255,100,"lrelay.up","m/legacy/down",route);
  ROLLER_BLINDS_MODULE reloaded(pins,0); boot(reloaded);
  read(reloaded,255,100,"lrelay.up","m/legacy/down",route);
  auto before=disk; unsigned count=writes;
  request(d,HTTP_POST,{{"addr_up","m/"+String(1100,'y')}},500);
  assert(commands.empty() && disk==before && writes==count);
  read(d,255,100,"lrelay.up","m/legacy/down",route);
}
void startupFeedbackTest() {
  const char* routes[][3] = {
    {"lrelay.up","lrelay.down","lrelay.up"},
    {"lrelay.up","lrelay.down","lrelay.down"},
    {"lroller-binds-00.pos","lrelay.down","e/legacy/pos"},
    {"lrelay.up","lroller-binds-00.pos","e/legacy/pos"},
    {"m/relay/up","m/relay/down","m/relay/up"},
    {"eroller-binds-00:roller-binds-00.pos","lrelay.down","e/legacy/pos"},
    {"lrelay.up","eroller-binds-00:roller-binds-00.pos","e/legacy/pos"},
    {"e/roller-binds-00:roller-binds-00.pos","lrelay.down","e/legacy/pos"},
    {"lrelay.up","e/roller-binds-00:roller-binds-00.pos","e/legacy/pos"},
    {"lrelay.up","e/roller-binds-00:other","e/legacy/pos"}
  };
  for (const auto& r : routes) {
    DynamicJsonDocument saved(1024);
    saved["max_pos"]=255; saved["pos"]=100;
    saved["addr_up"]=r[0]; saved["addr_down"]=r[1]; saved["addr_pos"]=r[2];
    String config; serializeJson(saved,config);
    setup(config); ROLLER_BLINDS_MODULE d(pins,0); feedbackTarget=&d;
    unsigned before=writes;
    d.loopFast(); expect(r[0],0,r[1],0);
    assert(d.pos==100 && !d.is_move && before==writes);
    request(d,HTTP_POST,{{"pos","50"}},409);
    request(d,HTTP_POST,{{"calibration","1"}},409);
    d.dataIn(r[2],"255"); d.dataIn("lroller-binds-00.pos","255");
    assert(commands.empty() && before==writes && d.pos==100 && !d.is_move);
    feedbackTarget=nullptr;
  }
}
void foreignModuleTest() {
  setup(R"JSON({"max_pos":255,"pos":100,"addr_up":"eroller-binds-01:whatever","addr_down":"e/roller-binds-00-other:whatever","addr_pos":"e/legacy/pos"})JSON");
  ROLLER_BLINDS_MODULE d(pins,0); feedbackTarget=&d;
  d.loopFast(); expect("eroller-binds-01:whatever",0,"e/roller-binds-00-other:whatever",0);
  request(d,HTTP_POST,{{"pos","50"}});
  expect("eroller-binds-01:whatever",0,"e/roller-binds-00-other:whatever",255);
  assert(d.pos==50 && d.is_move);
  d.interrupt_end(); d.loopFast(); expect("eroller-binds-01:whatever",0,"e/roller-binds-00-other:whatever",0);
  request(d,HTTP_POST,{{"calibration","1"}});
  expect("eroller-binds-01:whatever",0,"e/roller-binds-00-other:whatever",255);
  feedbackTarget=nullptr;
}
void idleStopDuringSaveTest() {
  setup(); ROLLER_BLINDS_MODULE d(pins,0); boot(d);
  endTarget=&d; afterRename=endSignal;
  request(d,HTTP_POST,{{"addr_up","lNEW"}});
  assert(commands.empty() && d.nead_stop && !d.is_move);
  d.loopFast(); expect("lNEW",0,"m/legacy/down",0);
  read(d,255,100,"lNEW");
}
int main() {
  settingsTest(); motionTest(); failureTest(); recoveryTest(); boundaryTest(); longRouteTest();
  assert(pendingStopTest()); assert(feedbackTest()); assert(moduleFeedbackTest());
  startupFeedbackTest(); foreignModuleTest(); idleStopDuringSaveTest();
  std::cout << "PASS: roller GET/POST, legacy/packed, no-op, rollback, STOP old targets, bounds, calibration, recovery\n";
}
'''

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--baseline', action='store_true')
    parser.add_argument('--review-baseline', action='store_true')
    args = parser.parse_args()
    source = host.split('#include "storage_status.h"')[0].replace(
        'int(disk[path][pos++])', 'int((unsigned char)disk[path][pos++])')
    source = source.replace('struct FS {','void (*afterRename)() = nullptr;\nstruct FS {').replace(
        'disk[b]=disk[a]; disk.erase(a); cuts.push_back(disk);',
        'disk[b]=disk[a]; disk.erase(a); cuts.push_back(disk); if(afterRename) { auto f=afterRename; afterRename=nullptr; f(); }')
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += part(base / 'define.h', '#ifndef loadStr', '#ifndef loadIntMin')
    source += part(base / 'define.h', '#ifndef varToDict', '#ifndef varToDictArr')
    source += part(base / 'define.h', '#ifndef serverGetInt', '#ifndef serverGetArrInt')
    source += fixture
    source += f'const char* schema=R"JSON({page.read_text()})JSON";\n'
    source += module.read_text().replace('String(max_pos)', 'std::to_string(max_pos)').replace('private:\n', 'public:\n', 1)
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++','-std=c++11','-fsanitize=undefined','-fno-sanitize-recover=all','-I',base,
                        '-I',ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x','c++','-','-o',binary], input=source+common+(baseline if args.baseline else review_checks+(review_baseline if args.review_baseline else checks)),text=True,check=True)
        subprocess.run([binary],cwd=tmp,check=True)
