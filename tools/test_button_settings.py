"""Actual-source host checks of BUTTONS/BUTTONS_LONG, with RAM FS and recorded events.

--baseline checks only the safe original GET-with-address defect. The full
acceptance tests require the firmware fix; they include malformed old files.
No board or network access.
"""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part

modules = ROOT / 'src/module'
pages = ROOT / 'data/pages_base'

fixture = r'''
#include <algorithm>
#include <climits>
using byte = uint8_t;
using boolean = bool;
using std::min;
using std::max;
#define MQTT_CLIENT
#define T_PERIOD 10
#define BTN_MIN_INTERVAL 3
struct MqttTopicSet {
  std::vector<String> topics;
  void add(const SignalAddress& addr) { topics.push_back(addr.text()); }
  void add(const String& addr) { topics.push_back(addr); }
};
struct BaseModule {
  String name, url;
  virtual void collectMqtt(MqttTopicSet&) {}
};
void to_debug(int, const char*) {}
void to_debug(int, const char*, const char*) {}
void to_debug(int, const char*, const String&) {}
int StringToInt(const String& value) { return atoi(value.c_str()); }
bool operator==(const String& text, const SignalAddress& address) { return address.matches(text); }
bool operator!=(const String& text, const SignalAddress& address) { return !address.matches(text); }
struct Event { String addr, value; };
std::vector<Event> localEvents, published;
unsigned mqttRefreshes;
void mqttRequestTopics() { mqttRefreshes++; }
void ModelSetLocalStart(const String& addr, const String& value) { localEvents.push_back({addr,value}); }
void ModelSetLocalStart(const String& addr, int value) { ModelSetLocalStart(addr,std::to_string(value)); }
void pub_value(const String& addr, const String& value) { published.push_back({addr,value}); }
void pub_value(const String& addr, unsigned int value) { pub_value(addr,std::to_string(value)); }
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
  String arg(const String& name) {
    for (const auto& f : fields) if (f.first == name) return f.second;
    return "";
  }
  bool hasArg(const String& name) {
    for (const auto& f : fields) if (f.first == name) return true;
    return false;
  }
  void send(int code, const char*, String data) { status = code; body = data; }
} server;
'''

common = r'''
DynamicJsonDocument response(4096);
void get() { server.verb = HTTP_GET; server.fields.clear(); }
void post(std::initializer_list<std::pair<String,String>> fields) {
  server.verb = HTTP_POST; server.fields = fields;
}
template<class T> int call(T& d, const String& url) {
  server.status = 0;
  assert(d.config_http(url));
  assert(server.status && !deserializeJson(response,server.body));
  return server.status;
}
template<class T> void request(T& d, const String& url, int status) {
  int actual = call(d,url);
  if (actual != status) std::cerr << url << ": HTTP " << actual << ", expected " << status << "\n";
  assert(actual == status);
}
void clearEvents() { localEvents.clear(); published.clear(); }
void seedPage() {
  disk.clear();
  disk["/pages_base/buttons.json"] = shortSchema;
  disk["/pages_base/buttons_long.json"] = longSchema;
  clearEvents();
}
String config(bool longMode, int method=0, int after=10, int period=5, int pause=5, int start=1,
              int count=2, const String& route="m/legacy/state") {
  DynamicJsonDocument d(4096);
  d["addr_out"]=route;
  d["long_after"]=after;
  d["long_period"]=period;
  d["method_send"]=method;
  if (longMode) d["start_send"]=start;
  else { d["max_pause"]=pause; d["method_long"]=0; }
  auto rows=d.createNestedArray("buttons");
  const String addr[]={"lclock.timestamp","m/input1","linput2","linput3"};
  assert(count>=0 && count<=4);
  for (int i=0;i<count;i++) {
    auto r=rows.createNestedObject();
    r["addr"]=addr[i]; r["off"]=i==1 ? "OFF" : "0";
  }
  String text; serializeJson(d,text); return text;
}
template<class T> void ticks(T& d, unsigned n) { while(n--) d.loop(); }
template<class T> void assertCode(T& d,const String& code) {
  DynamicJsonDocument doc(2048); doc.to<JsonArray>();
  d.val(doc);
  assert(doc.size()==1 && doc[0]["code"]==code && doc[0]["type"]=="in.analog");
}
void event(const String& code, const String& value, const String& route, const String& sent) {
  assert(!localEvents.empty() && !published.empty());
  assert(localEvents.back().addr==code && localEvents.back().value==value);
  assert(published.back().addr==route && published.back().value==sent);
}
'''

