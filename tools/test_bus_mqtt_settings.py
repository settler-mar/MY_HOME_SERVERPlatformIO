"""Загрузка префиксов RS-485 до подписки на команды."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from test_resender_dispatch import ROOT, part, HOST

module = ROOT / 'src/module'
bus = module / 'my_485.h'
code = HOST.split('void addAddrArhive')[0] + f'#include "{ROOT / "src/base/mqtt_topics.h"}"\n' + r'''
#define MY_485_NT18B07
#define MQTT_CLIENT
enum {RS485_DEVICE_AIR_CONTROL, RS485_DEVICE_CURTAIN, RS485_DEVICE_NT18B07,
      RS485_DEVICE_NT38D01, RS485_DEVICE_RELAY, MAX_CONFIG_DEVICES=16,
      TEMPERATURE_POLL_INTERVAL_MIN_SECONDS=1, TEMPERATURE_POLL_INTERVAL_MAX_SECONDS=60};
struct RS485Device {
  RS485Device *next = nullptr;
  String mqtt_prefix;
  byte device_type, relay_channel_count = 2, temperature_channel_count = 1, temperature_enabled_mask = 1;
  bool curtain_inverted = false, kws303l = false;
  int temperature_corrections[8], temperature_baudrate, temperature_poll_interval_ms, relay_poll_interval_ms;
};
int device_count = 0;
RS485Device *devices = nullptr;
std::vector<String> subscriptions;
void mqttRequestTopics() {}
struct Probe { bool subscribe(const String &s){ subscriptions.push_back("m"+s);return true;}
  bool unsubscribe(const String&){assert(false);return false;} };
void publishCurtainDiscovery(RS485Device *dev) { assert(dev->mqtt_prefix == "shade" && dev->curtain_inverted); }
void publishNT18B07Discovery(RS485Device*) {}
void publishAirControlDiscovery(RS485Device*) {}
void to_debug(int, const char*, String) {}
bool otherBusOwner(byte) { return false; }
RS485Device *findDevice(byte) { return nullptr; }
RS485Device *createDevice(byte, byte type, String) {
  auto *d = new RS485Device;
  d->device_type = type;
  d->mqtt_prefix = "automatic";
  return d;
}
'''
code += part(bus, '#ifdef MQTT_CLIENT\nvoid MY_485_Model::collectMqtt', 'void MY_485_Model::registerDevice')
code += part(bus, 'void MY_485_Model::registerDevice', 'void MY_485_Model::removeDevice')
code += part(bus, 'RS485Device* MY_485_Model::addDevice', 'RS485Device *MY_485_Model::createDevice')
code += 'bool load(JsonDocument &root) {\n'
code += part(bus,'  if (root.containsKey("devices"))', 'bool MY_485_Model::save()')
code += r'''
int main() {
  DynamicJsonDocument doc(2048);
  assert(!deserializeJson(doc, R"({"devices":[
    {"address":2,"device_type":4,"name":"relay","mqtt_prefix":"old","channel_count":8},
    {"address":3,"device_type":1,"name":"curtain","mqtt_prefix":"shade","curtain_inverted":true},
    {"address":4,"device_type":4,"name":"default"}]})"));
  assert(load(doc) && subscriptions.empty());
  MqttTopicSet topics; Probe probe; collectMqtt(topics);
  while(topics.syncStep(probe)!=MqttTopicSet::Sync::Complete){}
  assert(subscriptions.size() == 12);
  for (int i=0; i<8; i++) assert(subscriptions[i] == "mold/output/"+String(i+1));
  assert(subscriptions[8]=="mshade/set" && subscriptions[9]=="mshade/set_position");
  assert(subscriptions[10]=="mautomatic/output/1" && subscriptions[11]=="mautomatic/output/2");
  while (devices) { auto *d=devices; devices=d->next; delete d; }
}
'''
code = code.replace('MY_485_Model::','')
with TemporaryDirectory() as tmp:
    binary = Path(tmp) / 'bus'
    subprocess.run(['g++','-std=c++11','-I', ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                    '-x','c++','-','-o',binary], input=code, text=True, check=True)
    subprocess.run([binary], cwd=tmp, check=True)
