"""Host checks for JSON routes using the actual module and atomic storage."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part

fixture = r'''
using byte = uint8_t;
using boolean = bool;
#define MQTT_CLIENT
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define elif else if
struct MqttTopicSet {
  std::vector<String> topics;
  void add(const SignalAddress& addr) { if (!addr.empty()) topics.push_back(addr.text()); }
};
struct BaseModule {
  String name, url;
  virtual void collectMqtt(MqttTopicSet&) {}
};
void to_debug(int, const char*, const char*) {}
bool operator==(const String& text, const SignalAddress& address) { return address.matches(text); }
bool operator!=(const String& text, const SignalAddress& address) { return !address.matches(text); }
unsigned starts;
void mqttRequestTopics() { starts++; }
std::vector<std::pair<String,String>> published;
void pub_value_t(const SignalAddress& addr, const String& value) {
  published.push_back({addr.text(), value});
}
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
  void send(int code, const char*, String data) { status = code; body = data; }
} server;
bool shortResponse = false, failResponseCapacity = false;
size_t responseCapacity(size_t capacity) { return failResponseCapacity ? 0 : capacity; }
template<class... Args> size_t serializeModelJson(Args&&... args) {
  return serializeJson(std::forward<Args>(args)...);
}
size_t serializeModelJson(DynamicJsonDocument& doc, String& out) {
  size_t size = serializeJson(doc, out);
  if (shortResponse && size) { out.resize(out.size()-1); return size-1; }
  return size;
}
#define serializeJson serializeModelJson
'''
checks = r'''
const String path = "/config/json0.json", url = "/json0";
const String legacy = R"JSON({"addr_in":"m/legacy/json", "vars":[{"name":"a","type":"1","addr":"lclock.timestamp"},{"name":"b","type":2,"addr":"m/legacy/value"}]})JSON";
DynamicJsonDocument response(8192);
void request(JSON_Model& device, int code) {
  server.status = 0;
  assert(device.config_http(url));
  if (server.status != code) std::cerr << "Expected " << code << " got " << server.status << ": " << server.body << std::endl;
  assert(server.status == code);
  assert(!deserializeJson(response,server.body));
}
void get() { server.verb = HTTP_GET; server.fields.clear(); }
void post(std::initializer_list<std::pair<String,String>> fields) { server.verb = HTTP_POST; server.fields = fields; }
void setup(const String& config = legacy) {
  disk.clear();
  if (!config.empty()) disk[path] = config;
  disk["/pages_base/json.json"] = schema;
  published.clear();
}
void assertRows(const String& addr, const String& a, const String& b) {
  assert(response["addr_in"] == addr && response["vars"].size() == 2);
  assert(response["vars"][0] == "a" && response["vars"][1] == "b");
  assert(response["vars_type"][0] == 1 && response["vars_type"][1] == 2);
  assert(response["vars_addr"][0] == a && response["vars_addr"][1] == b);
}
void expectTopics(JSON_Model& d, std::initializer_list<String> expected) {
  MqttTopicSet set;
  d.collectMqtt(set);
  assert(set.topics == std::vector<String>(expected));
}
void routeTest() {
  setup();
  JSON_Model d("JSON Test");
  DynamicJsonDocument form(4096);
  assert(!deserializeJson(form,disk["/pages/json0.json"]));
  assert(form["title"] == "JSON Test" && form["url"] == url && form["ports"] == true);
  assert(form["data"][1]["type"] == "signal" && !form["data"][1].containsKey("direction"));
  assert(form["types"]["vars"][2]["direction"] == "in");
  unsigned count = writes, calls = starts;
  get(); server.fields = {{"id","json0"},{"addr_in","m/wrong"}};
  request(d,200); assertRows("m/legacy/json","lclock.timestamp","m/legacy/value");
  assert(disk[path] == legacy && writes == count && starts == calls);
  JSON_Model samePage("JSON Test");
  assert(writes == count);
  calls = starts;
  expectTopics(d,{"m/legacy/json","lclock.timestamp","m/legacy/value"});
  assert(!d.config_http("/other"));
  d.dataIn("m/legacy/json",R"JSON({"a":"abc","b":-2.5})JSON");
  get(); request(d,200);
  assert(response["vars_val"][0] == "abc" && response["vars_val"][1] == -2.5);
  d.dataIn("m/legacy/value"," 0 ");
  d.loop();
  // Legacy full form and old repeated-array keys are accepted without a write.
  post({{"id","json0"},{"addr_in","m/legacy/json"},{"vars","a"},{"vars","b"},
        {"vars_type","1"},{"vars_type","2"},{"vars_addr","lclock.timestamp"},{"vars_addr","m/legacy/value"}});
  request(d,200);
  assert(response["vars_val"][0] == "abc" && response["vars_val"][1] == 0);
  assert(disk[path] == legacy && writes == count && starts == calls);
  assert(published.empty()); d.loop(); assert(published.empty()); d.loop();
  assert(published.size() == 1 && published[0].first == "m/legacy/json");
  DynamicJsonDocument payload(2048);
  assert(!deserializeJson(payload,published[0].second));
  assert(payload["a"] == "abc" && payload["b"] == 0);
  for (String invalid : {"nan","inf","2x","1e200","","false"}) {
    d.dataIn("m/legacy/value",invalid);
    get(); request(d,200);
    assert(response["vars_val"][1].isNull());
    d.loop(); d.loop(); d.loop();
    assert(!deserializeJson(payload,published.back().second) && payload["b"].isNull());
  }
  d.dataIn("m/legacy/json",R"JSON({"b":"-3.25"})JSON");
  d.dataIn("m/legacy/json","not JSON");
  get(); request(d,200);
  assert(response["vars_val"][0] == "abc" && response["vars_val"][1] == -3.25);
  d.dataIn("m/legacy/json",R"JSON({"b":"4\u00005"})JSON");
  get(); request(d,200); assert(response["vars_val"][1].isNull());
  d.dataIn("m/legacy/value","7.5");
  d.loop(); d.loop(); d.loop();
  d.dataIn("m/legacy/json",published.back().second);
  get(); request(d,200); assert(response["vars_val"][1] == 7.5);
  post({{"id","json0"}}); request(d,200);
  assert(writes == count && starts == calls && response["vars_val"][1] == 7.5);
  // Partial list update retains input address and the unchanged row's live value.
  post({{"vars[]","a"},{"vars[]","b"},{"vars_type[]","1"},{"vars_type[]","2"},
        {"vars_addr[]","lclock.timestamp"},{"vars_addr[]","e/new/numeric"}});
  request(d,200); assertRows("m/legacy/json","lclock.timestamp","e/new/numeric");
  assert(response["vars_val"][0] == "abc" && response["vars_val"][1].isNull());
  assert(writes == count+1 && starts == calls+1);
  DynamicJsonDocument saved(1024);
  assert(loadJsonFile(path,saved));
  assert(saved["vars"][0]["addr"] == "lclock.timestamp" && saved["vars"][1]["addr"] == "e/new/numeric");
  assert(disk[path].find("[-701,") != String::npos && disk[path].find("[-702,") != String::npos);
  assert(disk[path] != legacy);
  JSON_Model reloaded("JSON Test");
  get(); request(reloaded,200); assertRows("m/legacy/json","lclock.timestamp","e/new/numeric");
  expectTopics(reloaded,{"m/legacy/json","lclock.timestamp","e/new/numeric"});
  post({{"addr_in","n/legacy/json"}}); request(d,200);
  assertRows("n/legacy/json","lclock.timestamp","e/new/numeric");
  assert(response["vars_val"][0] == "" && response["vars_val"][1].isNull());
  post({{"clear_vars","1"}}); request(d,200);
  assert(response["addr_in"] == "n/legacy/json" && response["vars"].size() == 0 &&
         response["vars_val"].size() == 0);
  expectTopics(d,{"n/legacy/json"});
  post({{"addr_in",""}}); request(d,200);
  expectTopics(d,{});
  JSON_Model cleared("JSON Test");
  get(); request(cleared,200);
  assert(response["addr_in"] == "" && response["vars"].size() == 0);
}

void failureTest() {
  setup();
  JSON_Model d;
  d.dataIn("m/legacy/json",R"JSON({"a":"abc","b":12})JSON");
  auto before = disk;
  unsigned count = writes, calls = starts;
  for (const auto& fields : std::vector<std::vector<std::pair<String,String>>>{
    {{"addr_in","x"},{"addr_in","x"}},
    {{"id","json0"},{"id","json0"}},
    {{"clear_vars","1"},{"clear_vars","1"}},
    {{"clear_vars","0"}},
    {{"clear_vars","1"},{"vars","a"},{"vars_type","1"},{"vars_addr","x"}},
    {{"vars","a"},{"vars_type","1"}},
    {{"vars_type","2"}},
    {{"vars_addr","x"}},
    {{"vars","a"},{"vars_type","3"},{"vars_addr","x"}},
    {{"vars","a"},{"vars_type"," 1"},{"vars_addr","x"}},
    {{"vars","a"},{"vars_type","1"},{"vars_addr",String("x\0y",3)}},
    {{"vars",String("a\0b",3)},{"vars_type","1"},{"vars_addr","x"}},
    {{"addr_in",String("m/x\0y",5)}}
  }) {
    server.verb = HTTP_POST; server.fields = fields; request(d,400);
  }
  post({});
  for (int i=0; i<21; i++) {
    server.fields.push_back({"vars","x"});
    server.fields.push_back({"vars_type","2"});
    server.fields.push_back({"vars_addr","m/x"});
  }
  request(d,400);
  server.fields.resize(60);
  // In this 64-bit host the twentieth row exceeds the unchanged 1024-byte budget.
  request(d,500);
  post({{"addr_in",String(1500,'x')}}); request(d,500);
  post({{"vars","a"},{"vars_type","1"},{"vars_addr",String(1500,'x')}}); request(d,500);
  assert(disk == before && writes == count && starts == calls);

  post({{"addr_in","m/changed"}});
  failResponseCapacity = true; request(d,500); failResponseCapacity = false;
  shortResponse = true; request(d,500); shortResponse = false;
  failOpen = true; request(d,500); failOpen = false;
  assert(disk == before && writes == count && starts == calls);
  full = true; request(d,500); full = false;
  assert(disk == before && starts == calls);
  for (int failure : {1,2}) {
    failRename = renames + failure;
    request(d,500);
    assert(disk == before && starts == calls);
  }
  get(); request(d,200);
  assertRows("m/legacy/json","lclock.timestamp","m/legacy/value");
  assert(response["vars_val"][0] == "abc" && response["vars_val"][1] == 12);
  // A response that cannot represent a preserved unchanged live value cannot commit.
  d.dataIn("lclock.timestamp",String(5000,'z'));
  count = writes;
  get(); request(d,500);
  post({{"vars","a"},{"vars","b"},{"vars_type","1"},{"vars_type","2"},
        {"vars_addr","lclock.timestamp"},{"vars_addr","m/other"}});
  request(d,500);
  assert(disk == before && writes == count && starts == calls);
  d.dataIn("lclock.timestamp","abc");
  get(); request(d,200);
  assertRows("m/legacy/json","lclock.timestamp","m/legacy/value");
  assert(response["vars_val"][0] == "abc" && response["vars_val"][1] == 12);
}

void recoveryTest() {
  setup("!");
  disk[path+".bak"] = legacy;
  JSON_Model d;
  get(); request(d,200);
  assertRows("m/legacy/json","lclock.timestamp","m/legacy/value");
  unsigned count = writes;
  post({{"addr_in","m/legacy/json"}}); request(d,200);
  assert(writes == count+1 && disk[path+".bak"] == legacy && disk[path] != "!");
  JSON_Model reloaded;
  get(); request(reloaded,200);
  assertRows("m/legacy/json","lclock.timestamp","m/legacy/value");
  for (String invalid : {"!","[]",R"JSON({"addr_in":42})JSON",R"JSON({"vars":[{"type":3}]})JSON",
                         R"JSON({"addr_in":"m/a\u0000b"})JSON"}) {
    setup(invalid);
    disk[path+".bak"] = "!";
    count = starts;
    JSON_Model corrupt;
    assert(starts == count);
    expectTopics(corrupt,{});
    count = writes;
    get(); request(corrupt,409);
    post({{"clear_vars","1"}}); request(corrupt,409);
    corrupt.dataIn("m/JSON_Model/val",R"JSON({"value":1})JSON");
    corrupt.loop(); corrupt.loop(); corrupt.loop();
    assert(published.empty() && writes == count && disk[path] == invalid);
  }
  setup("");
  JSON_Model absent;
  expectTopics(absent,{});
  get(); request(absent,200);
  assert(response["addr_in"] == "" && response["vars"].size() == 0 && !disk.count(path));
  setup(R"JSON({"addr_in":"m/JSON_Model/val"})JSON");
  JSON_Model factoryRoute;
  get(); request(factoryRoute,200);
  assert(response["addr_in"] == "");
  expectTopics(factoryRoute,{});
}
void longRouteTest() {
  String route = "m/" + String(898,'x');
  setup("{\"addr_in\":\"" + route + "\"}");
  JSON_Model d;
  get(); request(d,200); assert(response["addr_in"] == route);
  unsigned count=writes;
  auto before=disk;
  post({{"vars","a"},{"vars_type","1"},{"vars_addr","e/legacy/long"}});
  request(d,500); assert(disk == before && writes == count);
  get(); request(d,200);
  assert(response["addr_in"] == route && response["vars"].size() == 0);
}
int main() {
  routeTest(); failureTest(); recoveryTest(); longRouteTest();
  std::cout << "PASS: JSON legacy/packed, GET id, partial/no-op/clear, limits, rollback, recovery, numeric publication\n";
}
'''
if __name__ == '__main__':
    page = ROOT / 'data/pages_base/json.json'
    schema = json.loads(page.read_text())
    assert schema['ports']
    input_address = schema['data'][1]
    var_address = schema['types']['vars'][2]
    assert input_address['type'] == var_address['type'] == 'signal'
    assert input_address['name'] == 'addr_in' and 'direction' not in input_address
    assert var_address['name'] == 'addr' and var_address['direction'] == 'in'
    assert 'kind' not in var_address
    assert all(f['empty'] and f['preserve'] for f in (input_address, var_address))
    source = host.split('#include "storage_status.h"')[0].replace(
        'int(disk[path][pos++])', 'int((unsigned char)disk[path][pos++])')
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += fixture
    source += f'const char* schema = R"JSON({page.read_text()})JSON";\n'
    source += part(ROOT / 'src/module/json.h', 'class JSON_Model', 'void JSON_PARSER_Model_init()')
    source = source.replace('String(i)', 'std::to_string(i)').replace(
        'DynamicJsonDocument response(4096);', 'DynamicJsonDocument response(responseCapacity(4096));')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-I', base, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=source+checks, text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