baseline = r'''
// No config, so the old load() takes the early false return. No malformed
// array, no non-void fallthrough, no hardware. Only the GET write is probed.
template<class T> bool safeGet(const String& code) {
  seedPage();
  T d("test",0);
  auto before=disk; unsigned n=writes;
  get(); server.fields={{"addr_out","m/legacy/should-not-write"},{"long_after","7"}};
  int status=call(d,"/"+code);
  bool changed=before!=disk || writes!=n;
  std::cout << "GET /" << code << "?addr_out=... status=" << status
            << " config_created=" << disk.count("/config/"+code+".json")
            << " writes=" << (writes-n) << std::endl;
  return status==200 && !changed;
}
int main() {
  bool first=safeGet<BUTTON_Model>("button0");
  bool second=safeGet<BUTTON_LONG_Model>("btn-lg0");
  assert(first && second);
}
'''

checks = r'''
template<class T> void settingsTest(bool longMode, const String& code) {
  const String path="/config/"+code+".json", url="/"+code;
  seedPage();
  const String legacy=config(longMode);
  disk[path]=legacy;
  T d("test",0);
  const String page="/pages/"+code+".json";
  DynamicJsonDocument generated(4096);
  assert(disk.count(page) && !deserializeJson(generated,disk[page]) && generated["url"]==url);
  unsigned n=writes, mqtt=mqttRefreshes;
  auto before=disk;
  get(); server.fields={{"addr_out","m/changed"},{"long_after","1"},{"input[]","lwrong"}};
  request(d,url,200);
  assert(response["addr_out"]=="m/legacy/state" && response["long_after"]==10);
  assert(response["input"].size()==2 && response["input"][0]=="lclock.timestamp");
  assert(response["input_off_st"][1]=="OFF");
  assert(disk==before && writes==n && mqttRefreshes==mqtt);

  // Full unchanged legacy POST must keep the exact stored bytes.
  post({{"addr_out","m/legacy/state"},{"long_after","10"},{"long_period","5"},
        {"input[]","lclock.timestamp"},{"input[]","m/input1"},{"input_off_st[]","0"},
        {"input_off_st[]","OFF"},{"method_send","0"}});
  server.fields.push_back(longMode ? std::make_pair(String("start_send"),String("1")) :
                                      std::make_pair(String("max_pause"),String("5")));
  if(!longMode) server.fields.push_back({"method_long","0"});
  request(d,url,200);
  assert(disk==before && writes==n && mqttRefreshes==mqtt);

  post({{"long_after","8"}}); request(d,url,200);
  assert(response["long_after"]==8 && response["long_period"]==5);
  assert(response["addr_out"]=="m/legacy/state" && response["method_send"]==0);
  assert(response["input"].size()==2 && response["input"][1]=="m/input1");
  T reload("test",0); get(); request(reload,url,200);
  assert(response["long_after"]==8 && response["input_off_st"][1]=="OFF");
  assertCode(reload,code);

  // Same settings after reload, no mutation or extra MQTT refresh.
  n=writes; mqtt=mqttRefreshes; before=disk;
  post({{"long_after","8"}}); request(reload,url,200);
  assert(disk==before && writes==n && mqttRefreshes==mqtt);
  for (String invalid : {"-1","256","3x","","1e2"}) {
    post({{"long_after",invalid}}); request(reload,url,400);
  }
  post({{"long_after","2"},{"long_after","3"}}); request(reload,url,400);
  post({{"input[]","lonly"}}); request(reload,url,400);
  post({{"input_off_st[]","0"}}); request(reload,url,400);
  post({{"input[]","lone"},{"input[]","ltwo"},{"input_off_st[]","0"}});
  request(reload,url,400);
  post({{"input[]","lone"},{"input[]","ltwo"},{"input[]","lthree"},{"input[]","lfour"},
        {"input_off_st[]","0"},{"input_off_st[]","0"},{"input_off_st[]","0"},{"input_off_st[]","0"}});
  request(reload,url,400);
  post({{"input[]",String("x\0y",3)},{"input_off_st[]","0"}});
  request(reload,url,400);
  post({});
  for (int i=0;i<256;i++) server.fields.push_back({"input[]","ltest"});
  request(reload,url,400);
  assert(disk==before && writes==n && mqttRefreshes==mqtt);

  // Atomic refusal: a failed write or rename must retain the previous RAM and files.
  post({{"long_after","4"},{"input[]","lrollback"},{"input_off_st[]","0"}});
  failOpen=true; request(reload,url,500); failOpen=false;
  full=true; request(reload,url,500); full=false;
  assert(disk==before && mqttRefreshes==mqtt);
  // Isolate rename failures to one valid primary in the RAM fixture.
  // Preservation of an existing recovery backup is verified separately below.
  disk.erase(path+".bak"); before=disk;
  failRename=renames+1; request(reload,url,500); failRename=0;
  assert(disk==before && mqttRefreshes==mqtt);
  failRename=renames+2; request(reload,url,500); failRename=0;
  assert(disk==before && mqttRefreshes==mqtt);
  get(); request(reload,url,200);
  assert(response["long_after"]==8 && response["input"][0]=="lclock.timestamp");

  // A legacy routing prefix must not be replaced by a new route from this form.
  post({{"addr_out","m/replacement"}});
  int status=call(reload,url);
  assert(status==200 || status==400);
  get(); request(reload,url,200);
  assert(response["addr_out"]=="m/legacy/state" && disk==before);

  // Maximum valid rows. Keep an empty off string as a valid value.
  post({{"input[]","lclock.timestamp"},{"input[]","m/input1"},{"input[]","lthird"},
        {"input_off_st[]","0"},{"input_off_st[]","OFF"},{"input_off_st[]",""}});
  request(reload,url,200);
  assert(response["input"].size()==3 && response["input_off_st"][2]=="");
  T three("test",0); get(); request(three,url,200);
  assert(response["input"][2]=="lthird");
  // Explicit clearing is different from omitted arrays.
  post({{"input[]",""},{"input_off_st[]",""}}); request(three,url,200);
  assert(response["input"].size()==0 && response["input_off_st"].size()==0);
  T empty("test",0); get(); request(empty,url,200);
  assert(response["input"].size()==0);
  clearEvents(); empty.dataIn("lclock.timestamp","1"); ticks(empty,30);
  assert(localEvents.empty() && published.empty());

  // Packed config through the real storage helper, not an invented codec.
  seedPage();
  DynamicJsonDocument packed(2048);
  assert(!deserializeJson(packed,legacy) && saveJsonFileAtomic(path,packed));
  assert(disk[path].find("[-70")!=String::npos);
  T packedReload("test",0); get(); request(packedReload,url,200);
  assert(response["addr_out"]=="m/legacy/state" && response["input"][0]=="lclock.timestamp");
  n=writes; before=disk; post({{"long_after","10"}}); request(packedReload,url,200);
  assert(writes==n && disk==before);

  // Recovery must preserve the surviving backup on a new successful change.
  const String backup=disk[path];
  disk[path]="!"; disk[path+".bak"]=backup;
  T recovered("test",0); get(); request(recovered,url,200);
  assert(response["input"].size()==2 && response["long_after"]==10);
  post({{"long_after","9"}}); request(recovered,url,200);
  assert(disk[path+".bak"]==backup);
  T recoveredReload("test",0); get(); request(recoveredReload,url,200);
  assert(response["long_after"]==9);

  for(String bad : {String("!"),String("[]"),config(longMode,0,10,5,5,1,4)}) {
    seedPage(); disk[path]=bad; disk[path+".bak"]="!";
    T invalid("test",0); before=disk; n=writes;
    get(); request(invalid,url,409);
    post({{"long_after","5"}}); request(invalid,url,409);
    clearEvents(); invalid.dataIn("lclock.timestamp","1"); ticks(invalid,30);
    assert(disk==before && writes==n && localEvents.empty() && published.empty());
  }
  // A missing field does not create an external route.
  seedPage(); disk[path]=R"JSON({"buttons":[]})JSON";
  T missing("test",0); get(); request(missing,url,200);
  assert(response["addr_out"]=="" && response["input"].size()==0);
  seedPage(); T defaults("test",0); get(); request(defaults,url,200);
  assert(response["addr_out"]=="" && response["input"].size()==0);
  seedPage(); disk[path]=R"JSON({"buttons":[],"addr_out":"m/button/st"})JSON";
  T factoryRoute("test",0); get(); request(factoryRoute,url,200);
  assert(response["addr_out"]=="");

  // Historical integer settings can be stored as JSON strings.
  seedPage(); disk[path]=R"JSON({"buttons":[],"long_after":"0","long_period":"5","method_send":"1"})JSON";
  T stringConfig("test",0); get(); request(stringConfig,url,200);
  assert(response["long_after"]==0 && response["long_period"]==5 && response["method_send"]==1);

  // A fully accepted sparse legacy file may contain a long route. A POST
  // must not succeed on disk/RAM and then report a truncated response or 500.
  int accepted=0;
  for(int length : {700,800,850,880,900}) {
    seedPage();
    String route="m/"+String(length,'x');
    disk[path]="{\"addr_out\":\""+route+"\",\"long_after\":10}";
    DynamicJsonDocument legacyDoc(1024);
    if (!loadJsonFile(path,legacyDoc)) continue;
    accepted++;
    T longRoute("test",0); get(); request(longRoute,url,200);
    assert(response["addr_out"]==route && response["long_after"]==10);
    before=disk;
    post({{"long_after","11"}}); int result=call(longRoute,url);
    assert(result==200 || result==500);
    if (result==500) {
      assert(disk==before); get(); request(longRoute,url,200);
      assert(response["addr_out"]==route && response["long_after"]==10);
    } else {
      assert(response["addr_out"]==route && response["long_after"]==11);
      T longReload("test",0); get(); request(longReload,url,200);
      assert(response["addr_out"]==route && response["long_after"]==11);
    }
  }
  assert(accepted>=2);
}

void shortTest() {
  const String path="/config/button0.json", url="/button0";
  for(int method : {0,1}) {
    seedPage(); disk[path]=config(false,method);
    BUTTON_Model d("test",0); assertCode(d,"button0");
    // A repeated ON/OFF is not a new press. A short click waits for max_pause.
    d.dataIn("lclock.timestamp","1"); d.dataIn("lclock.timestamp","1");
    d.dataIn("lclock.timestamp","0"); d.dataIn("lclock.timestamp","0");
    ticks(d,4); assert(localEvents.empty() && published.empty());
    ticks(d,1); assert(localEvents.size()==1 && published.size()==1);
    event("button0","0",method==0 ? "m/legacy/state0" : "m/legacy/state",method==0 ? "255" : "0");
    ticks(d,20); assert(localEvents.size()==1 && published.size()==1);
  }
  // BTN_MIN_INTERVAL=3: previous decrement-before-isDouble caused index 254.
  seedPage(); disk[path]=config(false);
  BUTTON_Model d("test",0);
  d.dataIn("lclock.timestamp","1"); d.dataIn("m/input1","ON");
  d.dataIn("lclock.timestamp","0"); ticks(d,5);
  for(int i=0;i<3;i++) d.dataIn("lclock.timestamp","1");
  // Run past the old long threshold. UBSan verifies the actual array access.
  ticks(d,20);
  for(const auto& e:localEvents) assert(e.addr=="button0" && !e.value.empty());
  d.dataIn("m/input1","OFF"); d.dataIn("lclock.timestamp","0");
  ticks(d,20);
  // Preserve the explicit zero values in the legacy file; no new timing rule.
  seedPage(); disk[path]=config(false,0,0,0,0);
  BUTTON_Model zeros("test",0); get(); request(zeros,url,200);
  assert(response["long_after"]==0 && response["long_period"]==0 && response["max_pause"]==0);
  unsigned n=writes; post({{"long_after","0"},{"long_period","0"},{"max_pause","0"}});
  request(zeros,url,200); assert(writes==n);
}

void longTest() {
  const String path="/config/btn-lg0.json", url="/btn-lg0";
  for(int method : {0,1}) {
    seedPage(); disk[path]=config(true,method,3,2);
    BUTTON_LONG_Model d("test",0); assertCode(d,"btn-lg0");
    d.dataIn("lclock.timestamp","0"); d.dataIn("lclock.timestamp","0");
    ticks(d,10); assert(localEvents.empty() && published.empty());
    d.dataIn("lclock.timestamp","1"); d.dataIn("lclock.timestamp","1");
    assert(localEvents.size()==1 && published.size()==1);
    event("btn-lg0","0",method==0 ? "m/legacy/state0" : "m/legacy/state",method==0 ? "255" : "0");
    // An unchanged save must not reset the active press or restart its timer.
    post({{"long_after","3"}}); request(d,url,200);
    ticks(d,2); assert(localEvents.size()==1 && published.size()==1);
    ticks(d,1); assert(localEvents.size()==2 && published.size()==2);
    d.dataIn("lclock.timestamp","1"); ticks(d,1); assert(published.size()==2);
    ticks(d,1); assert(published.size()==3);
    d.dataIn("lclock.timestamp","0"); d.dataIn("lclock.timestamp","0");
    ticks(d,15); assert(localEvents.size()==3 && published.size()==3);
    d.dataIn("lclock.timestamp","1"); assert(published.size()==4);
    d.dataIn("lclock.timestamp","0");
  }
  // Zero disables the respective countdown, not the configured immediate click.
  for(int start:{0,1}) {
    seedPage(); disk[path]=config(true,0,0,2,5,start);
    BUTTON_LONG_Model noDelay("test",0);
    noDelay.dataIn("lclock.timestamp","1"); ticks(noDelay,20);
    assert(published.size()==unsigned(start));
    noDelay.dataIn("lclock.timestamp","0"); ticks(noDelay,20);
    assert(published.size()==unsigned(start));
    seedPage(); disk[path]=config(true,0,2,0,5,start);
    BUTTON_LONG_Model noRepeat("test",0);
    noRepeat.dataIn("lclock.timestamp","1"); ticks(noRepeat,1);
    assert(published.size()==unsigned(start));
    ticks(noRepeat,1); assert(published.size()==unsigned(start+1));
    ticks(noRepeat,20); assert(published.size()==unsigned(start+1));
  }
}
int main() {
  settingsTest<BUTTON_Model>(false,"button0");
  settingsTest<BUTTON_LONG_Model>(true,"btn-lg0");
  shortTest(); longTest();
  std::cout << "PASS: BUTTONS/BUTTONS_LONG settings, legacy/packed, bounds, recovery, atomicity, edge/timer/route\n";
}
'''


