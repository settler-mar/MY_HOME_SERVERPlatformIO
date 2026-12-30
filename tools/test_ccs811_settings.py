"""Test CCS811 settings and compensation using the actual module and a RAM filesystem."""
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_settings_storage import ROOT, base, host, part

fixture = r'''
#include "signal_address.h"
using boolean = bool;
#define T_PERIOD 10
#define MIN_INTERVAL 1
#define LOW 0
#define HIGH 1
#define OUTPUT 1
struct MqttTopicSet {
  std::vector<String> topics;
  void add(const SignalAddress& a) {
    if (a.mqtt()) topics.push_back(a.text());
  }
};
struct BaseModule {
  String name, url;
  virtual void collectMqtt(MqttTopicSet&) {}
};
enum Method { HTTP_GET, HTTP_POST };
struct Request {
  Method verb;
  std::vector<std::pair<String,String>> fields;
  String body;
  int status = 0;
  Method method() { return verb; }
  int args() { return fields.size(); }
  String argName(int i) { return fields.at(i).first; }
  String arg(int i) { return fields.at(i).second; }
  String arg(const String& name) {
    for (auto& f : fields) if (f.first == name) return f.second;
    return "";
  }
  bool hasArg(const String& name) {
    for (auto& f : fields) if (f.first == name) return true;
    return false;
  }
  void send(int code, const char*, String data) { status = code; body = data; }
} server;
unsigned refresh, i2c, power;
void mqttRequestTopics() { refresh++; }
template<typename... A> void to_debug(int, A...) {}
void delay(int) {}
void pinMode(int,int) { power++; }
void digitalWrite(int,int) { power++; }
String PrintBytes(uint8_t b) {
  char out[3];
  snprintf(out, sizeof(out), "%02x", b);
  return out;
}
bool sensorReady = true, sensorError = false;
std::vector<std::pair<float,float>> environment;
struct Adafruit_CCS811 {
  bool begin(int) { i2c++; return sensorReady; }
  bool available() { i2c++; return true; }
  bool readData() { i2c++; return sensorError; }
  uint16_t geteCO2() { i2c++; return 520; }
  uint16_t getTVOC() { i2c++; return 11; }
  void setEnvironmentalData(float hum, float temp) { i2c++; environment.emplace_back(hum,temp); }
};
unsigned long t_sec;
std::vector<String> published, local;
template<typename T> void pub_value(const SignalAddress& route, T) { published.push_back(route.text()); }
template<typename T> void ModelSetLocalStart(const String& code, T) { local.push_back(code); }
'''

