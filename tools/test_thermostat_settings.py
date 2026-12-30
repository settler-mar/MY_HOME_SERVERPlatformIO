"""Проверка формы термостата и сохранения настроек в памяти."""
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_settings_storage import ROOT, base, fixture, host, part

module = ROOT / 'src/module/termostat.h'
page = (ROOT / 'data/pages_base/termost.json').read_text()
support = r'''
void to_debug(int, const char*, String) {}
#define MIN_INTERVAL 1
#define T_PERIOD 10
#ifdef MQTT_CLIENT
#include "mqtt_topics.h"
#endif
struct BaseModule { String name, url;
#ifdef MQTT_CLIENT
virtual void collectMqtt(MqttTopicSet &) {}
#endif
};
std::vector<int> commands;
std::vector<String> events;
struct Config { bool mqtt_enabled = true; } config;
void trySendSocket(String code, String value, bool) {
  assert(code == "TERMOSTAT-0.relay");
  events.push_back(value);
}
void pub_value_t(String, unsigned int val) { commands.push_back(val); }
unsigned requests;
void mqttRequestTopics() { requests++; }
'''
checks = r'''
void checkTopics(TERMOSTATModel &d, std::vector<String> expected) {
#ifdef MQTT_CLIENT
  MqttTopicSet topics; d.collectMqtt(topics);
  struct Broker { std::vector<String> filters; bool subscribe(const String &s){ filters.push_back(s);return true; }
    bool unsubscribe(const String &){assert(false);return false;} } broker;
  while(topics.syncStep(broker)!=MqttTopicSet::Sync::Complete){}
  assert(broker.filters==expected);
#else
  (void)d; (void)expected;
#endif
}
int main() {
  const String path = "/config/TERMOSTAT-0.json";
  const String pagePath = "/pages/TERMOSTAT-0.json";
  disk["/pages_base/termost.json"] = R"PAGE(%s)PAGE";
  DynamicJsonDocument response(4096);
  auto run = [&](TERMOSTATModel& d, int status) {
    server.status = 0;
    assert(d.config_http("/TERMOSTAT-0") && server.status == status);
    assert(!deserializeJson(response, server.body));
  };
  for (bool damaged : {false,true}) {
    if (damaged) {
      disk[path] = "!";
      disk[path+".bak"] = "{";
    }
    unsigned registered = requests;
    TERMOSTATModel inactive(0);
    unsigned count = writes;
    commands.clear();
    server.verb = HTTP_POST;
    server.fields = {{"ports_revision","1"},{"temp_mqtt","lsensor"},{"z_mqtt",""},
      {"out_relay_mqtt","lrelay"},{"type","0"},{"temp_z","22.5"},{"out_d","1"},{"interval_","1"}};
    failOpen = true;
    run(inactive,500);
    failOpen = false;
    inactive.dataIn("m/temp/in","5");
    inactive.dataIn("m/temp/set","20");
    inactive.dataIn("lTERMOSTAT-0.temp_v","7");
    inactive.dataIn("lTERMOSTAT-0.temp_z","24");
    clockUs += 21000000;
    inactive.loop();
    assert(commands.empty() && requests == registered && writes == count);
    run(inactive,200);
    inactive.loop();
    assert(commands.empty() && requests == registered + 1);
    checkTopics(inactive,{});
    inactive.dataIn("lsensor","5");
    assert(commands == std::vector<int>({255}));
    disk.erase(path);
    disk.erase(path+".bak");
    server.verb = HTTP_GET;
    server.fields.clear();
  }
  for (String invalid : {"[]","{}","{\"unknown\":1}"}) {
    disk[path] = invalid;
    disk[path+".bak"] = invalid;
    unsigned registered = requests;
    TERMOSTATModel inactive(0);
    commands.clear();
    inactive.dataIn("lTERMOSTAT-0.temp_v","0");
    assert(commands.empty() && requests == registered);
    String backup = "{\"temp_z\":19,\"type\":1}";
    disk[path+".bak"] = backup;
    TERMOSTATModel restored(0);
    run(restored,200);
    assert(response["temp_z"] == 19 && response["type"] == 0 && requests == registered + 1);
    checkTopics(restored,{});
    restored.dataIn("lTERMOSTAT-0.temp_z","21");
    assert(disk[path+".bak"] == backup && disk[path] != invalid);
    disk.erase(path+".bak");
  }
  for (String value : {"0","1","22.5"}) {
    disk[path] = "{\"temp_z\":" + value + ",\"type\":" + value + ",\"temp_mqtt\":\"m/room/thermostat/in\",\"z_mqtt\":\"m/room/thermostat/set\",\"out_relay_mqtt\":\"m/room/thermostat/relay\"}";
    unsigned registered = requests;
    TERMOSTATModel d(0);
    assert(requests == registered + 1);
    checkTopics(d,{"/room/thermostat/in","/room/thermostat/set"});
    run(d,200);
    assert(response["type"] == 0 && response["temp_z"] == std::stod(value));
    response.clear();
    d.val(response);
    assert(response[0]["val"] == 0);
#ifdef MQTT_CLIENT
    assert(response[0]["mqtt"] == "m/room/thermostat/relay");
    config.mqtt_enabled = false;
    response.clear();
    d.val(response);
    config.mqtt_enabled = true;
#endif
    assert(!response[0].containsKey("mqtt"));
    assert(!deserializeJson(response,disk.at(pagePath)));
    assert(response["ports"] == true && response["data"].size() == 8);
    unsigned count = writes;
    commands.clear();
    clockUs = 21000000;
    d.loop();
    d.dataIn("m/room/thermostat/in","nan");
    assert(commands.empty());
    d.dataIn("m/room/thermostat/in","-10");
    d.dataIn("m/room/thermostat/in","50");
    assert(commands == std::vector<int>({255,0}) && writes == count);
  }
  TERMOSTATModel d(0);
  server.verb = HTTP_POST;
  server.fields = {{"ports_revision","1"},{"temp_mqtt","lsensor"},{"z_mqtt",""},
    {"out_relay_mqtt","lrelay"},{"type","1"},{"temp_z","22.5"},{"out_d","1"},{"interval_","1"}};
  auto fields = server.fields;
  auto original = disk;
  server.fields[0].second = "0";
  run(d,409);
  server.fields = fields;
  server.fields.push_back({"type","1"});
  run(d,400);
  for (auto invalid : std::vector<std::pair<int,String>>{{1,""},{1,"lsomething\n"},{1,"x"},
       {2,"lsensor"},{3,"lsensor"},{3,"lTERMOSTAT-0.relay"},{1,"lTERMOSTAT-0.relay"},{4,"2"},{5,"nan"},{5,"1x"},{6,"-1"},{7,"0"},{7,"1.5"},{7,"99999999999"}}) {
    server.fields = fields;
    server.fields[invalid.first].second = invalid.second;
    run(d,400);
  }
  server.fields = fields;
  full = true;
  run(d,500);
  full = false;
  assert(original == disk);
  server.verb = HTTP_GET;
  run(d,200);
  assert(response["type"] == 0 && response["ports_revision"] == 1);
  server.verb = HTTP_POST;
  run(d,200);
  assert(response["type"] == 1 && response["ports_revision"] == 2);
  run(d,409);
  server.fields[0].second = "2";
  unsigned count = writes, registered = requests;
  run(d,200);
  assert(response["ports_revision"] == 2 && writes == count && requests == registered);
  TERMOSTATModel next(0);
  server.verb = HTTP_GET;
  server.fields.clear();
  run(next,200);
  assert(response["type"] == 1 && response["temp_z"] == 22.5 && response["interval_"] == 1);
  commands.clear();
  events.clear();
  response.clear();
  next.val(response);
  assert(!response[0].containsKey("mqtt"));
  next.dataIn("lsensor","24");
  next.dataIn("lsensor","22");
  next.dataIn("lsensor","0");
  clockUs += 1000000;
  next.loop();
  next.loop();
  assert(commands == std::vector<int>({255,255,0,0}));
  assert(events == std::vector<String>({"255","0"}));
  server.verb = HTTP_POST;
  server.fields = fields;
  server.fields[0].second = "2";
  server.fields[2].second = "lset";
  server.fields.erase(server.fields.begin()+5);
  run(next,200);
  assert(response["temp_z"] == 22.5);
  auto backup = disk[path+".bak"];
  disk[path] = "!";
  TERMOSTATModel recovered(0);
  server.fields = fields;
  server.fields[0].second = "2";
  run(recovered,200);
  assert(disk[path+".bak"] == backup);
  count = writes;
  recovered.dataIn("lTERMOSTAT-0.temp_z","21");
  assert(writes == count+1);
  recovered.dataIn("lTERMOSTAT-0.temp_z","21");
  assert(writes == count+1);
  std::cout << "Проверки термостата прошли. Размер JSON в памяти ПК ";
  deserializeJson(response,disk.at(pagePath));
  std::cout << response.memoryUsage() << " байт\n";
}
''' % page

