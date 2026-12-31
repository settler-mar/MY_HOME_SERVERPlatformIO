#!/usr/bin/env python3
"""Host test of the actual Custom Modbus MQTT token and command handlers."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
s = (root / "src/module/my_485/custom_addresses.h").read_text()
helpers = s[s.index("namespace {"):s.index("void MY_485_Model::customRuntimePublish")]
handlers = s[s.index("bool MY_485_Model::customRuntimeDataIn"):s.index("bool MY_485_Model::customRuntimeSocketValues")]
stub = r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#define ESP32
#define MQTT_CLIENT
#define LOCAL_ADDRESS_ID
struct String {
  std::string s;
  String() {}
  String(const char* v): s(v) {}
  String(const std::string& v): s(v) {}
  String(unsigned n): s(std::to_string(n)) {}
  size_t length() const { return s.size(); }
  char operator[](size_t i) const { return s[i]; }
  const char* c_str() const { return s.c_str(); }
  bool startsWith(const String& p) const { return s.rfind(p.s,0)==0; }
  String substring(size_t i) const { return s.substr(i); }
  void trim() {}
  friend String operator+(const String& a,const String& b) { return a.s+b.s; }
  friend bool operator==(const String& a,const String& b) { return a.s==b.s; }
  friend bool operator!=(const String& a,const String& b) { return !(a==b); }
};
namespace LocalAddress { struct { uint8_t names[16] = {7}; } busSlots; }
namespace ModbusMap { enum class PollMode: uint8_t { EveryCycle=1, Every20Cycles=4, Every60Cycles=5 }; }
struct CustomModbusRuntime {
  struct P { uint8_t channel; };
  struct Map { uint8_t count=1; P params[1]={{1}}; };
  struct Device { uint8_t address=10,slot=0; Map* map; bool writeEnabled=true,mqttWriteEnabled=false; Device* next=nullptr; };
  Map map; Device dev; Device* devices=&dev;
  CustomModbusRuntime() { dev.map=&map; }
};
struct MqttTopicSet { std::vector<String> topics; void addRaw(String s) { topics.push_back(s); } };
struct { bool mqtt_enabled=true; } config;
bool mqtt_connect=true;
uint32_t session=1, seed=100;
uint32_t mqttCurrentSessionGeneration(){return session;}
uint32_t esp_random(){return ++seed;}
String getChipId(){return "test";}
String lastToken;
void pub_value_retained(String topic,String value) {
  assert(topic=="mmy_home/test/rs485/write_token"); lastToken=value;
}
struct MY_485_Model {
  uint32_t bus_revision=1,custom_mqtt_generation=0,custom_mqtt_revision=0;
  uint64_t custom_mqtt_token=0;
  CustomModbusRuntime custom_runtime;
  unsigned attempts=0,accepted=0;
  bool accept=true;
  bool customWrite(uint8_t address,uint8_t channel,double input,bool mqtt=false){
    assert(address==10 && channel==1 && std::isfinite(input));
    if(mqtt) assert(custom_runtime.dev.mqttWriteEnabled);
    ++attempts; if(!accept) return false; ++accepted; return true;
  }
  bool customRuntimeDataIn(const String&,const String&);
  void customRuntimeMqttTick();
  void customRuntimeRevokeMqtt() {}
  void customRuntimeCollectMqtt(MqttTopicSet&);
  String customMqttWriteToken();
};
'''
checks = r'''
int main(){
  const String topic="mmy_home/test/rs485/write";
  MY_485_Model m; auto& dev=m.custom_runtime.dev;
  MqttTopicSet topics; m.customRuntimeCollectMqtt(topics);
  assert(topics.topics.empty() && m.customMqttWriteToken().length()==0);
  assert(m.customRuntimeDataIn("lmy_485.dev7.cmd1","12.5") && m.accepted==1);
  dev.mqttWriteEnabled=true; ++m.bus_revision;
  String token=m.customMqttWriteToken();
  assert(token.length()==16 && token==lastToken);
  m.customRuntimeCollectMqtt(topics);
  assert(topics.topics.size()==1 && topics.topics[0]=="my_home/test/rs485/write");
  assert(m.customRuntimeDataIn(topic,"old:7:1:3") && m.attempts==1);
  assert(m.customRuntimeDataIn(topic,token+":10:1:3") && m.attempts==1);
  assert(m.customMqttWriteToken()!=token);
  token=m.customMqttWriteToken();
  assert(m.customRuntimeDataIn(topic,token+":7:1:3.25") && m.accepted==2);
  assert(m.customRuntimeDataIn(topic,token+":7:1:3.25") && m.attempts==2);
  token=m.customMqttWriteToken(); m.accept=false;
  assert(m.customRuntimeDataIn(topic,token+":7:1:2") && m.attempts==3 && m.accepted==2);
  m.accept=true;
  assert(m.customRuntimeDataIn(topic,token+":7:1:2") && m.attempts==3);
  token=m.customMqttWriteToken(); ++session;
  assert(m.customRuntimeDataIn(topic,token+":7:1:2") && m.attempts==3);
  token=m.customMqttWriteToken(); ++m.bus_revision;
  assert(m.customRuntimeDataIn(topic,token+":7:1:2") && m.attempts==3);
  token=m.customMqttWriteToken(); mqtt_connect=false;
  assert(m.customRuntimeDataIn(topic,token+":7:1:2") && m.attempts==3);
  mqtt_connect=true; ++session; dev.mqttWriteEnabled=false; ++m.bus_revision;
  assert(m.customMqttWriteToken().length()==0 && lastToken.length()==0);
  assert(m.customRuntimeDataIn(topic,token+":7:1:2") && m.attempts==3);
  MY_485_Model reboot; assert(reboot.customMqttWriteToken().length()==0);
  std::puts("PASS MQTT: disabled boot, stable ID, local command, one subscription, rotation, queue reject, replay, reconnect, revision, revoke");
}
'''
with TemporaryDirectory() as tmp:
    source = Path(tmp) / "test.cpp"
    binary = Path(tmp) / "test"
    source.write_text(stub + helpers + handlers + checks)
    run(["g++", "-std=c++11", "-Wall", "-Wextra", "-Wno-unused-function", "-Werror", str(source), "-o", str(binary)], check=True)
    run([str(binary)], check=True)
