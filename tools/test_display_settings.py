"""Host checks of SCREEN, TM1637 and MCP4017 with actual settings and atomic storage."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part

modules = ROOT / 'src/module'
pages = ROOT / 'data/pages_base'
fixture = r'''
#include <climits>
using byte = uint8_t;
using boolean = bool;
#define MQTT_CLIENT
#define SCREEN_BTN 3
#define T_PERIOD 10
struct MqttTopicSet {
  std::vector<String> topics;
  void add(const SignalAddress& addr) { topics.push_back(addr.text()); }
};
struct BaseModule {
  String name, url;
  virtual void collectMqtt(MqttTopicSet&) {}
};
void to_debug(int, const char*) {}
void to_debug(int, const char*, const char*) {}
void to_debug(int, const char*, const String&) {}
int StringToInt(const String& value) { return atoi(value.c_str()); }
float StringToFloat(const String& value) { return atof(value.c_str()); }
bool operator==(const String& text, const SignalAddress& address) { return address.matches(text); }
bool operator!=(const String& text, const SignalAddress& address) { return !address.matches(text); }
unsigned starts, draws, localCalls, buttonCalls, screenCalls, wireCalls;
int brightness, digits, wiper;
String commandTarget;
struct ScreenDisplay {
  void clearBuffer() {}
  void sendBuffer() { screenCalls++; }
};
#define SCREEN_TYPE ScreenDisplay
#define SCREEN_DISPLAY ScreenDisplay()
float getAddrArhiveF(const SignalAddress&) { return 0; }
void pub_value_t(const SignalAddress& addr, String) { buttonCalls++; commandTarget = addr.text(); }
void mqttRequestTopics() { starts++; }
void ModelSetLocalStart(const String&, const String&) { localCalls++; }
struct TM1637Display {
  void begin(uint8_t, uint8_t) {}
  void setBrightness(byte value) { brightness = value; }
  void showNumberDec(int value, bool) { digits = value; draws++; }
};
struct {
  void beginTransmission(byte addr) { assert(addr == 47); }
  void write(byte value) { wiper = value; }
  void endTransmission() { wireCalls++; }
} Wire;
struct {
  void println(const char*) {}
} Serial;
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
  bool hasArg(String name) {
    for (auto& f : fields) if (f.first == name) return true;
    return false;
  }
  void send(int code, const char*, String data) { status = code; body = data; }
} server;
bool shortResponse = false, failResponseCapacity = false;
size_t responseCapacity(size_t capacity) { return failResponseCapacity ? 0 : capacity; }
// Fault injection only for module reply serialization, not the storage helper.
template<class... Args> size_t serializeDisplayJson(Args&&... args) {
  return serializeJson(std::forward<Args>(args)...);
}
size_t serializeDisplayJson(DynamicJsonDocument& doc, String& out) {
  size_t size = serializeJson(doc, out);
  if (shortResponse && size) { out.resize(out.size()-1); return size-1; }
  return size;
}
#define serializeJson serializeDisplayJson
'''
screen_stubs = r'''
SCREEN::SCREEN(String _name) {
  url = "screen"; name = _name;
  load();
  init();
}
void SCREEN::renderJson(JsonVariant&) {}
void SCREEN::drowMenu(JsonVariant&, bool) {}
'''

checks = r'''
DynamicJsonDocument response(2048);
template<class T> void request(T& device, String path, int code) {
  server.status = 0;
  assert(device.config_http(path) && server.status == code);
  assert(!deserializeJson(response, server.body));
}
void get() { server.verb = HTTP_GET; server.fields.clear(); }
void post(std::initializer_list<std::pair<String,String>> fields) {
  server.verb = HTTP_POST; server.fields = fields;
}

void tmTest() {
  const String path = "/config/tm1637-1.json", url = "/tm1637-1";
  const String legacy = R"JSON({"addr":"m/legacy/clock","br":"47"})JSON";
  disk.clear(); disk[path] = legacy;
  disk["/pages_base/tm1637.json"] = tmSchema;
  TM1637 d(1, 2);
  DynamicJsonDocument form(1280);
  assert(!deserializeJson(form,disk["/pages/tm1637-1.json"]) && form["ports"] == true &&
    form["url"] == url && form["data"][2]["type"] == "signal");
  unsigned count = writes, calls = starts;
  get(); server.fields = {{"addr","lwrong"},{"br","255"}};
  request(d, url, 200);
  assert(response["addr"] == "m/legacy/clock" && response["br"] == 47);
  assert(disk[path] == legacy && writes == count && starts == calls);
  post({{"addr","m/legacy/clock"},{"br","47"}});
  request(d, url, 200);
  assert(disk[path] == legacy && writes == count && starts == calls);
  d.dataIn("m/legacy/clock","15");
  assert(digits == 15);
  post({{"br","0"}});
  request(d, url, 200);
  assert(response["addr"] == "m/legacy/clock" && response["br"] == 0 && response["val"] == 15);
  assert(brightness == 0 && digits == 15 && starts == calls + 1);
  post({{"addr","lclock.timestamp"}});
  request(d, url, 200);
  assert(response["br"] == 0 && response["addr"] == "lclock.timestamp");
  const auto saved = disk;
  count = writes; calls = starts;
  for (String bad : {"256","-1","0x10","abc",""}) {
    post({{"br",bad}}); request(d, url, 400);
  }
  post({{"addr","x"},{"addr","y"}}); request(d,url,400);
  post({{"addr",String("x\0y",3)}}); request(d,url,400);
  post({{"addr",String(2000,'x')}}); request(d,url,500);
  assert(disk == saved && writes == count && starts == calls);
  post({{"addr","m/rollback"},{"br","255"}});
  failOpen = true; request(d,url,500); failOpen = false;
  full = true; request(d,url,500); full = false;
  assert(disk == saved && starts == calls);
  get(); request(d,url,200);
  assert(response["addr"] == "lclock.timestamp" && response["br"] == 0);
  TM1637 reload(1,2); request(reload,url,200);
  assert(response["addr"] == "lclock.timestamp" && response["br"] == 0);
  post({{"addr",""}}); request(reload,url,200);
  assert(response["addr"] == "" && response["br"] == 0);
  unsigned n = localCalls;
  reload.dataIn("","20"); assert(localCalls == n);
  reload.dataIn("ltm1637-1","21"); assert(digits == 21 && localCalls == n+1);
  reload.dataIn("ltm1637-1","nan"); assert(digits == 21 && localCalls == n+1);
  disk[path] = "!"; disk[path+".bak"] = legacy;
  TM1637 recovered(1,2); get(); request(recovered,url,200);
  assert(response["br"] == 47);
  post({{"br","255"}}); request(recovered,url,200);
  assert(disk[path+".bak"] == legacy);
  disk.clear(); disk[path] = R"JSON({"br":0})JSON";
  TM1637 partial(1,2); get(); request(partial,url,200);
  assert(response["addr"] == "" && response["br"] == 0);
  disk.clear(); TM1637 defaults(1,2); get(); request(defaults,url,200);
  assert(response["addr"] == "ltest" && response["br"] == 47);
  for (String bad : {"!","[]",R"JSON({"addr":null})JSON",R"JSON({"br":256})JSON",R"JSON({"br":"1\u0000a"})JSON"}) {
    disk[path]=bad; disk[path+".bak"]="!";
    auto before=disk; TM1637 invalid(1,2);
    get(); request(invalid,url,409);
    post({{"addr","lrestore"}}); request(invalid,url,409);
    MqttTopicSet topics; invalid.collectMqtt(topics);
    assert(topics.topics.empty() && disk == before);
    n=localCalls; invalid.dataIn("ltest","27"); assert(localCalls == n);
    invalid.dataIn("ltm1637-1","27"); assert(localCalls == n+1 && digits == 27);
  }
}

void mcpTest() {
  const String path="/config/mcp4017.json", url="/mcp4017";
  const String legacy=R"JSON({"addr_in":"m/old","min":"0","max":100})JSON";
  disk.clear(); disk[path]=legacy;
  disk["/pages_base/mcp4017.json"] = mcpSchema;
  MCP4017 d;
  DynamicJsonDocument form(1280);
  assert(!deserializeJson(form,disk["/pages/mcp4017.json"]) && form["ports"] == true &&
    form["url"] == url && form["data"][1]["type"] == "signal");
  unsigned count=writes, calls=wireCalls;
  get(); server.fields={{"addr","lwrong"},{"max","20"}}; request(d,url,200);
  assert(response["addr"] == "m/old" && response["max"] == 100);
  post({{"addr","m/old"},{"min","0"},{"max","100"}}); request(d,url,200);
  assert(disk[path] == legacy && writes == count && wireCalls == calls);
  post({{"max","200"}}); request(d,url,200);
  assert(response["addr"] == "m/old" && response["max"] == 200 && wireCalls == calls);
  post({{"addr","lclock.timestamp"}}); request(d,url,200);
  assert(response["min"] == 0 && response["max"] == 200);
  auto saved=disk; count=writes;
  post({{"min","200"}}); request(d,url,400);
  post({{"min","201"}}); request(d,url,400);
  post({{"min","1.00000000001"},{"max","1.00000000002"}}); request(d,url,400);
  for (String bad : {"nan","inf","3x","","-1e999"}) {
    post({{"min",bad}}); request(d,url,400);
  }
  post({{"max","100"},{"max","200"}}); request(d,url,400);
  post({{"addr",String(2000,'x')}}); request(d,url,500);
  post({{"min","-10"},{"max","10"},{"addr","lrollback"}});
  failOpen=true; request(d,url,500); failOpen=false;
  full=true; request(d,url,500); full=false;
  assert(disk == saved && wireCalls == calls);
  get(); request(d,url,200);
  assert(response["addr"] == "lclock.timestamp" && response["min"] == 0 && response["max"] == 200);
  d.dataIn("m/old","100"); assert(wireCalls == calls);
  d.dataIn("lclock.timestamp","0"); assert(wiper==0 && wireCalls==++calls);
  d.dataIn("lclock.timestamp","100"); assert(wiper==63 && wireCalls==++calls);
  d.dataIn("lclock.timestamp","200"); assert(wiper==127 && wireCalls==++calls);
  d.dataIn("lmcp4017","201"); assert(wiper==127 && wireCalls==++calls);
  d.dataIn("lmcp4017","-1"); assert(wiper==0 && wireCalls==++calls);
  d.dataIn("lmcp4017","nan"); d.dataIn("lmcp4017","invalid"); assert(wireCalls==calls);
  MCP4017 reload; request(reload,url,200);
  assert(response["addr"]=="lclock.timestamp" && response["max"]==200);
  post({{"addr",""}}); request(reload,url,200); assert(response["addr"]=="");
  calls=wireCalls; reload.dataIn("","20"); assert(wireCalls==calls);
  disk[path]="!"; disk[path+".bak"]=legacy;
  MCP4017 rec; get(); request(rec,url,200); assert(response["addr"]=="m/old");
  post({{"max","150"}}); request(rec,url,200); assert(disk[path+".bak"]==legacy);
  disk.clear(); disk[path]=R"JSON({"max":50})JSON";
  MCP4017 partial; get(); request(partial,url,200);
  assert(response["addr"]=="" && response["min"]==0 && response["max"]==50);
  disk.clear(); MCP4017 defaults; get(); request(defaults,url,200);
  assert(response["addr"]=="m/mcp4017/val" && response["max"]==100);
  post({{"min","-100"},{"max","0"}}); request(defaults,url,200);
  assert(response["min"]==-100 && response["max"]==0);
  defaults.dataIn("lmcp4017","0"); assert(wiper==127);
  calls=writes; saved=disk;
  post({{"min","-100.00000000001"}}); request(defaults,url,200);
  assert(response["min"]==-100 && disk==saved && writes==calls);
  for (String bad : {"!","[]",R"JSON({"addr_in":null})JSON",R"JSON({"min":10,"max":10})JSON",R"JSON({"min":20,"max":10})JSON",R"JSON({"max":"10\u0000x"})JSON"}) {
    disk[path]=bad; disk[path+".bak"]="!";
    auto before=disk; calls=wireCalls; MCP4017 invalid;
    get(); request(invalid,url,409);
    post({{"max","100"}}); request(invalid,url,409);
    invalid.dataIn("lmcp4017","10"); invalid.dataIn("m/mcp4017/val","10");
    assert(wireCalls==calls && disk==before);
  }
}

void screenTest() {
  const String path="/config/screen.json", url="/screen";
  const String legacy=R"JSON({"btn_0":"lzero","btn_1":"m/one","btn_2":"ltwo","standby_screen":"old","standby_time":5})JSON";
  disk.clear(); disk[path]=legacy;
  disk["/screen/old.json"]=R"JSON({"fullscreen":true,"type":"custom","btn0":{"cmd":"enter","type":2,"command_addr":"lold.target"},"btn2":{"cmd":"enter","type":2,"command_addr":"lold.end"}})JSON";
  disk["/screen/current.json"]=R"JSON({"fullscreen":true,"type":"custom","btn0":{"cmd":"enter","type":2,"command_addr":"lnew.target"},"btn2":{"cmd":"enter","type":2,"command_addr":"lnew.end"}})JSON";
  disk["/screen/bad.json"]="!";
  disk["/screen/bad-global.json"]=R"JSON({"type":"custom","btn0":{"cmd":"enter","type":2,"command_addr":"lbad.target"}})JSON";
  disk["/screen/global.json"]="!";
  SCREEN d;
  for (int i=0; i<5; ++i) d.loop();
  unsigned count=writes;
  unsigned calls=buttonCalls;
  d.dataIn("lzero","1"); assert(buttonCalls==++calls && commandTarget=="lold.target");
  get(); server.fields={{"standby_time","9"},{"btn[]","lwrong"}};
  request(d,url,200);
  assert(response["btn"][0]=="lzero" && response["btn"][1]=="m/one" && response["btn"][2]=="ltwo");
  assert(response["standby_time"]==5 && disk[path]==legacy && writes==count);
  post({{"standby_screen","old"},{"standby_time","5"},{"btn[]","lzero"},{"btn[]","m/one"},{"btn[]","ltwo"}});
  request(d,url,200); assert(disk[path]==legacy && writes==count);
  unsigned drawn=screenCalls;
  post({{"lastScreen","current"}}); request(d,url,200);
  assert(response["lastScreen"]=="current" && writes==count && screenCalls==drawn);
  d.dataIn("lzero","1"); assert(buttonCalls==calls);
  d.loop(); assert(screenCalls==++drawn);
  d.dataIn("lzero","1"); assert(buttonCalls==++calls && commandTarget=="lnew.target");
  for (String invalid : {"missing","bad","bad-global"}) {
    post({{"lastScreen",invalid}}); request(d,url,200);
    d.dataIn("lzero","1"); assert(buttonCalls==calls);
    d.loop(); assert(screenCalls==drawn);
    d.dataIn("lzero","1"); assert(buttonCalls==calls);
    post({{"lastScreen","current"}}); request(d,url,200);
    d.loop(); assert(screenCalls==++drawn);
    d.dataIn("lzero","1"); assert(buttonCalls==++calls && commandTarget=="lnew.target");
  }
  post({{"standby_time","20"}}); request(d,url,200);
  assert(response["btn"][1]=="m/one" && response["standby_screen"]=="old" && response["standby_time"]==20);
  auto saved=disk; count=writes;
  post({{"btn[]","a"},{"btn[]","b"},{"btn[]","c"},{"btn[]","d"}}); request(d,url,400);
  post({{"standby_time","1"},{"standby_time","2"}}); request(d,url,400);
  post({{"lastScreen","x"},{"lastScreen","y"}}); request(d,url,400);
  for (String bad : {"-1","2147483647","3x",""}) {
    post({{"standby_time",bad}}); request(d,url,400);
  }
  post({{"btn[]",String("x\0y",3)}}); request(d,url,400);
  post({{"btn[]",String(2000,'x')}}); request(d,url,500);
  assert(disk==saved && writes==count);
  post({{"btn[]","lrollback"},{"lastScreen","changed"},{"standby_screen","new"}});
  failOpen=true; request(d,url,500); failOpen=false;
  full=true; request(d,url,500); full=false;
  assert(disk==saved);
  get(); request(d,url,200);
  assert(response["btn"][0]=="lzero" && response["lastScreen"]=="current" && response["standby_screen"]=="old");
  post({{"btn[]","lclock.timestamp"},{"btn[]",""},{"btn[]","m/end"}});
  request(d,url,200);
  assert(response["btn"][0]=="lclock.timestamp" && response["btn"][1]=="" && response["btn"][2]=="m/end");
  calls=buttonCalls;
  d.dataIn("lzero","1"); d.dataIn("","1"); assert(buttonCalls==calls);
  d.dataIn("m/end","1"); assert(buttonCalls==calls+1 && commandTarget=="lnew.end");
  SCREEN reload; get(); request(reload,url,200);
  assert(response["btn"][0]=="lclock.timestamp" && response["btn"][2]=="m/end" && response["lastScreen"]=="");
  post({{"btn[]",""}}); request(reload,url,200);
  for (JsonVariant item : response["btn"].as<JsonArray>()) assert(item=="");
  disk[path]="!"; disk[path+".bak"]=legacy;
  SCREEN rec; get(); request(rec,url,200); assert(response["btn"][0]=="lzero");
  count=writes; post({{"lastScreen","runtime"}}); request(rec,url,200); assert(writes==count);
  post({{"standby_time","6"}}); request(rec,url,200); assert(disk[path+".bak"]==legacy);
  disk.clear(); disk[path]=R"JSON({"btn_1":"m/partial"})JSON";
  SCREEN partial; get(); request(partial,url,200);
  assert(response["btn"][0]=="" && response["btn"][1]=="m/partial" &&
    response["btn"][2]=="" && response["standby_time"]==0 && response["standby_screen"]=="index");
  disk.clear(); SCREEN defaults; get(); request(defaults,url,200);
  assert(response["btn"][0]=="lbtn.0" && response["btn"][1]=="lbtn.1");
  for (String bad : {"!","[]",R"JSON({"btn_1":null})JSON",R"JSON({"standby_time":-1})JSON",R"JSON({"standby_screen":"x\u0000y"})JSON"}) {
    disk[path]=bad; disk[path+".bak"]="!";
    auto before=disk; SCREEN invalid; calls=buttonCalls;
    get(); request(invalid,url,409);
    post({{"btn[]","lrestore"}}); request(invalid,url,409);
    invalid.dataIn("lbtn.0","1"); assert(buttonCalls==calls && disk==before);
  }
}

void largeResponseTest() {
  for (size_t length : {700,800,850,880,900}) {
    String address = "m/" + String(length-2,'x');
    // Determine acceptance with the unchanged 1024-byte persisted document budget.
    DynamicJsonDocument budget(1024);
    const String tmPath="/config/tm1637-1.json", mcpPath="/config/mcp4017.json", screenPath="/config/screen.json";
    const String tmUrl="/tm1637-1", mcpUrl="/mcp4017", screenUrl="/screen";
    const String tmLegacy=R"JSON({"addr":")JSON"+address+R"JSON(","br":47})JSON";
    disk.clear(); disk[tmPath]=tmLegacy;
    bool fits = !deserializeJson(budget,tmLegacy);
    TM1637 tm(1,2);
    get(); request(tm,tmUrl,fits?200:409);
    if (fits) {
      assert(response["addr"]==address && response["br"]==47);
      unsigned count=writes, calls=starts, drawCount=draws;
      auto before=disk;
      post({{"addr",address},{"br","47"}}); request(tm,tmUrl,200);
      assert(disk==before && writes==count && starts==calls);
      post({{"br","48"}});
      shortResponse=true; request(tm,tmUrl,500); shortResponse=false;
      failResponseCapacity=true; request(tm,tmUrl,500); failResponseCapacity=false;
      assert(disk==before && writes==count && starts==calls && draws==drawCount);
      get(); request(tm,tmUrl,200); assert(response["br"]==47);
      post({{"br","48"}}); request(tm,tmUrl,200);
      assert(response["addr"]==address && response["br"]==48);
      TM1637 loaded(1,2); get(); request(loaded,tmUrl,200);
      assert(response["br"]==48 && response["addr"]==address);
    }

    const String mcpLegacy=R"JSON({"addr_in":")JSON"+address+R"JSON(","min":0,"max":100})JSON";
    disk.clear(); disk[mcpPath]=mcpLegacy;
    fits = !deserializeJson(budget,mcpLegacy);
    MCP4017 mcp;
    get(); request(mcp,mcpUrl,fits?200:409);
    if (fits) {
      assert(response["addr"]==address && response["max"]==100);
      unsigned count=writes, calls=wireCalls;
      auto before=disk;
      post({{"addr",address},{"max","100"}}); request(mcp,mcpUrl,200);
      assert(disk==before && writes==count);
      post({{"max","150"}});
      shortResponse=true; request(mcp,mcpUrl,500); shortResponse=false;
      failResponseCapacity=true; request(mcp,mcpUrl,500); failResponseCapacity=false;
      assert(disk==before && writes==count && wireCalls==calls);
      get(); request(mcp,mcpUrl,200); assert(response["max"]==100);
      post({{"max","150"}}); request(mcp,mcpUrl,200);
      assert(response["addr"]==address && response["max"]==150 && wireCalls==calls);
      MCP4017 loaded; get(); request(loaded,mcpUrl,200);
      assert(response["max"]==150 && response["addr"]==address);
    }

    const String screenLegacy=R"JSON({"btn_0":")JSON"+address+R"JSON(","btn_1":"","btn_2":"","standby_screen":"index","standby_time":5})JSON";
    disk.clear(); disk[screenPath]=screenLegacy;
    fits = !deserializeJson(budget,screenLegacy);
    SCREEN screen;
    get(); request(screen,screenUrl,fits?200:409);
    if (fits) {
      assert(response["btn"][0]==address && response["standby_time"]==5);
      unsigned count=writes, calls=screenCalls;
      auto before=disk;
      post({{"standby_time","5"}}); request(screen,screenUrl,200);
      assert(disk==before && writes==count);
      post({{"standby_time","6"},{"lastScreen","changed"}});
      shortResponse=true; request(screen,screenUrl,500); shortResponse=false;
      failResponseCapacity=true; request(screen,screenUrl,500); failResponseCapacity=false;
      assert(disk==before && writes==count && screenCalls==calls);
      get(); request(screen,screenUrl,200);
      assert(response["lastScreen"]=="" && response["standby_time"]==5);
      post({{"standby_time","6"},{"lastScreen",String(2000,'x')}});
      request(screen,screenUrl,500);
      assert(disk==before && writes==count);
      get(); request(screen,screenUrl,200);
      assert(response["lastScreen"]=="" && response["standby_time"]==5);
      post({{"standby_time","6"}}); request(screen,screenUrl,200);
      assert(response["btn"][0]==address && response["standby_time"]==6);
      SCREEN loaded; get(); request(loaded,screenUrl,200);
      assert(response["btn"][0]==address && response["standby_time"]==6);
    }
  }
  // A partial legacy file can fit while adding all persisted keys cannot.
  const String path="/config/screen.json", url="/screen", address="m/"+String(898,'x');
  const String legacy=R"JSON({"btn_0":")JSON"+address+R"JSON("})JSON";
  disk.clear(); disk[path]=legacy;
  SCREEN partial;
  get(); request(partial,url,200);
  assert(response["btn"][0]==address);
  auto before=disk; unsigned count=writes;
  post({{"standby_time","9"},{"lastScreen","changed"}}); request(partial,url,500);
  assert(disk==before && writes==count);
  get(); request(partial,url,200);
  assert(response["btn"][0]==address && response["standby_time"]==0 && response["lastScreen"]=="");
}
int main() {
  tmTest(); mcpTest(); screenTest(); largeResponseTest();
  std::cout << "PASS: SCREEN/TM1637/MCP4017 legacy, partial, no-op, GET, atomic rollback, 409, routes, bounds\n";
}
'''

if __name__ == '__main__':
    for name in ('screen', 'tm1637', 'mcp4017'):
        schema = json.loads((pages / (name + '.json')).read_text())
        assert schema['ports']
        fields = schema['types']['addr_list'] if name == 'screen' else schema['data']
        signal, = [f for f in fields if f['type'] == 'signal']
        assert signal['direction'] == 'in' and signal['preserve'] and signal['empty']
        assert signal['name'] == ('@parent' if name == 'screen' else 'addr')
    source = host.split('#include "storage_status.h"')[0].replace(
        'int(disk[path][pos++])', 'int((unsigned char)disk[path][pos++])')
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += fixture
    for name, symbol in [('tm1637','tmSchema'), ('mcp4017','mcpSchema')]:
        source += f'const char* {symbol} = R"JSON({(pages / (name+".json")).read_text()})JSON";\n'
    for name, cls, stop in [('tm1637','TM1637','void TM1637_Model_init()'),
                            ('MCP4017','MCP4017','void MCP4017_init()')]:
        source += part(modules / (name+'.h'), 'class '+cls, stop)
    screen = modules / 'screen.h'
    source += part(screen,'class SCREEN','SCREEN::SCREEN(') + screen_stubs
    source += part(screen,'void SCREEN::load()','void SCREEN::switch_(')
    source += part(screen,'void SCREEN::setParamBtn(','static void registerScreenAddresses(')
    source += part(screen,'void SCREEN::init()','void SCREEN_Model_init()')
    source = source.replace('DynamicJsonDocument response(1280);', 'DynamicJsonDocument response(responseCapacity(1280));').replace(
        'DynamicJsonDocument response(1536);', 'DynamicJsonDocument response(responseCapacity(1536));')
    source = source.replace('String(i)', 'std::to_string(i)').replace(
        'String(btn_cnt++)', 'std::to_string(btn_cnt++)').replace(
        'String(pinClk)', 'std::to_string(pinClk)').replace('String(val)', 'std::to_string(val)')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-I', base, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=source+checks, text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