if __name__ == '__main__':
    data = json.loads(page)
    assert data['ports'] and 'data' in data
    source = host.split('#include "storage_status.h"')[0]
    source = source.replace('int(disk[path][pos++])', 'uint8_t(disk[path][pos++])')
    source = source.replace('using String = std::string;', '''struct String : std::string {
      using std::string::string; using std::string::operator=;
      String(const std::string &s):std::string(s){}
      bool reserve(size_t n){std::string::reserve(n);return true;}
      bool concat(const char *p,size_t n){append(p,n);return true;}
    };''')
    source += part(base / 'config_f.h', 'inline bool loadJsonFile', '\n#endif')
    source += part(base / 'define.h', '#ifndef loadStr', '#ifndef loadIntMin')
    source += part(base / 'define.h', '#ifndef varToDict', '#ifndef varToDictArr')
    source += fixture.split('struct WS_DIDGI')[0] + support
    source += part(base / 'local_tasks.h', 'void ModelSendSocket(', 'bool initialSocketCodeSeen')
    source += part(module, 'class TERMOSTATModel', 'void TERMOSTATModel_init(')
    source = source.replace('String(relay)', 'std::to_string(relay)').replace('.substring(', '.substr(')
    source = source.replace('String(pin)', 'std::to_string(pin)').replace('String(ports_revision)', 'std::to_string(ports_revision)')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        for flags in ([], ['-DMQTT_CLIENT']):
            subprocess.run(['g++', '-std=c++11', *flags, '-I', base, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=source + checks, text=True, check=True)
            subprocess.run([binary], cwd=tmp, check=True)
