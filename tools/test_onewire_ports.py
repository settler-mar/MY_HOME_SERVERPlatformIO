"""Проверка коротких имён OneWire на двух шинах без оборудования."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
source = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <string>
using byte = uint8_t;
using word = uint16_t;
struct String:std::string {
  using std::string::string;
  String(const std::string &s):std::string(s){}
  explicit String(int i):std::string(std::to_string(i)){}
  explicit String(float v):std::string(std::to_string(v)){}
  bool reserve(size_t n){std::string::reserve(n);return true;}
  bool concat(const char *p,size_t n){append(p,n);return true;}
};
#include "signal_address.h"
#include "mqtt_topics.h"
#define MQTT_CLIENT
#include "address_storage.h"
#define elif else if
#define MIN_INTERVAL 2
#define T_PERIOD 10
#define pulse_perion 10
#define loadInt(v,key,r) if(r.containsKey(key))v=r[key].as<int>()
#define loadStr(v,key,r) if(r.containsKey(key))v=r[key].as<std::string>()
int StringToInt(String s){return atoi(s.c_str());}
int t_sec, commands, published, subscriptions;
void delay(int){}
struct OneWire {
  int pin;
  void reset(){}
  void select(byte*){}
  void write(byte, byte=0){++commands;}
  byte read(){return 0;}
};
struct File {
  String *s;
  size_t write(const uint8_t *p,size_t n){s->append((const char*)p,n);return n;}
  size_t println(){*s+="\r\n";return 2;}
};
struct {
  bool hasArg(String){return false;}
  String arg(String){return "";}
  String arg(int){return "";}
  int args(){return 0;}
  String argName(int){return "";}
} server;
void mqttRequestTopics(){}
struct Probe { bool subscribe(const String &s){assert(s=="test/#");++subscriptions;return true;}
  bool unsubscribe(const String&){assert(false);return false;} };
void to_debug(int,String,String){}
template<class T> void pub_value(String,T){++published;}
template<class T> void ModelSetLocalStart(String,T){++published;}
#include "ow_module_pre.h"
#include "ow_module.h"
#include "one-wire/ds18b20.h"
#include "one-wire/ds2408.h"
#include "one-wire/ds2450.h"
struct oneWireModel {
  String url;
  OWModule *_firstOWModel=nullptr,*_lastOWModel=nullptr;
  void addOW_device(OWModule*,bool);
  void loop(OWModule*);
'''
bus = (ROOT / 'src/module/one-wire.h').read_text()
source += bus[bus.index('  void collectMqtt('):bus.index('#endif', bus.index('  void collectMqtt('))].replace(' override', '')
for start, stop in [('  void startDevices()', '  bool config_http('),
                    ('void oneWireModel::addOW_device(', 'bool oneWireModel::deviceTest('),
                    ('void oneWireModel::loop(OWModule*', 'void oneWireModel::loop()')]:
    source += bus[bus.index(start):bus.index(stop)]
    if start.startswith('  '):
        source += '};\n'
source += r'''
int main(){
  oneWireModel a,b;
  byte rom[]={0x29,1,5,0,0,0,2,3}, other[]={0x85,1,6,0,0,0,2,3};
  DynamicJsonDocument doc(2048);
  JsonVariant params=doc.to<JsonObject>();
  params["mqtt"]="mtest";
  ds2408 left({4},rom,params),right({5},other,params);
  a.addOW_device(&left,true);
  assert(left.available() && left.portId()==SignalAddress("lds_d.1:2:3").localId());
  { MqttTopicSet initial; Probe probe; a.collectMqtt(initial);
    while(initial.syncStep(probe)!=MqttTopicSet::Sync::Complete){} assert(subscriptions==1); subscriptions=0; }
  b.addOW_device(&right,true);
  assert(!left.available() && !right.available() && left.ambiguous() && right.ambiguous());
  MqttTopicSet set; Probe probe; a.collectMqtt(set); b.collectMqtt(set);
  while(set.syncStep(probe)!=MqttTopicSet::Sync::Complete){}
  a.startDevices(); b.startDevices();
  a.loop(&left); b.loop(&right);
  left.dataIn("lds_d.1:2:3.0","255","lds_d.1:2:3",0);
  right.dataIn("lds_d.1:2:3.1","255","lds_d.1:2:3",1);
  String out;
  assert(left.saveParams({&out}) && right.saveParams({&out}));
  assert(out.find("[41,1,5,0,0,0,2,3]")!=String::npos);
  assert(out.find("[133,1,6,0,0,0,2,3]")!=String::npos);
  assert(!commands && !published && !subscriptions);
  rom[0]=0x28; other[0]=0x22;
  ds18b20 temp({4},rom,params),offline({4},other,params);
  a.addOW_device(&temp,true);
  assert(temp.available() && temp.portId()==SignalAddress("lds_temp.1:2:3").localId());
  a.addOW_device(&offline,false);
  assert(!temp.available() && offline.ambiguous());
  a.loop(&left);
  assert(!commands && !published);
  rom[0]=0x20;
  ds2450 adc({4},rom,params);
  a.addOW_device(&adc,true);
  assert(adc.available() && adc.portId()==SignalAddress("lds_analog.1:2:3").localId());
  t_sec=T_PERIOD;
  a.loop(&left);
  assert(commands && published==8);
  JsonVariant data=doc.to<JsonObject>();
  adc.val(data);
  assert(data["data"][0]["code"]=="ds_analog.1:2:3.0");
}
'''
with TemporaryDirectory() as folder:
    exe = Path(folder) / 'ports'
    subprocess.run(['g++', '-std=c++11', '-I', ROOT/'src/base', '-iquote', ROOT/'src/module',
                    '-I', ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                    '-x', 'c++', '-', '-o', exe], input=source, text=True, check=True)
    subprocess.run([exe], cwd=folder, check=True)
print('OneWire: 2 шины, 3 семейства, коллизии и сохранение ROM проверены.')
