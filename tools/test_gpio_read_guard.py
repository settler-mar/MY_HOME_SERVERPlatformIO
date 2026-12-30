"""Проверка чтения и записи формы GPIO на ПК."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
HOST = r"""
#include <ArduinoJson.h>
#include <cassert>
#include <string>
#include <vector>

struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  String(const std::string &s):std::string(s){}
  String(int i):std::string(std::to_string(i)){}
  bool reserve(size_t n){std::string::reserve(n);return true;}
  bool concat(const char *p,size_t n){append(p,n);return true;}
};
#include "mqtt_topics.h"
struct Probe {
  std::vector<String> topics;
  bool subscribe(const String &t){topics.push_back(t);return true;}
  bool unsubscribe(const String &){assert(false);return false;}
};
unsigned topicRequests = 0;
void mqttRequestTopics(){++topicRequests;}
using word = uint16_t;
int StringToInt(String value) { return std::stoi(value); }

enum Method { HTTP_GET, HTTP_POST, HTTP_PUT };
struct {
  Method verb = HTTP_GET;
  std::vector<std::pair<String, String>> fields;
  String body;
  int status = 0;
  Method method() { return verb; }
  int args() { return fields.size(); }
  String argName(int i) { return fields.at(i).first; }
  String arg(int i) { return fields.at(i).second; }
  String arg(String key) {
    for (auto &field : fields) if (field.first == key) return field.second;
    return "";
  }
  bool hasArg(String key) {
    for (auto &field : fields) if (field.first == key) return true;
    return false;
  }
  void send(int code, String, String value) { status = code; body = value; }
} server;

struct GPIO_EXP_Model {
  String url = "gpio", name = "GPIO", saved_mqtt;
  SignalAddress mqtt = "/didgital/gpio";
  word role = 12, invert = 1, mode = 2, last_satate = 0;
  int pin_cnt = 4, saves = 0;
  void save() { ++saves; saved_mqtt = mqtt.text(); }
  COLLECTOR
  bool config_http(String);
  String valStr();
};
"""
CASES = r"""
int main() {
  GPIO_EXP_Model gpio;
  auto read = [&]() {
    assert(gpio.config_http("/gpio"));
    assert(server.status == 200);
    assert(gpio.role == 12 && gpio.invert == 1 && gpio.mode == 2);
    assert(gpio.mqtt == "/didgital/gpio" && !gpio.saves && !topicRequests);
    DynamicJsonDocument json(1024);
    assert(!deserializeJson(json, server.body));
    assert(json["id"] == "gpio" && !json.containsKey("msg") && !json.containsKey("mqtt"));
    assert(json["role"][0] == 4 && json["role"][1] == 8);
  };
  read();
  server.fields = {{"id","gpio"}};
  read();
  server.fields = {{"id","gpio"},{"role[]","1"},{"role[]","2"},{"mqtt","new"}};
  read();
  server.verb = HTTP_PUT;
  read();
  server.verb = HTTP_POST;
  assert(!gpio.config_http("/other") && !topicRequests);
  server.fields = {};
  read();
  for (auto fields : std::vector<std::vector<std::pair<String, String>>>{
    {{"mqtt","mnew"}}, {{"mqtt","mnew"},{"id","gpio"},{"role[]","1"}},
    {{"id","gpio"},{"mqtt","/didgital/gpio"},{"mqtt","/didgital/gpio"}},
    {{"id","gpio"},{"mqtt[]","/didgital/gpio"}}}) {
    server.fields = fields;
    assert(gpio.config_http("/gpio") && server.status == 400);
    assert(gpio.role == 12 && gpio.invert == 1 && gpio.mode == 2);
    assert(gpio.mqtt == "/didgital/gpio" && !gpio.saves && !topicRequests);
  }
  server.fields = {{"id","gpio"},{"role[]","1"},{"role[]","2"},{"mqtt","/didgital/gpio"}};
  assert(gpio.config_http("/gpio"));
  assert(server.status == 200);
  assert(gpio.role == 3 && !gpio.invert && !gpio.mode && gpio.mqtt == "/didgital/gpio");
  assert(gpio.saves == 1 && topicRequests == 1 && gpio.saved_mqtt == "/didgital/gpio");
  auto metadata = [&](const String& route, bool known) {
    DynamicJsonDocument json(2048);
    assert(!deserializeJson(json, gpio.valStr()));
    assert(json["data"].size() == 4);
    for (int i = 0; i < 4; ++i) {
      JsonObject port = json["data"][i].as<JsonObject>();
      assert(port["code"] == "gpio." + String(i));
      assert(port["type"] == (i < 2 ? "in.didgi" : "out.didgi") && port["val"] == "0");
      if (known) assert(port["mqtt"] == route + "/" + String(i));
      else assert(!port.containsKey("mqtt"));
    }
  };
  metadata("/didgital/gpio", false);
  assert(gpio.mqtt == gpio.saved_mqtt);
  // Non-MQTT legacy text is not a subscriber; valid prefix produces an exact filter.
  { MqttTopicSet set; Probe broker; gpio.collectMqtt(set);
    while(set.syncStep(broker)!=MqttTopicSet::Sync::Complete){} assert(broker.topics.empty()); }
  gpio.mqtt = "mnew"; // Simulate an existing valid stored transport.
  server.fields.pop_back();
  assert(gpio.config_http("/gpio"));
  assert(server.status == 200 && gpio.saves == 2 && topicRequests == 2 && gpio.mqtt == "mnew");
  MqttTopicSet set; Probe broker; gpio.collectMqtt(set);
  while(set.syncStep(broker)!=MqttTopicSet::Sync::Complete){}
  assert((broker.topics==std::vector<String>{"new/#"}));
  assert(server.body.find("Data updated.") != String::npos);
  metadata("mnew", true);
  for (const char* route : {"lcustom", "n/custom", "ehost:path"}) {
    gpio.mqtt = route;
    metadata(route, true);
  }
  gpio.mqtt.clear();
  metadata("", false);
}
"""

if __name__ == "__main__":
    source = (ROOT / "src/module/gpio_exp.h").read_text()
    collector = source[source.index("  void collectMqtt(MqttTopicSet &out)"):source.index("#endif", source.index("  void collectMqtt(MqttTopicSet &out)"))].replace(" override", "")
    start = source.index("bool GPIO_EXP_Model::config_http(")
    end = source.index("void GPIO_EXP_Model::loop()", start)
    val_start = source.index("String GPIO_EXP_Model::valStr()")
    val_end = source.index("/*void GPIO_EXP_Model::val(", val_start)
    include = ROOT / ".pio/libdeps/kc868_a2_curtain_master/ArduinoJson/src"
    with TemporaryDirectory() as folder:
        binary = Path(folder) / "gpio"
        subprocess.run(["g++", "-std=c++11", "-I", include, "-I", ROOT / "src/base", "-x", "c++", "-", "-o", binary],
                       text=True, input=HOST.replace("COLLECTOR", collector) + source[start:end] + source[val_start:val_end] + CASES, check=True)
        subprocess.run([binary], cwd=folder, check=True)