checks = r'''
const String path = "/config/ccs811-5a.json";
const String pagePath = "/pages/ccs811-5a.json";
const String backup = path + ".bak";
const String original = R"JSON({"addr_hum":"m/humidity","addr_temp":"m/temperature","mqtt_eco2":"m/eco2","mqtt_tvoc":"n/tvoc","interval":7})JSON";
DynamicJsonDocument response(4096);

void request(CCS811Model& d, Method verb, std::vector<std::pair<String,String>> fields, int code = 200) {
  server.verb = verb;
  server.fields = fields;
  server.status = 0;
  unsigned before = i2c;
  assert(d.config_http("/" + d.url) && server.status == code);
  assert(!deserializeJson(response, server.body));
  assert(i2c == before);
}
void read(CCS811Model& d, int interval, String hum, String temp,
          String eco = "m/eco2", String voc = "n/tvoc") {
  request(d, HTTP_GET, {});
  assert(response["interval"] == interval);
  assert(response["addr_hum"] == hum && response["addr_temp"] == temp);
  assert(response["mqtt_eco2"] == eco && response["mqtt_tvoc"] == voc);
  assert(response["local_name_eco2"] == "ccs811-5a.eco2");
  assert(response["local_name_tvoc"] == "ccs811-5a.tvoc");
}
void topics(CCS811Model& d, std::vector<String> expected) {
  MqttTopicSet set;
  d.collectMqtt(set);
  assert(set.topics == expected);
}
void sample(CCS811Model& d, std::vector<String> outputs) {
  published.clear();
  local.clear();
  t_sec += 100;
  assert(d.sensor());
  assert(published == outputs);
  assert((local == std::vector<String>{"ccs811-5a.eco2","ccs811-5a.tvoc"}));
}
void env(float hum, float temp) {
  assert(!environment.empty());
  assert(environment.back().first == hum && environment.back().second == temp);
}
int main() {
  installPage();
  CCS811Model absent(0x5a);
  unsigned w = writes, r = refresh;
  read(absent, 3, "", "", "", "");
  topics(absent, {});
  sample(absent, {});
  assert(!disk.count(path) && writes == w && refresh == r && !power);
  assert(disk.count(pagePath));
  DynamicJsonDocument page(2048);
  assert(!deserializeJson(page,disk[pagePath]) && page["url"] == "/ccs811-5a");
  assert(!disk.count(pagePath + ".tmp") && !disk.count(pagePath + ".bak"));

  disk[path] = R"({"addr_hum":"lSI7021.hum","addr_temp":"lSI7021.temp","mqtt_eco2":"/home/ccs811-5a/eco2","mqtt_tvoc":"n/tvoc","interval":7})";
  CCS811Model oldFactory(0x5a);
  read(oldFactory, 7, "", "", "", "n/tvoc");
  topics(oldFactory, {});

  disk[path] = original;
  CCS811Model d(0x5a);
  w = writes; r = refresh;
  read(d,7,"m/humidity","m/temperature");
  topics(d, {"m/humidity","m/temperature"});
  request(d,HTTP_GET,{{"interval","8"},{"addr_hum","m/wrong"}});
  request(d,HTTP_POST,{{"mqtt_eco2","m/wrong"},{"mqtt_tvoc","m/wrong"}});
  request(d,HTTP_POST,{{"interval","7"},{"addr_hum","m/humidity"}});
  assert(writes == w && refresh == r && disk[path] == original);
  request(d,HTTP_POST,{{"interval","8"},{"mqtt_eco2","m/wrong"}});
  assert(writes == w+1 && refresh == r);
  read(d,8,"m/humidity","m/temperature");
  sample(d,{"m/eco2","n/tvoc"});
  DynamicJsonDocument meta(2048);
  d.val(meta);
  assert(meta[0]["data"][0]["code"] == "ccs811-5a.eco2");
  assert(meta[0]["data"][1]["code"] == "ccs811-5a.tvoc");
  assert(meta[0]["data"][0]["mqtt"] == "m/eco2" && meta[0]["data"][1]["mqtt"] == "n/tvoc");

  d.dataIn("m/humidity","65.9");
  d.dataIn("m/temperature","17.5");
  env(65,17.5);
  unsigned e = environment.size();
  for (auto invalid : std::vector<String>{"", "-1", "101", "nan", "inf", "1x", String("1\0",2)}) {
    d.dataIn("m/humidity",invalid);
    assert(environment.size() == e);
  }
  for (auto invalid : std::vector<String>{"", "-26", "103", "nan", "inf", "12abc", "1e999"}) {
    d.dataIn("m/temperature",invalid);
    assert(environment.size() == e);
  }
  d.dataIn("m/wrong","5");
  assert(environment.size() == e);
  d.dataIn("m/humidity","0"); env(0,17.5);
  d.dataIn("m/humidity","100"); env(100,17.5);
  d.dataIn("m/temperature","-25"); env(100,-25);
  d.dataIn("m/temperature","17.5"); env(100,17.5);

  e = environment.size();
  w = writes;
  auto saved = disk;
  for (auto invalid : std::vector<String>{"0","-1","214748365","1.5","1x","",String("1\0",2)}) {
    request(d,HTTP_POST,{{"interval",invalid}},400);
    assert(disk == saved && writes == w && refresh == r);
  }
  request(d,HTTP_POST,{{"addr_hum","m/new"},{"addr_hum","m/other"}},400);
  request(d,HTTP_POST,{{"addr_hum",String("m/a\0b",5)}},400);
  failOpen = true;
  request(d,HTTP_POST,{{"addr_hum","m/new"}},500);
  failOpen = false;
  assert(disk == saved && refresh == r);
  full = true;
  request(d,HTTP_POST,{{"addr_hum","m/new"}},500);
  full = false;
  assert(disk == saved && refresh == r);
  for (int phase : {1,2}) {
    failRename = renames + phase;
    request(d,HTTP_POST,{{"addr_hum","m/new"}},500);
    assert(disk[path] == saved[path] && !disk.count(path + ".tmp") && refresh == r);
  }
  read(d,8,"m/humidity","m/temperature");
  assert(environment.size() == e);
  request(d,HTTP_POST,{{"addr_hum","m/new"}});
  assert(refresh == r+1 && environment.size() == e);
  topics(d,{"m/new","m/temperature"});
  d.dataIn("m/humidity","77");
  assert(environment.size() == e);
  sample(d,{"m/eco2","n/tvoc"});
  assert(environment.size() == e+1);
  env(30,17.5);
  d.dataIn("m/new","50");
  env(50,17.5);
  e = environment.size();
  request(d,HTTP_POST,{{"addr_temp","m/newtemp"}});
  assert(refresh == r+2 && environment.size() == e);
  sample(d,{"m/eco2","n/tvoc"});
  env(50,20);
  d.dataIn("m/newtemp","19");
  env(50,19);
  sensorError = true;
  t_sec += 100;
  assert(!d.sensor());
  sensorError = false;
  env(50,19);
  CCS811Model reload(0x5a);
  read(reload,8,"m/new","m/newtemp");

  disk[path] = "!";
  disk[backup] = original;
  CCS811Model recovered(0x5a);
  w = writes;
  read(recovered,7,"m/humidity","m/temperature");
  request(recovered,HTTP_POST,{{"interval","7"}});
  assert(writes == w && disk[path] == "!");
  request(recovered,HTTP_POST,{{"interval","9"}});
  assert(disk[backup] == original);
  CCS811Model after(0x5a);
  read(after,9,"m/humidity","m/temperature");
  disk.erase(backup);
  for (const auto& invalid : std::vector<String>{"!","[]",R"JSON({"interval":214748365})JSON",R"JSON({"addr_temp":42})JSON"}) {
    disk[path] = invalid;
    CCS811Model bad(0x5a);
    w = writes; r = refresh; e = environment.size();
    request(bad,HTTP_GET,{},409);
    request(bad,HTTP_POST,{{"interval","9"}},409);
    d.dataIn("other","10");
    bad.dataIn("lSI7021.hum","10");
    assert(disk[path] == invalid && writes == w && refresh == r && environment.size() == e);
    topics(bad,{});
    sample(bad,{});
  }

  disk[path] = "{}";
  CCS811Model empty(0x5a);
  read(empty,3,"","","","");
  disk[path] = R"JSON({"interval":"0","addr_temp":"lSI7021.temp"})JSON";
  CCS811Model partial(0x5a);
  read(partial,3,"","","","");
  request(partial,HTTP_POST,{{"interval","214748364"}});
  read(partial,214748364,"","","","");
  request(partial,HTTP_POST,{{"interval","1"}});

  const String longRoute = "m/" + String(1550,'a');
  disk[path] = "{\"addr_hum\":\"m/humidity\",\"addr_temp\":\"m/temperature\",\"mqtt_eco2\":\"" + longRoute + "\",\"mqtt_tvoc\":\"n/tvoc\",\"interval\":7}";
  CCS811Model lengthy(0x5a);
  read(lengthy,7,"m/humidity","m/temperature",longRoute);
  request(lengthy,HTTP_POST,{{"addr_temp","m/changed"},{"mqtt_eco2","m/ignored"}});
  CCS811Model lengthyReload(0x5a);
  read(lengthyReload,7,"m/humidity","m/changed",longRoute);
  saved = disk; r = refresh;
  request(lengthy,HTTP_POST,{{"addr_temp","m/" + String(1600,'b')}},500);
  assert(disk == saved && refresh == r);
  read(lengthy,7,"m/humidity","m/changed",longRoute);

  // A stored document must fit the same 2048-byte budget when read again.
  disk[path] = original;
  CCS811Model boundary(0x5a);
  for (size_t len = 1730; len < 1950; len++) {
    const String route = "m/" + String(len,'x');
    const auto previous = disk;
    r = refresh;
    server.verb = HTTP_POST;
    server.fields = {{"addr_hum",route}};
    assert(boundary.config_http("/" + boundary.url));
    if (server.status == 500) {
      assert(disk == previous && refresh == r);
      break;
    }
    assert(server.status == 200);
    DynamicJsonDocument verify(2048);
    assert(loadJsonFile(path,verify) && verify["addr_hum"] == route);
    assert(len < 1949);
  }

  std::cout << "PASS: CCS811 settings, persistence, rollback, routes, fixed outputs, compensation and pages\n";
}
'''

