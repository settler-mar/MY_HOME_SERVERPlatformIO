"""Проверка обработчика WS_DIDGI и записи JSON на диске в памяти."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_resender_dispatch import ROOT, part
from test_storage import host

base = ROOT / 'src/base'
display = ROOT / 'src/module/ws_didgi.h'
fixture = f'#include "{base}/signal_address.h"\n' + r'''
using boolean = bool;
using byte = uint8_t;
#define max_color_count 7
void to_debug(int, const char*) {}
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
  String arg(String name) {
    for (auto& f : fields) if (f.first == name) return f.second;
    return "";
  }
  bool hasArg(String name) {
    for (auto& f : fields) if (f.first == name) return true;
    return false;
  }
  void send(int code, const char*, String data) { status = code; body = data; }
} server;
struct MqttTopicSet;
struct WS_DIDGI {
  String url = "ws-didgi", value = "----";
  SignalAddress addr_color = "A", addr_color_mode = "B";
  SignalAddress addr_val = "lclock", addr_dot, addr_br, msg_addr;
  int color[max_color_count] = {};
  byte pos = 0, dot = 11, br = 200, msg_time = 10, color_mode = 0;
  bool recovered = false;
  bool migrationPending = false;
  unsigned starts = 0;
  void init() { starts++; }
  void redraw() {}
  void setColor(int i, int v) { color[i] = v; }
  void collectMqtt(MqttTopicSet &);
  void dataIn(const String &, const String &, const String &, byte);
  void load();
  static bool migrateSettings(JsonDocument&);
  void applySettings(JsonDocument&);
  void settings(JsonDocument&);
  bool save(JsonDocument&);
  bool save();
  bool config_http(String);
};
struct MqttTopicSet {
  std::vector<String> topics;
  void add(const String &s) { if (!s.empty() && s[0] == 'm') topics.push_back(s); }
  void add(const SignalAddress &s) { add(s.text()); }
};
byte splitChannel(const String &s, char delimiter, String &base) {
  size_t i=s.rfind(delimiter);
  if(i==String::npos || i+1==s.size() || s.find_first_not_of("0123456789",i+1)!=String::npos) return 255;
  int j=atoi(s.c_str()+i+1);
  if(j>254) return 255;
  base=s.substr(0,i);
  return j;
}
int StringToInt(const String &s) { return atoi(s.c_str()); }
'''
checks = r'''
int main() {
  disk.clear();
  WiFiPhyMode_t phy = WIFI_PHY_MODE_11G;
  assert(!loadWifiPhyPreference(phy) && phy == WIFI_PHY_MODE_11G);
  saveWifiPhyPreference("secondary", WIFI_PHY_MODE_11N);
  assert(loadWifiPhyPreference(phy) && phy == WIFI_PHY_MODE_11N);
  const auto wifiWrites = writes;
  saveWifiPhyPreference("secondary", WIFI_PHY_MODE_11N);
  assert(writes == wifiWrites);
  wifi_cnt = 1;
  phy = WIFI_PHY_MODE_11G;
  assert(!loadWifiPhyPreference(phy) && phy == WIFI_PHY_MODE_11G);
  disk["/config/wifi-phy.json"] = "{\"ssid\":\"primary\",\"phy\":\"invalid\"}";
  assert(!loadWifiPhyPreference(phy) && phy == WIFI_PHY_MODE_11G);
  disk.clear();
  for (auto group : {StorageCounter, StorageHeating, StorageRules, StoragePages, StorageOther}) {
    DynamicJsonDocument doc(256);
    doc["key"] = "before";
    disk.clear();
    assert(saveJsonFileAtomic("/state", doc, group));
    unsigned count = writes;
    assert(saveJsonFileAtomic("/state", doc, group) && count == writes);
    auto before = disk;
    doc["key"] = "after";
    corrupt = true;
    assert(!saveJsonFileAtomic("/state", doc, group) && disk == before);
    corrupt = false;
    full = true;
    assert(!saveJsonFileAtomic("/state", doc, group) && disk == before);
    full = false;
    for (int failure : {1,2}) {
      failRename = renames + failure;
      assert(!saveJsonFileAtomic("/state", doc, group) && disk == before);
    }
  }
  const String path = "/config/ws-didgi.json";
  WS_DIDGI d;
  DynamicJsonDocument response(2048);
  auto run = [&](int status) {
    server.status = 0;
    assert(d.config_http("/ws-didgi") && server.status == status);
    assert(!deserializeJson(response, server.body));
  };
  server.verb = HTTP_POST;
  server.fields = {{"val_addr","lclock"},{"color_addr","m/color"},{"addr_color_mode","m/mode"},
                   {"color6","256"},{"color_mode","4"},{"br","0"}};
  run(200);
  unsigned count = writes;
  run(200);
  assert(writes == count);
  d = WS_DIDGI();
  d.load();
  server.verb = HTTP_GET;
  server.fields.clear();
  run(200);
  assert(response["color_addr"] == "m/color" && !response.containsKey("addr_color_mode"));
  assert(d.addr_color_mode=="m/mode");
  assert(d.color[6] == 256 && d.color_mode == 4 && d.br == 0);
  server.verb = HTTP_POST;
  for (String name : {"color_addr","addr_color_mode","val_addr","dot_addr","addr_br","msg_addr"}) {
    server.fields = {{"color_addr","X"},{name,"Y"}};
    if (name != "color_addr") server.fields.push_back({name,"Z"});
    run(400);
  }
  for (String invalid : {"-1","5","3x",""}) {
    server.fields = {{"color_addr","X"},{"color_mode",invalid}};
    run(400);
  }
  assert(count == writes && d.starts == 0);
  server.fields = {{"color_addr",""}};
  failOpen = true;
  run(500);
  failOpen = false;
  assert(d.addr_color == "m/color" && d.starts == 0);
  run(200);
  assert(d.addr_color.empty() && d.addr_color_mode == "m/mode" && d.br == 0);
  disk[path] = "!";
  d.load();
  assert(d.recovered && d.addr_color == "m/color");
  auto backup = disk[path + ".bak"];
  assert(d.save() && disk[path + ".bak"] == backup && !d.recovered);
  disk.clear();
  disk[path] = R"({"val_addr":"lclock.time_sh","msg_addr":"m/ws_didgi/msg_in","dot_addr":"m/ws_didgi/dot","color_addr":"m/ws_didgi/color","addr_color_mode":"m/ws_didgi/color","addr_br":"m/ws_didgi/br","br":42,"color_mode":4,"color6":256})";
  d.load();
  server.verb = HTTP_GET;
  server.fields.clear();
  run(200);
  assert(response["msg_addr"] == "" && response["dot_addr"] == "");
  assert(response["color_addr"] == "" && !response.containsKey("addr_color_mode") && d.addr_color_mode.empty());
  assert(response["addr_br"] == "" && response["val_addr"] == "lclock.time_sh");
  assert(!response.containsKey("legacy_mqtt_mask"));
  MqttTopicSet aliases; d.collectMqtt(aliases);
  assert(aliases.topics.empty());
  DataSet(&d,"m/ws_didgi/color.6","99","m",255,0); assert(d.color[6]==256);
  DataSet(&d,"lws-didgi.color.4","55","lws-didgi.color",4,0); assert(d.color[4]==55);
  DynamicJsonDocument catalog(4096);
  d.val(catalog);
  auto fields=catalog[0]["data"].as<JsonArray>();
  assert(fields.size()==13);
  std::vector<String> codes;
  for(JsonObject item:fields) {
    String code=item["code"].as<String>();
    assert(std::find(codes.begin(),codes.end(),code)==codes.end());
    codes.push_back(code);
    assert(item["mqtt"].as<String>().find("m/ws_didgi/") == String::npos);
    if(code=="ws-didgi.color") assert(item["type"]=="out.text" && !item.containsKey("mqtt"));
  }
  DataSet(&d,"lws-didgi.color","1|2|3|4|5|6|7","",255,0);
  for(int i=0;i<7;i++) assert(d.color[i]==i+1);
  d.color_mode=0; catalog.clear(); d.val(catalog);
  auto single=catalog[0]["data"].as<JsonArray>();
  assert(single.size()==6 && single[0]["code"]=="ws-didgi.color" && single[0]["type"]=="out.color");
  d.color_mode=4;
  d.addr_color.clear(); catalog.clear(); d.val(catalog);
  fields=catalog[0]["data"].as<JsonArray>();
  for(JsonObject item:fields) if(item["code"].as<String>().find("ws-didgi.color")==0) assert(!item.containsKey("mqtt"));
  assert(response["br"] == 42 && disk[path].find("[-70") != String::npos);
  count = writes;
  d.load(); run(200); assert(writes == count);
  server.verb=HTTP_POST;
  server.fields={{"color_addr","ltest.color"},{"legacy_mqtt_mask","0"}};
  run(400); assert(writes == count);
  server.fields={{"color_addr","ltest.color"}};
  run(200);
  assert(response["color_addr"]=="ltest.color");
  aliases.topics.clear(); d.collectMqtt(aliases); assert(aliases.topics.empty());
  disk[path] = R"({"legacy_mqtt_mask":15,"br":42})";
  d.load(); assert(d.br==42 && disk[path].find("legacy_mqtt_mask")==String::npos);
  count=writes; d.load(); assert(writes==count);
  disk.clear(); disk[path]=R"({"msg_addr":"m/ws_didgi/msg_in"})";
  failOpen=true;
  WS_DIDGI fail; fail.load(); assert(fail.migrationPending);
  server.verb=HTTP_GET; server.fields.clear();
  assert(fail.config_http("/ws-didgi") && !deserializeJson(response,server.body));
  assert(response["msg_addr"]=="" && response["err"]=="WS-DIDGI migration not saved.");
  failOpen=false; count=writes; assert(!fail.save() && count==writes);
  WS_DIDGI reload; reload.load(); assert(!reload.migrationPending);
  count=writes; reload.load(); assert(writes==count);
  disk[path] = R"({"legacy_mqtt_mask":0,"val_addr":"m/ws_didgi/br","color_addr":"/ws_didgi/color.2","addr_br":"m/ws_didgi/dot","dot_addr":"m/ws_didgi/color/3","msg_addr":"m/clock_message"})";
  reload.load();
  assert(reload.addr_val=="lclock.time_sh" && reload.addr_color.empty());
  assert(reload.addr_br.empty() && reload.addr_dot.empty() && reload.msg_addr=="m/clock_message");
  catalog.clear(); reload.val(catalog);
  for (JsonObject item:catalog[0]["data"].as<JsonArray>())
    assert(item["mqtt"].as<String>().find("/ws_didgi/") == String::npos);
  std::cout << "WS_DIDGI and atomic JSON storage passed\n";
}
'''

if __name__ == '__main__':
    source = host.split('#include "storage_status.h"')[0]
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += r'''
using byte = uint8_t;
enum WiFiPhyMode_t { WIFI_PHY_MODE_11G, WIFI_PHY_MODE_11N };
struct SavedWifi { String ssid; };
SavedWifi wifi_cfg[] = {{"primary"}, {"secondary"}};
unsigned char wifi_cnt = 2;
'''
    source += part(base / 'config_f.h', 'bool loadWifiPhyPreference', '\n#endif')
    source += part(base / 'define.h', '#ifndef loadStr', '#ifndef loadIntMin')
    source += part(base / 'define.h', '#ifndef varToDict', '#ifndef varToDictArr')
    dispatcher = r'''
struct BaseModule {
  virtual void dataIn(const String&, const String&) {}
  virtual void dataIn(const String&, const String&, const String&, byte) {}
  virtual void dataInSignal(const String &a, const String &v, uint32_t) { dataIn(a,v); }
  BaseModule *next() { return nullptr; }
};
void wdtFeed() {}
bool operator==(const String &s,const SignalAddress &a) { return a.matches(s); }
#define T_PERIOD 10
void eraseChar(String &s,char ch) { s.erase(std::remove(s.begin(),s.end(),ch),s.end()); }
'''
    source += '#include <algorithm>\n' + fixture.replace('struct WS_DIDGI {',
        dispatcher + 'struct WS_DIDGI : BaseModule {').replace(
        'void setColor(int i, int v) { color[i] = v; }',
        'int save_timer=0; unsigned long msg_timer=0; String msg; '
        'void dotUpdate() {} void setColorPixel(int,int) {} '
        'void setColor(int i,int v=-1) { if(v<0)return; if(i<0)for(auto &c:color)c=v;else color[i]=v; }'
        ).replace('  void dataIn(const String &, const String &, const String &, byte);',
                  '  void dataIn(const String &, const String &, const String &, byte);\n'
                  '  void dataIn(const String &, const String &);\n'
                  '  String name="Clock"; bool dot_stat=false; void val(JsonDocument &);')
    source += part(base / 'base_module.h', 'void DataSet(BaseModule *model, const String &addr, const String &val_s, const String &addr08, byte j, uint32_t key)', 'void DataSet(BaseModule *model, const String &addr, const String &val_s, const String &addr08, byte j)')
    method = part(display, '  void collectMqtt(MqttTopicSet &out)', '\n#endif')
    source += method.replace('  void collectMqtt', 'void WS_DIDGI::collectMqtt', 1).replace(' override', '')
    source += part(display, 'void WS_DIDGI::load()', 'void WS_DIDGI::displaySegments')
    source += part(display, 'bool WS_DIDGI::config_http', 'void WS_DIDGI::val(')
    source += part(display, 'void WS_DIDGI::val(', 'void WS_DIDGI::dataIn(').replace('String(color[i])', 'std::to_string(color[i])')
    source += part(display, 'void WS_DIDGI::dataIn(const String &addr, const String &val, const String &addr08, byte j)', 'void WS_DIDGI::dataIn(const String &addr, const String &val)')
    dataIn = part(display, 'void WS_DIDGI::dataIn(const String &addr, const String &val)', 'void WS_DIDGI_Model_init()')
    dataIn = dataIn.replace('.indexOf("|")', '.find("|")').replace('.substring(0, i)', '.substr(0, i)').replace('.substring(i + 1)', '.substr(i + 1)').replace('.substring(0, 4)', '.substr(0, 4)')
    for c in (':', '.', ','):
        dataIn = dataIn.replace('text.replace("' + c + '", "");', "eraseChar(text,'" + c + "');")
    source += dataIn
    source = source.replace('String(i)', 'std::to_string(i)').replace(
        'key.startsWith("color")', 'key.find("color") == 0')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        for flags in ([], ['-DMQTT_CLIENT']):
            subprocess.run(['g++', '-std=c++11', *flags, '-I', base, '-I',
                            ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                            '-x', 'c++', '-', '-o', binary], input=source + checks, text=True, check=True)
            subprocess.run([binary], cwd=tmp, check=True)
