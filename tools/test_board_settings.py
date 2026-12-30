"""Проверка MQTT и Wi-Fi на диске в памяти. Контроллер и брокер не нужны."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_settings_storage import base, fixture
from test_resender_dispatch import ROOT, part
from test_storage import host

file_methods = r'''
  size_t println() { return write((const uint8_t*)"\r\n", 2); }
'''

board = r'''
struct Config {
  bool mqtt_enabled = true;
  uint32_t mqtt_revision = 0;
  String mqtt_server, mqtt_user, mqtt_pass;
  SignalAddress mqtt_topic_on_connect;
} config;
bool mqttReconnect = false, debug_mode = false;
int wifi_cnt = 0;
struct Network { String ssid, password; } wifi_cfg[WIFI_CONFIG_MAX];
void to_debug(int, const char*, String) {}
'''

checks = r'''
void mqttTest() {
  String saved, decoded;
  const String external = R"({"mqtt_topic_on_connect":"lgpio.0"})";
  assert(SignalStore::encode(external, saved) && saved.find("[-702,") != String::npos);
  assert(SignalStore::decode(saved, decoded) && external == decoded);
  const String old = R"({"mqtt_topic_on_connect":[-701,1946157063]})";
  assert(SignalStore::decode(old, decoded) && external == decoded);
  const String path = "/config/mqtt.json";
  disk[path] = R"({"mqtt_server":"old","mqtt_user":"user","mqtt_pass":"example","mqtt_topic_on_connect":"topic"})";
  config.mqtt_enabled = false;
  loadConfigMQTT();
  assert(config.mqtt_enabled && !config.mqtt_revision && config.mqtt_server == "old");
  server.fields = {{"mqtt_enabled","0"},{"mqtt_revision","0"}};
  assert(updateMqttSettings() == 400);
  server.verb = HTTP_POST;
  assert(updateMqttSettings() == 200);
  assert(!config.mqtt_enabled && config.mqtt_revision == 1 && !mqttReconnect);
  config = Config();
  loadConfigMQTT();
  DynamicJsonDocument data(1024);
  mqttSettings(data);
  assert(data["mqtt_enabled"] == 0 && data["mqtt_revision"] == 1);
  assert(data["mqtt_user"] == "user" && data["mqtt_pass"] == "example");
  assert(data["mqtt_topic_on_connect"] == "topic" && data["mqtt_server"] == "old");
  unsigned count = writes;
  assert(updateMqttSettings() == 409);
  server.fields = {{"mqtt_enabled","0"},{"mqtt_revision","1"}};
  assert(updateMqttSettings() == 200);
  server.fields.push_back({"mqtt_enabled","1"});
  assert(updateMqttSettings() == 400);
  server.fields = {{"mqtt_enabled","2"},{"mqtt_revision","1"}};
  assert(updateMqttSettings() == 400);
  server.fields = {{"mqtt_enabled","1"}};
  assert(updateMqttSettings() == 409);
  assert(writes == count && !config.mqtt_enabled);
  server.fields = {{"mqtt_server","new"},{"mqtt_revision","1"}};
  auto before = disk.at(path);
  for (int failure : {1,2}) {
    failRename = renames + failure;
    assert(updateMqttSettings() == 500);
    assert(disk.at(path) == before && config.mqtt_server == "old" && !mqttReconnect);
  }
  assert(updateMqttSettings() == 200 && mqttReconnect && !config.mqtt_enabled);
  assert(config.mqtt_revision == 2 && config.mqtt_server == "new");
  server.fields = {{"mqtt_enabled","1"},{"mqtt_revision","2"}};
  assert(updateMqttSettings() == 200);
  config = Config();
  loadConfigMQTT();
  assert(config.mqtt_enabled && config.mqtt_revision == 3);
  disk[path] = "!";
  loadConfigMQTT();
  assert(mqttRecovered && !config.mqtt_enabled && config.mqtt_revision == 2);
  auto backup = disk.at(path + ".bak");
  assert(updateMqttSettings() == 200 && !mqttRecovered);
  assert(disk.at(path + ".bak") == backup);
  std::cout << "MQTT passed" << std::endl;
}

void wifiTest() {
  server.verb = HTTP_GET;
  server.fields = {{"network","one"},{"network_pass","example"}};
  unsigned initial = writes;
  assert(saveConfigWiFi() == 400 && writes == initial);
  server.verb = HTTP_POST;
  assert(saveConfigWiFi() == 200);
  auto before = disk.at(wifiPath);
  unsigned count = writes;
  assert(saveConfigWiFi() == 200 && writes == count);
  server.fields.push_back({"network","two"});
  assert(saveConfigWiFi() == 400 && writes == count);
  server.fields = {{"network",""},{"network_pass","example"}};
  assert(saveConfigWiFi() == 400 && writes == count);
  server.fields = {{"network",""},{"network_pass",""}};
  assert(saveConfigWiFi() == 400 && writes == count);
  server.fields = {{"network","one"},{"network_pass","example"},{"network",""},{"network_pass",""}};
  assert(saveConfigWiFi() == 200 && writes == count && wifi_cnt == 1);
  server.fields = {{"network[]",String(33,'A')},{"network_pass[]",""}};
  assert(saveConfigWiFi() == 400 && writes == count);
  server.fields = {{"network[]","two"},{"network[]",String(32,'A')},
                   {"network_pass[]",""},{"network_pass[]",String(64,'B')}};
  for (int failure : {1,2}) {
    failRename = renames + failure;
    assert(saveConfigWiFi() == 500);
    assert(disk.at(wifiPath) == before && wifi_cnt == 1 && wifi_cfg[0].ssid == "one");
  }
  full = true;
  assert(saveConfigWiFi() == 500 && disk.at(wifiPath) == before);
  full = false;
  assert(saveConfigWiFi() == 200 && disk.at(wifiBackup) == before);
  wifi_cfg[0] = wifi_cfg[1] = Network();
  loadConfigWIFI();
  assert(wifi_cnt == 2 && wifi_cfg[0].ssid == "two" && wifi_cfg[0].password.empty());
  assert(wifi_cfg[1].ssid == String(32,'A') && wifi_cfg[1].password == String(64,'B'));
  disk.erase(wifiPath);
  loadConfigWIFI();
  assert(wifiRecovered && wifi_cnt == 1 && wifi_cfg[0].ssid == "one");
  disk[wifiPath] = R"({"ssid":"partial","password":""})" "\n" R"({"ssid":"broken")";
  loadConfigWIFI();
  assert(wifiRecovered && wifi_cnt == 1 && wifi_cfg[0].ssid == "one");
  assert(wifi_cfg[0].password == "example" && !debug_mode);
  failRename = renames + 1;
  assert(saveConfigWiFi() == 500 && disk.at(wifiBackup) == before && wifiRecovered);
  loadConfigWIFI();
  assert(wifiRecovered && wifi_cnt == 1 && wifi_cfg[0].ssid == "one");
  assert(saveConfigWiFi() == 200 && !wifiRecovered && disk.at(wifiBackup) == before);
  loadConfigWIFI();
  assert(!wifiRecovered && wifi_cnt == 2 && wifi_cfg[0].ssid == "two");
  server.fields = {{"network","three"},{"network_pass",""}};
  failRename = renames + 2;
  assert(saveConfigWiFi() == 500);
  loadConfigWIFI();
  assert(!wifiRecovered && wifi_cnt == 2 && wifi_cfg[0].ssid == "two");
  std::cout << "Wi-Fi passed" << std::endl;
}
int main() { mqttTest(); wifiTest(); }
'''

if __name__ == '__main__':
    config = base / 'config_f.h'
    source = host.split('#include "storage_status.h"')[0]
    source = source.replace('  void flush()', file_methods + '  void flush()')
    source += fixture.split('struct WS_DIDGI')[0]
    source += part(base / 'WiFiMultiMY.h', '#ifndef WIFI_CONFIG_MAX', 'Config_wifi wifi_cfg')
    source += board + part(base / 'convert.h', 'String clearString', 'IPAddress StringToIp')
    for start in ['inline bool loadJsonFile', 'static bool wifiRecovered',
                  'static bool mqttRecovered', 'void applyMqttSettings', 'bool readWiFi']:
        source += part(config, start, '\n#endif')
    for key in ['config.mqtt_revision', 'WIFI_CONFIG_MAX']:
        source = source.replace(f'String({key})', f'std::to_string({key})')
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / 'test'
        subprocess.run(['g++', '-std=c++11', '-I', base, '-I',
                        ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', binary], input=source + checks, text=True, check=True)
        subprocess.run([binary], cwd=tmp, check=True)