def program():
    source = host.split('#include "storage_status.h"')[0]
    source = source.replace('int(disk[path][pos++])', 'int((unsigned char)disk[path][pos++])')
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += fixture
    source += part(base / 'define.h', '#ifndef sensor_test', '#ifndef add_log')
    module = ROOT / 'src/module'
    source += (module / 'sensor_publication_settings.h').read_text().replace('#pragma once', '')
    actual = (module / 'ccs811.h').read_text().split('void CCS811Model_init()')[0]
    actual = actual.replace('#include "sensor_publication_settings.h"', '').replace('#include "Adafruit_CCS811.h"', '')
    source += actual.replace('String(eco2)', 'std::to_string(eco2)').replace('String(tvoc)', 'std::to_string(tvoc)')
    raw = (ROOT / 'data/pages_base/ccs811.json').read_text()
    fields = json.loads(raw)['data']
    assert {f['name'] for f in fields if f['type'] == 'signal'} == {'addr_hum','addr_temp'}
    assert all(f['direction'] == 'in' and f['preserve'] and f['empty'] for f in fields if f['type'] == 'signal')
    assert not any(f['name'].startswith('mqtt_') or f['type'] == 'addr_out' for f in fields)
    assert {f['name'] for f in fields if f['name'].startswith('local_name_')} == {'local_name_eco2','local_name_tvoc'}
    source += f'\nvoid installPage() {{ disk["/pages_base/ccs811.json"] = R"JSON({raw})JSON"; }}\n'
    return source + checks


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-DMQTT_CLIENT', '-fsanitize=undefined', '-I', base, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=program(), text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
