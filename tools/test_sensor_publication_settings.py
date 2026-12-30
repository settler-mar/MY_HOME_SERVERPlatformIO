"""Host regression of the actual six sensor modules and their atomic settings."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import ROOT, base, host, part

module = ROOT / 'src/module'
pages = ROOT / 'data/pages_base'
fixture = r'''
using byte = uint8_t;
using boolean = bool;
using std::isnan;
#define T_PERIOD 10
#define MIN_INTERVAL 1
#define AIR_TH_MODE 0
#define ENS160_ADDR 0x53
#define BMP085_I2CADDR 0x77
#define PRESSURE_TYPE 2
#define ENCODER_CNT 1
#define ISR_PREFIX
#define INPUT 0
#define RISING 0
#define CHANGE 0
struct BaseModule { String name, url; };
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
    for (auto& f : fields) if (f.first == name) return f.second;
    return "";
  }
  bool hasArg(const String& name) {
    for (auto& f : fields) if (f.first == name) return true;
    return false;
  }
  void send(int code, const char*, String data) { status = code; body = data; }
} server;
template<typename... A> void to_debug(int, A...) {}
void delay(int) {}
void pinMode(int,int) {}
int digitalRead(int) { return 0; }
int digitalPinToInterrupt(int p) { return p; }
void attachInterrupt(int, void(*)(), int) {}
String PrintBytes(uint8_t b) {
  char out[3];
  snprintf(out, sizeof(out), "%02x", b);
  return out;
}
struct WireStub {
  void beginTransmission(int) {}
  byte endTransmission(bool = true) { return 0; }
  void write(int) {}
  void requestFrom(int, int, byte = 1) {}
  int read() { return 1; }
  void readBytes(uint8_t* out, size_t count) { memset(out,1,count); }
} Wire;
struct Adafruit_BMP085 {
  bool begin(int) { return true; }
  float readTemperature() { return 20.0; }
  float readPressure() { return 100000.0; }
};
struct sensor_t {
  const char* name = "test";
  int version = 1, sensor_id = 1;
  float max_value = 100, min_value = 0, resolution = 1;
};
struct sensors_event_t { float temperature, relative_humidity; };
struct DHT_Channel {
  void getSensor(sensor_t*) {}
  void getEvent(sensors_event_t* v) { v->temperature = 20; v->relative_humidity = 50; }
};
struct DHT_Unified {
  DHT_Unified(uint8_t,uint8_t) {}
  DHT_Channel temperature() { return {}; }
  DHT_Channel humidity() { return {}; }
};
struct VL53L0X {
  void setTimeout(int) {}
  bool init() { return true; }
  void startContinuous() {}
  uint32_t readRangeContinuousMillimeters() { return ++distance; }
  bool timeoutOccurred() { return false; }
  uint32_t distance = 100;
};
unsigned long t_sec;
std::vector<String> published, local;
template<typename T> void pub_value(const SignalAddress& route, T) { published.push_back(route.text()); }
template<typename T> void ModelSetLocalStart(const String& code, T) { local.push_back(code); }
'''

checks = r'''
struct Field { String key, route, code; };
DynamicJsonDocument response(4096);
template<typename T>
void request(T& d, Method verb, std::vector<std::pair<String,String>> fields, int code = 200) {
  server.verb = verb;
  server.fields = fields;
  server.status = 0;
  assert(d.config_http("/" + d.url) && server.status == code);
  assert(!deserializeJson(response, server.body));
}
template<typename T>
void read(T& d, int period, const std::vector<Field>& fields) {
  request(d, HTTP_GET, {});
  assert(response["interval"] == period);
  for (const auto& f : fields)
    assert(response[f.key.c_str()] == f.route);
}
template<typename T>
void values(T& d, const std::vector<Field>& fields, const char* type, bool valid = true) {
  DynamicJsonDocument metadata(4096);
  d.val(metadata);
  JsonObject group = metadata[0].as<JsonObject>();
  if (!group.containsKey("data")) {
    assert(fields.size() == 1);
    assert(group["type"] == type && group["code"] == fields[0].code);
    if (valid && SignalAddress::route(fields[0].route) != SignalAddress::Route::Unknown)
      assert(group["mqtt"] == fields[0].route);
    else assert(!group.containsKey("mqtt"));
    return;
  }
  assert(group["data"].size() == fields.size());
  for (size_t i = 0; i < fields.size(); i++) {
    JsonObject port = group["data"][i];
    assert(port["type"] == type && port["code"] == fields[i].code);
    if (valid && SignalAddress::route(fields[i].route) != SignalAddress::Route::Unknown)
      assert(port["mqtt"] == fields[i].route);
    else assert(!port.containsKey("mqtt"));
  }
}
template<typename T>
void sample(T& d, const std::vector<Field>& fields, bool enabled = true) {
  local.clear();
  published.clear();
  t_sec += 100;
  assert(d.sensor());
  assert(local.size() == fields.size());
  assert(published.size() == (enabled ? fields.size() : 0));
  for (const auto& f : fields) {
    assert(std::find(local.begin(), local.end(), f.code) != local.end());
    if (enabled) assert(std::find(published.begin(), published.end(), f.route) != published.end());
  }
}
String config(const std::vector<Field>& fields, int period) {
  DynamicJsonDocument doc(2048);
  for (const auto& f : fields) doc[f.key] = f.route;
  if (period >= 0) doc["interval"] = period;
  String text;
  serializeJson(doc, text);
  return text;
}

template<typename Factory>
void environmental(Factory make, const String& url, const std::vector<Field>& fields,
                   const std::vector<Field>& defaults, int defaultPeriod, const String& fallback = "") {
  const String path = "/config/" + url + ".json";
  disk.erase(path);
  disk.erase(path + ".bak");
  if (!fallback.empty()) {
    disk.erase(fallback);
    disk.erase(fallback + ".bak");
  }
  auto missing = make();
  const unsigned afterPage = writes;
  read(missing, defaultPeriod, defaults);
  values(missing, defaults, "in.analog");
  sample(missing, defaults, false);
  assert(!disk.count(path) && writes == afterPage);
  const String legacy = config(fields, 7);
  disk[path] = legacy;
  auto device = make();
  const unsigned initial = writes;
  read(device, 7, fields);
  values(device, fields, "in.analog");
  sample(device, fields);
  request(device, HTTP_GET, {{"interval","11"},{fields[0].key,"m/ignored"}});
  assert(response["interval"] == 7 && disk[path] == legacy);
  request(device, HTTP_POST, {{"interval","7"},{fields[0].key,"m/ignored"}});
  assert(disk[path] == legacy && writes == initial);
  request(device, HTTP_POST, {{"interval","8"},{fields[0].key,"m/ignored"}});
  assert(writes == initial + 1);
  read(device, 8, fields);
  sample(device, fields);
  auto reread = make();
  read(reread, 8, fields);
  const auto saved = disk;
  const unsigned count = writes;
  for (const auto& period : std::vector<String>{"0","-1","214748365","1.5","1x","",String("1\0",2)}) {
    request(device, HTTP_POST, {{"interval",period}}, 400);
    assert(disk == saved && writes == count);
    read(device, 8, fields);
  }
  request(device, HTTP_POST, {{"interval","9"},{"interval","10"}}, 400);
  failOpen = true;
  request(device, HTTP_POST, {{"interval","9"}}, 500);
  failOpen = false;
  assert(disk == saved && writes == count);
  full = true;
  request(device, HTTP_POST, {{"interval","9"}}, 500);
  full = false;
  assert(disk == saved);
  read(device, 8, fields);
  request(device, HTTP_POST, {{"interval","214748364"}});
  read(device, 214748364, fields);
  request(device, HTTP_POST, {{"interval","1"}});
  read(device, 1, fields);

  // Syntax error recovers a backup. Change preserves that backup.
  disk[path] = "!";
  disk[path + ".bak"] = legacy;
  auto fromBackup = make();
  read(fromBackup, 7, fields);
  const unsigned backupCount = writes;
  request(fromBackup, HTTP_POST, {{"interval","7"}});
  assert(writes == backupCount && disk[path] == "!");
  request(fromBackup, HTTP_POST, {{"interval","9"}});
  assert(disk[path + ".bak"] == legacy);
  read(fromBackup, 9, fields);
  auto backupReload = make();
  read(backupReload, 9, fields);

  // A missing legacy route was disabled. A missing scalar keeps the default.
  auto disabled = fields;
  for (auto& f : disabled) f.route.clear();
  disk[path] = "{}";
  auto partial = make();
  read(partial, defaultPeriod, disabled);
  disk[path] = config({fields[0]}, 7);
  auto oneRoute = make();
  auto oneExpected = disabled;
  oneExpected[0].route = fields[0].route;
  read(oneRoute, 7, oneExpected);
  request(oneRoute, HTTP_POST, {{"interval","8"}});
  read(oneRoute, 8, oneExpected);
  auto oneReload = make();
  read(oneReload, 8, oneExpected);
  disk[path] = config(fields, -1);
  auto noPeriod = make();
  read(noPeriod, defaultPeriod, fields);
  disk[path] = "{\"interval\":\"0\"}";
  auto minimumLegacy = make();
  read(minimumLegacy, 3, disabled);
  // Do not replace unreadable or semantically invalid settings.
  for (const String& invalid : std::vector<String>{"!", "[]", "{\"interval\":214748365}",
      "{\"interval\":null}", "{\"" + fields[0].key + "\":42}",
      "{\"" + fields[0].key + "\":\"m/a\\u0000b\"}"}) {
    disk[path] = invalid;
    disk[path + ".bak"] = "!";
    if (!fallback.empty()) disk[fallback] = legacy;
    auto blocked = make();
    const auto before = disk;
    const unsigned blockedWrites = writes;
    request(blocked, HTTP_GET, {}, 409);
    request(blocked, HTTP_POST, {{"interval","9"}}, 409);
    values(blocked, defaults, "in.analog", false);
    sample(blocked, defaults, false);
    assert(disk == before && writes == blockedWrites);
  }

  // A corrupt backup alone blocks legacy fallback.
  disk.erase(path);
  disk[path + ".bak"] = "!";
  auto badBackup = make();
  request(badBackup, HTTP_POST, {{"interval","9"}}, 409);
  assert(!disk.count(path));
  disk.erase(path + ".bak");
  if (!fallback.empty()) {
    disk[fallback] = legacy;
    auto old = make();
    read(old, 7, fields);
    request(old, HTTP_POST, {{"interval","8"}});
    assert(disk[fallback] == legacy && disk.count(path));
    auto modern = make();
    read(modern, 8, fields);
  }
}
void encoder() {
  const String path = "/config/encoder-7.json";
  const std::vector<Field> fields = {{"mqtt_left","llegacy.left","encoder-7.left"},
                                    {"mqtt_right","m/encoder/old","encoder-7.right"}};
  const String legacy = config(fields, -1);
  disk[path] = legacy;
  EncoderMY d({7,8,"Encoder"},0);
  const unsigned count = writes;
  for (Method method : {HTTP_GET, HTTP_POST}) {
    request(d, method, {{"id","encoder"},{"mqtt_left","m/ignored"}});
    assert(response["mqtt_left"] == fields[0].route && response["mqtt_right"] == fields[1].route);
    assert(response["left"] == fields[0].code && response["right"] == fields[1].code);
  }
  values(d, fields, "in.didgi");
  local.clear();
  published.clear();
  EncoderMY_counter[0] = 1;
  d.loopFast();
  EncoderMY_counter[0] = -1;
  d.loopFast();
  assert((local == std::vector<String>{fields[0].code,fields[1].code}));
  assert((published == std::vector<String>{fields[0].route,fields[1].route}));
  assert(disk[path] == legacy && writes == count);
  disk[path] = "{\"mqtt_left\":\"m/one\"}";
  EncoderMY partial({7,8,"Encoder"},0);
  request(partial, HTTP_GET,{});
  assert(response["mqtt_left"] == "m/one" && response["mqtt_right"] == "");
  disk[path] = "!";
  disk[path + ".bak"] = "!";
  EncoderMY blocked({7,8,"Encoder"},0);
  const auto before = disk;
  request(blocked, HTTP_GET, {}, 409);
  request(blocked, HTTP_POST, {{"id","encoder"}}, 409);
  values(blocked, fields, "in.didgi", false);
  published.clear(); local.clear();
  EncoderMY_counter[0] = 1;
  blocked.loopFast();
  assert(published.empty() && local == std::vector<String>{fields[0].code});
  assert(disk == before && writes == count);
}
void distance() {
  const String path = "/config/vl53l0x.json";
  const std::vector<Field> fields = {{"addr","n/room/old","vl53l0x"}};
  const String legacy = config(fields, 7);
  disk[path] = legacy;
  VL53L0X_Model d;
  const unsigned count = writes;
  read(d, 7, fields);
  values(d, fields, "in.analog");
  request(d, HTTP_POST, {{"addr","m/ignored"},{"dot","1"}});
  assert(disk[path] == legacy && writes == count);
  request(d, HTTP_POST, {{"interval","7"}});
  assert(disk[path] == legacy && writes == count);
  request(d, HTTP_POST, {{"interval","8"},{"addr","m/ignored"}});
  read(d, 8, fields);
  sample(d, fields);
  const auto before = disk;
  failOpen = true;
  request(d, HTTP_POST, {{"interval","9"}}, 500);
  failOpen = false;
  assert(disk == before);
  read(d, 8, fields);
  request(d, HTTP_POST, {{"interval","0"}});
  read(d, 0, fields);
  VL53L0X_Model off;
  read(off, 0, fields);
  t_sec += 100;
  assert(!off.sensor());
  disk[path] = "!";
  disk[path + ".bak"] = legacy;
  VL53L0X_Model recovered;
  read(recovered, 7, fields);
  request(recovered, HTTP_POST, {{"interval","9"}});
  assert(disk[path + ".bak"] == legacy);
  disk[path] = "{\"interval\":6}";
  VL53L0X_Model partial;
  read(partial, 6, {{"addr","","vl53l0x"}});
  disk[path] = R"({"interval":6,"addr":"m/VL53L0X_Model/val"})";
  VL53L0X_Model oldFactory;
  read(oldFactory, 6, {{"addr","","vl53l0x"}});
  values(oldFactory, {{"addr","","vl53l0x"}}, "in.analog");
  disk[path] = "{\"interval\":-1}";
  disk[path + ".bak"] = "!";
  VL53L0X_Model blocked;
  request(blocked, HTTP_GET, {}, 409);
  request(blocked, HTTP_POST, {{"interval","10"}}, 409);
  values(blocked, fields, "in.analog", false);
  sample(blocked, fields, false);
}

template<typename Factory>
void longPeriod(Factory make, const String& url, std::vector<Field> fields, size_t length) {
  const String path = "/config/" + url + ".json";
  fields[0].route = "m/" + String(length-2,'r');
  disk[path] = config(fields,7);
  disk.erase(path + ".bak");
  auto d = make();
  auto complete = [&](int period) {
    assert(response["interval"] == period);
    for (const auto& field : fields) {
      assert(response[field.key] == field.route);
      const String suffix = field.code.substr(url.length());
      const String attr = suffix.empty() ? "" : "_" + suffix.substr(1);
      assert(response.containsKey("val" + attr));
      assert(response["local_name" + attr] == field.code);
    }
  };
  read(d, 7, fields);
  complete(7);
  const auto before = disk;
  const unsigned count = writes;
  request(d, HTTP_POST, {{"interval","7"}});
  complete(7);
  assert(disk == before && writes == count);
  failOpen = true;
  request(d, HTTP_POST, {{"interval","8"}}, 500);
  failOpen = false;
  assert(disk == before && writes == count);
  read(d, 7, fields);
  request(d, HTTP_POST, {{"interval","8"}});
  complete(8);
  auto reload = make();
  read(reload, 8, fields);
  complete(8);
}
void longEncoder() {
  const String path = "/config/encoder-7.json";
  const String route = "m/" + String(878, 'r');
  disk[path] = config({{"mqtt_left",route,"encoder-7.left"},{"mqtt_right","","encoder-7.right"}}, -1);
  disk.erase(path+".bak");
  EncoderMY d({7,8,"Encoder"},0);
  const auto before = disk;
  for (Method method : {HTTP_GET,HTTP_POST}) {
    request(d,method,{{"id","encoder"}});
    assert(response["mqtt_left"] == route && response["mqtt_right"] == "");
    assert(response["id"] == "encoder" && response["left"] == "encoder-7.left" &&
           response["right"] == "encoder-7.right");
  }
  assert(disk == before);
}
void overflowResponse() {
  const String path = "/config/airth.json";
  SignalAddress route("m/legacy");
  const SensorPublicationSettings::Route routes[] = {{"mqtt_temp",route}};
  DynamicJsonDocument tiny(32);
  tiny["val"] = "x";
  tiny["long"] = String(80, 'r');
  int period = 7;
  bool active = true, recovered = false;
  server.verb = HTTP_POST;
  server.fields = {{"interval","8"}};
  const auto before = disk;
  const unsigned count = writes;
  SensorPublicationSettings::updatePeriod(path,tiny,routes,period,1,recovered,&active);
  assert(server.status == 500 && period == 7 && disk == before && writes == count);
}
void persistBudget() {
  const String path = "/config/ens160.json";
  const String route = "m/" + String(898,'r');
  disk[path] = config({{"mqtt_aqi",route,"ens160.aqi"}},7);
  disk.erase(path+".bak");
  ENS160_Model d;
  const std::vector<Field> fields = {{"mqtt_aqi",route,"ens160.aqi"},
      {"mqtt_eco2","","ens160.eco2"},{"mqtt_tvoc","","ens160.tvoc"}};
  read(d,7,fields);
  const auto before = disk;
  const unsigned count = writes;
  request(d,HTTP_POST,{{"interval","8"}},500);
  assert(disk == before && writes == count);
  read(d,7,fields);
}
int main() {
  installPages();
  auto savedPages = disk;
  environmental([]{return AIR_THModel();}, "airth",
    {{"mqtt_temp","m/legacy/temp","airth.temp"},{"mqtt_hum","llegacy.hum","airth.hum"}},
    {{"mqtt_temp","","airth.temp"},{"mqtt_hum","","airth.hum"}}, 5);
  environmental([]{return Bmp180Model();}, "bmp180-77",
    {{"mqtt_temp","m/legacy/temp","bmp180-77.temp"},{"mqtt_pre","epeer:pre","bmp180-77.pre"}},
    {{"mqtt_temp","","bmp180-77.temp"},{"mqtt_pre","","bmp180-77.pre"}}, 3, "/bmp180.json");
  environmental([]{return DHTModel(6,22);}, "dht-6",
    {{"mqtt_temp","m/legacy/temp","dht-6.temp"},{"mqtt_hum","n/legacy/hum","dht-6.hum"}},
    {{"mqtt_temp","","dht-6.temp"},{"mqtt_hum","","dht-6.hum"}}, 3, "/dht.json");
  environmental([]{return ENS160_Model();}, "ens160",
    {{"mqtt_aqi","m/legacy/aqi","ens160.aqi"},{"mqtt_eco2","llegacy.co2","ens160.eco2"},{"mqtt_tvoc","","ens160.tvoc"}},
    {{"mqtt_aqi","","ens160.aqi"},{"mqtt_eco2","","ens160.eco2"},{"mqtt_tvoc","","ens160.tvoc"}}, 5);
  encoder();
  distance();
  disk["/config/encoder-7.json"] = R"({"mqtt_left":"m/encoder/left","mqtt_right":"m/custom/right"})";
  EncoderMY oldEncoder({7,8,"Encoder"},0);
  request(oldEncoder, HTTP_GET, {});
  assert(response["mqtt_left"] == "" && response["mqtt_right"] == "m/custom/right");
  values(oldEncoder, {{"mqtt_left","","encoder-7.left"},{"mqtt_right","m/custom/right","encoder-7.right"}}, "in.didgi");
  disk["/config/bmp180-77.json"] = R"({"mqtt_temp":"/home/bmp180-77/temp","mqtt_pre":"m/custom/pre","interval":7})";
  Bmp180Model oldPressure;
  const std::vector<Field> pressureFields = {{"mqtt_temp","","bmp180-77.temp"},{"mqtt_pre","m/custom/pre","bmp180-77.pre"}};
  read(oldPressure, 7, pressureFields);
  values(oldPressure, pressureFields, "in.analog");
  request(oldPressure, HTTP_POST, {{"interval","8"}});
  Bmp180Model pressureReload;
  read(pressureReload, 8, pressureFields);
  longPeriod([]{return AIR_THModel();},"airth",
    {{"mqtt_temp","","airth.temp"},{"mqtt_hum","","airth.hum"}},850);
  longPeriod([]{return Bmp180Model();},"bmp180-77",
    {{"mqtt_temp","","bmp180-77.temp"},{"mqtt_pre","","bmp180-77.pre"}},850);
  longPeriod([]{return DHTModel(6,22);},"dht-6",
    {{"mqtt_temp","","dht-6.temp"},{"mqtt_hum","","dht-6.hum"}},850);
  longPeriod([]{return ENS160_Model();},"ens160",
    {{"mqtt_aqi","","ens160.aqi"},{"mqtt_eco2","","ens160.eco2"},{"mqtt_tvoc","","ens160.tvoc"}},800);
  longPeriod([]{return VL53L0X_Model();},"vl53l0x",{{"addr","","vl53l0x"}},880);
  longEncoder();
  overflowResponse();
  persistBudget();
  for (const auto& url : {"airth","bmp180-77","dht-6","ens160","encoder-7","vl53l0x"}) {
    const String path = String("/pages/") + url + ".json";
    if (!disk.count(path)) std::cerr << "Missing page: " << path << "\n";
    assert(disk.count(path));
    DynamicJsonDocument page(4096);
    assert(!deserializeJson(page,disk[path]));
    assert(page["url"] == String("/") + url);
    assert(!disk.count(path + ".tmp") && !disk.count(path + ".bak"));
  }
  std::cout << "PASS: six sensor modules, legacy/packed/routes/partial/no-op/GET/409/atomic/interval/pages\n";
}
'''

def program():
    source = host.split('#include "storage_status.h"')[0]
    source += '#include <algorithm>\n'
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += fixture
    source += part(base / 'define.h', '#ifndef sensor_test', '#ifndef add_log')
    source += (module / 'sensor_publication_settings.h').read_text().replace('#pragma once', '')
    files = [
        ('encoderMy.h', 'void EncoderMY_Model_init()'),
        ('AIR_TH.h', 'void AIR_TH_Model_init()'),
        ('bmp180.h', 'void Bmp180Model_init()'),
        ('dht.h', 'void DHTModel_init()'),
        ('ENS160.h', 'void ENS160_Model_init()'),
        ('vl53l0x.h', 'void VL53L0X_init()'),
    ]
    for name, stop in files:
        text = (module / name).read_text().split(stop)[0]
        text = text.replace('#include "sensor_publication_settings.h"', '').replace('#include <VL53L0X.h>', '')
        for value in ('conf.pinA','prewVal','pin','temp','hum','aqi','eco2','tvoc'):
            text = text.replace(f'String({value})', f'std::to_string({value})')
        source += text + '\n'
    source += 'void installPages() {\n'
    for name in ('encoder','AIR_TH','bmp180','dht','ENS160','vl53l'):
        raw = (pages / (name + '.json')).read_text()
        page = json.loads(raw)
        assert not any(f['type'] == 'addr_out' or f['name'].startswith('mqtt_') for f in page['data'])
        assert (page.get('submit') is False) == (name == 'encoder')
        assert any(f['name'] == 'interval' for f in page['data']) == (name != 'encoder')
        source += f'disk["/pages_base/{name}.json"] = R"JSON({raw})JSON";\n'
    return source + '}\n' + checks

if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++','-std=c++11','-I',base,'-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x','c++','-','-o',binary], input=program(), text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
