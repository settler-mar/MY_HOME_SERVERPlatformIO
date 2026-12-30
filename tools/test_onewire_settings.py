"""Actual OneWire HTTP and driver contract, RAM FS and simulated ROM discovery."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
source = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <array>
#include <climits>
using byte = uint8_t;
using word = uint16_t;
using boolean = bool;
struct String : std::string {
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
#define ONE_WIRE_PORT {4}
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define UN_drebizg 3
#define loadInt(v,key,r) if(r.containsKey(key))v=r[key].as<int>()
#define loadStr(v,key,r) if(r.containsKey(key))v=r[key].as<std::string>()
int StringToInt(String s){return atoi(s.c_str());}
uint32_t t_sec;
unsigned commands,published,refreshes,writes,renames;
bool failOpen,failWrite,failRename,corrupt;
using Rom=std::array<byte,8>;
std::map<int,std::vector<Rom>> devices;
struct OneWire {
  int pin;
  size_t pos=0;
  OneWire(int p):pin(p){}
  void reset(){}
  void select(byte*){}
  void write(byte, byte=0){++commands;}
  byte read(){return 0;}
  void reset_search(){pos=0;}
  bool search(byte *out) {
    auto &bus=devices[pin];
    if(pos>=bus.size())return false;
    memcpy(out,bus[pos++].data(),8);return true;
  }
  static byte crc8(const byte *p,byte n) {
    byte crc=0;
    while(n--){byte b=*p++;for(byte i=0;i<8;i++){byte mix=(crc^b)&1;crc>>=1;if(mix)crc^=0x8c;b>>=1;}}
    return crc;
  }
};
void delay(int){}
std::map<String,String> disk;
struct File {
  String path;
  size_t pos=0;
  bool writing=false;
  File() {}
  File(String p,bool w=false):path(p),writing(w){}
  operator bool() const{return !path.empty();}
  size_t size(){return disk[path].size();}
  bool available(){return pos<size();}
  int read(){return available()?byte(disk[path][pos++]):-1;}
  size_t readBytes(char *p,size_t n){size_t copied=disk[path].copy(p,n,pos);pos+=copied;return copied;}
  String readStringUntil(char delim){String s;while(available()){char c=read();if(c==delim)break;s+=c;}return s;}
  size_t write(byte b){return write(&b,1);}
  size_t write(const uint8_t *p,size_t n){if(failWrite)return 0;disk[path].append((const char*)p,n);return n;}
  size_t println(){return write((const uint8_t*)"\r\n",2);}
  void flush(){}
  void close(){
    if(writing&&corrupt&&path.find(".tmp")!=String::npos&&!disk[path].empty()){
      auto at=disk[path].find("neighbor");
      if(at==String::npos)disk[path][0]='!';
      else disk[path][at]='x'; // Valid JSON, same ROM, changed field.
    }
  }
};
struct FS {
  bool exists(String path){return disk.count(path);}
  File open(String path,String mode){
    if(mode=="w"){if(failOpen)return {};disk[path]="";++writes;return File(path,true);}
    return exists(path)?File(path):File();
  }
  void remove(String path){disk.erase(path);}
  bool rename(String a,String b){++renames;if(failRename||!exists(a))return false;disk[b]=disk[a];disk.erase(a);return true;}
} FileFS;
enum Method {HTTP_GET,HTTP_POST};
struct Request {
  Method verb=HTTP_GET;
  std::vector<std::pair<String,String>> fields;
  String body;
  int status=0;
  Method method(){return verb;}
  bool hasArg(String key){for(auto &f:fields)if(f.first==key)return true;return false;}
  String arg(String key){for(auto &f:fields)if(f.first==key)return f.second;return "";}
  String arg(int i){return fields.at(i).second;}
  int args(){return fields.size();}
  String argName(int i){return fields.at(i).first;}
  void send(int s,const char*,String b){status=s;body=b;}
} server;
void mqttRequestTopics(){++refreshes;}
template<class... T> void to_debug(int,T...){}
template<class T> void pub_value(String,T){++published;}
template<class T> void ModelSetLocalStart(String,T){++published;}
struct BaseModule {String name,url;virtual void collectMqtt(MqttTopicSet&) {}};
void addModel(BaseModule*){}
struct SerialMock {void print(const char*){}} Serial;
enum StorageGroup { StoragePages };
bool loadJsonFile(const String& path, JsonDocument& doc) {
  return FileFS.exists(path) && !deserializeJson(doc,disk[path]);
}
bool saveJsonFileAtomic(const String& path,JsonDocument& doc,StorageGroup) {
  String json;
  if(doc.overflowed() || serializeJson(doc,json)!=measureJson(doc))return false;
  disk[path]=json;++writes;return true;
}
String PrintBytes(byte *addr,byte start,byte end){
  char b[4]; String out;
  for(byte i=start;i<end;++i){snprintf(b,sizeof(b),"%02x",addr[i]);if(i!=start)out+='-';out+=b;}
  return out;
}
String PrintBytes(byte *addr,byte end){return PrintBytes(addr,0,end);}
int hex(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return 0;}
void string_to_addr(String text,byte *addr){for(int i=0;i<8;i++)addr[i]=(hex(text[i*3])<<4)|hex(text[i*3+1]);}
bool shortResponse=false;
template<class... Args> size_t serializeCheck(Args&&... args) {
  return serializeJson(std::forward<Args>(args)...);
}
size_t serializeCheck(DynamicJsonDocument& doc,String& out) {
  size_t size=serializeJson(doc,out);
  if(shortResponse&&size){out.resize(out.size()-1);return size-1;}
  return size;
}
#define serializeJson serializeCheck
#include "ow_module_pre.h"
#include "ow_module.h"
#include "one-wire/ds18b20.h"
#include "one-wire/ds2408.h"
#include "one-wire/ds2450.h"
#include "one-wire.h"
const String path="/config/one-wire-4.jsonl";
Rom rom(byte family,byte id){
  Rom r={family,id,0,0,0,0,1,0};r[7]=OneWire::crc8(r.data(),7);return r;
}
String code(Rom r){return PrintBytes(r.data(),8);}
String row(Rom r,const String &fields) {
  String s="{\"addr\":[";
  for(int i=0;i<8;i++){if(i)s+=",";s+=String(r[i]);}
  return s+"]"+fields+"}\r\n";
}
DynamicJsonDocument response(4096);
int req(oneWireModel& bus,Rom r,Method method,std::initializer_list<std::pair<String,String>> fields,const String& url="/ds1820"){
  server.verb=method;server.fields={{"code",code(r)},{"pin","4"}};
  for(auto f:fields)server.fields.push_back(f);
  server.status=0;server.body="";
  if(!bus.config_http(url))return 0;
  assert(server.status&&!deserializeJson(response,server.body));
  return server.status;
}
'''
source += 'void setupPages(){\n'
for page in ('one-wire','ds1820','ds2406','ds2408','ds2413','ds2450'):
    source += 'disk["/pages_base/'+page+'.json"]=R"OWPAGE(' + (
        ROOT/'data/pages_base'/(page+'.json')).read_text() + ')OWPAGE";\n'
source += '}\n'
baseline = r'''
int main(){
  setupPages();
  auto t=rom(0x28,1),other=rom(0x28,2),adc=rom(0x20,3);
  devices[4]={t,other,adc};
  disk[path]=row(t,",\"mqtt\":\"mold\",\"interval\":30")+row(adc,",\"mqtt\":\"madc\",\"interval\":30");
  oneWireModel bus(4);
  unsigned n=writes;
  req(bus,t,HTTP_GET,{{"id","1"},{"interval","20"}});
  std::cout<<"GET existing writes="<<writes-n<<" interval="<<response["interval"].as<int>()<<'\n';
  n=writes;unsigned c=commands;
  req(bus,other,HTTP_GET,{{"id","0"}});
  std::cout<<"GET new writes="<<writes-n<<" commands="<<commands-c<<'\n';
  n=commands;t_sec=256;bus.loop();
  std::cout<<"ADC tick 256 commands="<<commands-n<<'\n';
  return commands!=0?1:0;
}
'''
checks = r'''
void unchanged(oneWireModel &bus,Rom t,const String &before,int interval,unsigned c){
  assert(disk[path]==before && commands==c);
  assert(req(bus,t,HTTP_GET,{})==200 && response["interval"]==interval);
}
int main(){
  setupPages();
  auto t=rom(0x28,1),adc=rom(0x20,3),dio=rom(0x29,4),other=rom(0x28,2),missing=rom(0x28,5);
  auto newDio=rom(0x29,8),collision=t;
  collision[2]=1;
  for(int i=0;i<256;i++){
    collision[3]=i;
    if(OneWire::crc8(collision.data(),7)==collision[7])break;
  }
  assert(collision!=t && OneWire::crc8(collision.data(),7)==collision[7]);
  auto neighbor=row(adc,",\"mqtt\":\"mneighbor\",\"interval\":30,\"opaque\":{\"value\":42}");
  auto digital=row(dio,",\"mqtt\":\"mdio\",\"role\":0,\"invert_\":5,\"start\":4,\"mode\":1");
  devices[4]={t,adc,dio,other,newDio,collision};
  disk[path]=row(t,",\"mqtt\":\"mold\",\"interval\":30,\"opaque\":[1,2]")+neighbor+digital;
  oneWireModel bus(4);
  DynamicJsonDocument page(8192);
  for(String p:{"/pages/one-wire-4.json","/pages/ds1820.json","/pages/ds2406.json",
                "/pages/ds2408.json","/pages/ds2413.json","/pages/ds2450.json"}){
    assert(disk.count(p) && !deserializeJson(page,disk[p]) && page["data"].size()>0);
  }
  assert(!disk.count("/pages/ds2438.json"));
  const String original=disk[path];
  unsigned n=writes,c=commands,r=refreshes;
  assert(req(bus,t,HTTP_GET,{{"id","1"},{"interval","20"}})==200);
  assert(response["interval"]==30 && response["mqtt"]=="mold");
  assert(writes==n && commands==c && refreshes==r && disk[path]==original);
  assert(req(bus,other,HTTP_GET,{{"id","0"}})==200);
  assert(response["id"]==0 && response["interval"].is<int>());
  assert(req(bus,newDio,HTTP_GET,{},"/ds2408")==200 && response["id"]==0 && response["mqtt"]=="");
  assert(req(bus,collision,HTTP_POST,{{"id","0"}})==409);
  assert(writes==n && commands==c && refreshes==r && disk[path]==original);
  // Strict family and discovered identity. No other endpoint is captured.
  assert(req(bus,t,HTTP_POST,{{"id","1"}},"/wrong")==0);
  assert(req(bus,t,HTTP_POST,{{"id","1"}},"/ds2450")==400);
  assert(req(bus,missing,HTTP_POST,{{"id","0"}})==409);
  assert(req(bus,t,HTTP_POST,{{"id","0"}})==409);
  server.fields={{"pin","4"},{"code",code(t)+"-00"},{"id","1"}};
  assert(bus.config_http("/ds1820") && server.status==400);
  unchanged(bus,t,original,30,c);

  // Equal value, partial omitted fields, unknown persisted data and other rows.
  assert(req(bus,t,HTTP_POST,{{"id","1"},{"interval","30"}})==200 && writes==n);
  assert(req(bus,t,HTTP_POST,{{"id","1"},{"interval","20"}})==200 && writes==n+1);
  assert(response["interval"]==20 && response["mqtt"]=="mold");
  assert(commands==c && refreshes==r);
  const String saved=disk[path];
  assert(saved.find(neighbor)!=String::npos && saved.find(digital)!=String::npos);
  assert(saved.find("[-702,")!=String::npos);
  DynamicJsonDocument stored(4096);
  assert(SignalStore::read(stored,String(saved.substr(0,saved.find('\n')))));
  assert(stored["opaque"][0]==1 && stored["opaque"][1]==2 && stored["interval"]==20);
  assert(stored["mqtt"]=="mold");

  n=writes;
  for(String value:{"-1","0","2147483647","99999999999999","2x",""}) {
    assert(req(bus,t,HTTP_POST,{{"id","1"},{"interval",value}})==400);
    unchanged(bus,t,saved,20,c);
  }
  assert(req(bus,t,HTTP_POST,{{"id","1"},{"interval","21"},{"interval","22"}})==400);
  assert(req(bus,t,HTTP_POST,{{"id","1"},{"mqtt","mnew"}})==400);
  unchanged(bus,t,saved,20,c);assert(writes==n);

  shortResponse=true;
  assert(req(bus,t,HTTP_POST,{{"id","1"},{"interval","31"}})==500);
  assert(req(bus,other,HTTP_POST,{{"id","0"}})==500);
  shortResponse=false;
  unchanged(bus,t,saved,20,c);assert(writes==n);

  for(bool *fault:{&failOpen,&failWrite,&corrupt,&failRename}){
    *fault=true;
    assert(req(bus,t,HTTP_POST,{{"id","1"},{"interval","31"}})==500);
    *fault=false;
    unchanged(bus,t,saved,20,c);assert(!disk.count(path+".tmp")&&refreshes==r);
    *fault=true;
    assert(req(bus,other,HTTP_POST,{{"id","0"}})==500);
    *fault=false;
    unchanged(bus,t,saved,20,c);
    assert(req(bus,other,HTTP_GET,{})==200 && response["id"]==0);
  }
  assert(req(bus,other,HTTP_POST,{{"id","0"},{"interval","10"}})==200);
  assert(response["id"]==1 && response["interval"]==10 && commands>c);
  c=commands;
  assert(req(bus,other,HTTP_GET,{})==200 && response["interval"]==10);
  assert(disk[path].find(neighbor)!=String::npos && disk[path].find(digital)!=String::npos);

  assert(req(bus,dio,HTTP_POST,{{"id","1"},{"mode","8"}},"/ds2408")==200);
  assert(response["mode"][0]==8 && response["start"][0]==4 && response["invert_"][0]==1 && response["invert_"][1]==4);
  const String beforeMaskFault=disk[path];
  assert(req(bus,dio,HTTP_POST,{{"id","1"},{"mode[]","1"},{"mode[]","1"}},"/ds2408")==400);
  assert(req(bus,dio,HTTP_POST,{{"id","1"},{"mode[]","3"}},"/ds2408")==400);
  assert(req(bus,dio,HTTP_POST,{{"id","1"},{"mode","256"}},"/ds2408")==400);
  assert(disk[path]==beforeMaskFault && commands==c);
  assert(req(bus,dio,HTTP_POST,{{"id","1"},{"mask_form","1"},{"invert_[]","2"}},"/ds2408")==200);
  assert(response["mode"].size()==0 && response["start"].size()==0 && response["invert_"][0]==2 && response["role"].size()==0);
  assert(commands==c);
  DynamicJsonDocument values(16384);
  bus.val(values);
  assert(values[0]["port"]["direction"]=="in"&&values[0]["port"]["kind"]=="temperature");
  assert(values[1]["data"][0]["port"]["kind"]=="numeric");
  assert(values[2]["data"][0]["port"]["available"]==false);
  // Poll period no truncation at remainder 256; inactive timer no physical writes.
  t_sec=256;bus.loop();assert(commands==c);
  t_sec=300;bus.loop();assert(commands>c);
  // Old dead command routes remain dead.
  c=commands;
  bus.addrIn("lds_d.4:1:0.0","255","lds_d.4:1:0",0);
  bus.mqttIn("mdio/0","mdio",0,"255");
  assert(commands==c);
  // Unsupported family in JSONL stays byte-identical; block all writes.
  auto x=rom(0x26,6),tt=rom(0x28,7);
  const String path5="/config/one-wire-5.jsonl",unsupported=row(x,",\"unknown\":1");
  disk[path5]=row(tt,",\"mqtt\":\"mfixed\",\"interval\":30")+unsupported;
  devices[5]={x,tt};oneWireModel second(5);const auto before5=disk[path5];
  server.fields={{"pin","5"},{"code",code(tt)},{"id","1"},{"interval","40"}};
  assert(second.config_http("/ds1820")&&server.status==409&&disk[path5]==before5);
  server.fields={};server.verb=HTTP_GET;
  assert(second.config_http("/one-wire-5")&&server.status==200&&!deserializeJson(response,server.body));
  assert(response[0]["type"]=="DS2438"&&response[0]["href"]==false);
  // Reject an over-limit line without discarding it or appending another row.
  auto large=rom(0x28,9);
  const String path6="/config/one-wire-6.jsonl",oversized=row(large,",\"interval\":30")+String(4096,' ');
  disk[path6]=oversized;
  devices[6]={large};oneWireModel third(6);
  server.fields={{"pin","6"},{"code",code(large)},{"id","1"},{"interval","40"}};
  server.verb=HTTP_POST;
  assert(third.config_http("/ds1820")&&server.status==409&&disk[path6]==oversized);
  std::cout<<"PASS: OneWire GET/POST, strict identity, partial/no-op/masks, row fidelity, faults, registration, timer\n";
}
'''

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--baseline', action='store_true')
    args = parser.parse_args()
    with TemporaryDirectory() as folder:
        exe = Path(folder) / 'settings'
        subprocess.run(['g++', '-std=c++11', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                        '-I', ROOT/'src/base', '-iquote', ROOT/'src/module',
                        '-I', ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
                        '-x', 'c++', '-', '-o', exe], input=source+(baseline if args.baseline else checks),
                        text=True, check=True)
        subprocess.run([exe], cwd=folder, check=True)