def program():
    source = host.split('#include "storage_status.h"')[0].replace(
        'int(disk[path][pos++])', 'int((unsigned char)disk[path][pos++])').replace(
        'explicit File(String p)', 'explicit File(String p = "")')
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += part(base / 'define.h', '#ifndef loadStr', '#ifndef serverGetFloat')
    source += part(base / 'define.h', '#ifndef tryLoad', '#ifndef sensor_test')
    source += fixture
    for schema, symbol in [('buttons', 'shortSchema'), ('buttons_long', 'longSchema')]:
        source += f'const char* {symbol} = R"JSON({(pages / (schema + ".json")).read_text()})JSON";\n'
    for name, init in [('buttons', 'BUTTON_Model_init'), ('buttons_long','BUTTON_LONG_Model_init')]:
        text = (modules / (name + '.h')).read_text()
        source += text[:text.index('void ' + init + '()')] + '\n'
    # Arduino String(number) and operator+=(byte) append decimal text.
    # std::string is the RAM FS fixture type; adapt only these numeric operations.
    for old, new in [('String(i)', 'std::to_string(i)'),
                     ('out += min(key_map[0], key_map[1])', 'out += std::to_string(min(key_map[0],key_map[1]))'),
                     ('out += max(key_map[0], key_map[1])', 'out += std::to_string(max(key_map[0],key_map[1]))'),
                     ('out += key_map[i]', 'out += std::to_string(key_map[i])')]:
        source = source.replace(old, new)
    return source + common


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', action='store_true')
    parser.add_argument('--compile-only', action='store_true')
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                        '-I', base, '-iquote', modules, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary],
                       input=program() + (baseline if args.baseline else checks), text=True, check=True)
        if not args.compile_only:
            subprocess.run([binary], cwd=tmp, timeout=20, check=True)
