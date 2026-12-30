"""Run the production dispatch and HTTP methods with a simulated board clock."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
base = root / 'src/base'
dispatch = (base / 'base_module.h').read_text().split('void addModel', 1)[1]
dispatch = dispatch[dispatch.index('#if defined(ESP32) && defined(SYSTEM_STATUS)'):dispatch.index('void navModel')]
status = (root / 'src/module/system_status.h').read_text()
reply = status.split('  void timingReply() {', 1)[1].split('\n  }\n#endif', 1)[0]
code = r'''
#include <cassert>
#include <ArduinoJson.h>
#include <mutex>
#include <string>
#include <cstdlib>
using String = std::string;
using std::to_string;
#define String(n) std::to_string(n)
using portMUX_TYPE = std::mutex;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(m) (m)->lock()
#define portEXIT_CRITICAL(m) (m)->unlock()
static uint32_t ms=0, us=0, clocks=0;
uint32_t millis(){return ms;}
uint32_t micros(){++clocks;return us;}
struct BaseModule {
  BaseModule *link=nullptr;
  uint32_t duration=0, calls=0;
  BaseModule* next(){return link;}
  String get_url(){return "same";}
  void loop(){us+=duration; ++calls;}
  void loopFast(){us+=duration*2;}
  void loopSecond(){us+=duration*3;}
  bool sensor(){us+=duration*4;return !link;}
  void render(){us+=duration*5;}
  void haDiscovery(bool){}
};
BaseModule *_firstModel, *_lastSensor;
struct {
  unsigned heap=20000, largest=16000;
  unsigned getFreeHeap(){return heap;}
  unsigned getMaxFreeBlockSize(){return largest;}
} ESP;
DISPATCH
#ifdef SYSTEM_MODULE_TIMING
enum {HTTP_POST=2};
struct {
  int verb=HTTP_POST,result=0;
  String action;
  DynamicJsonDocument doc{16384};
  int method(){return verb;}
  String arg(const char*){return action;}
  void send(int code,const char*,const String& data){
    result=code;
    assert(!deserializeJson(doc,data));
  }
} server;
void timingReply() { REPLY
}
void request(const String& action,int expected=200){
  server.action=action;timingReply();if(server.result!=expected) fprintf(stderr,"action=%s expected=%d result=%d\n",action.c_str(),expected,server.result);assert(server.result==expected);
}
#endif
int main(){
  BaseModule models[33];
  for(unsigned i=0;i<3;i++){models[i].duration=i+1;if(i<2)models[i].link=models+i+1;}
  _firstModel=models;
  loopModel(models);sensorModel(models);
  assert(models[2].calls==1 && _lastSensor==models && !clocks);
#ifdef SYSTEM_MODULE_TIMING
  request(""); assert(server.doc["state"]=="idle");
  ESP.heap=4000;request("start",503);ESP.heap=20000;
#ifdef ESP8266
  ESP.heap=12288; request("start",503); ESP.heap=20000;
  ESP.largest=sizeof(ModuleTiming)-1; request("start",503); ESP.largest=16000;
  request("start"); ESP.heap=10000; ms+=1000; timingTick(ms);
  assert(!moduleTimings && !timingActive); ESP.heap=20000;
  request("",503); assert(!timingLowMemory);
  request(""); assert(server.doc["state"]=="idle");
  request("start"); ESP.heap=10000; ms+=1000; timingTick(ms);
  ESP.heap=20000; request("clear"); request(""); assert(server.doc["state"]=="idle");
#endif
  server.verb=1;request("start",405);server.verb=HTTP_POST;
  request("bad",400);request("stop",409);
  ms=UINT32_MAX-5000;us=UINT32_MAX-1;
  request("start");request("start",409);request("clear",409);
  loopModel(models);loopModelFast(models);loopSecondModel(models);sensorModel(models);renderModel(models);
  assert(moduleTimings[0].samples[0].peak==1 && moduleTimings[2].samples[0].peak==3);
  assert(moduleTimings[1].samples[SensorHook].peak==8);
  ms+=29999;request("");assert(server.doc["remaining_ms"]==1);
  ++ms;loopModel(models);request("");assert(server.doc["state"]=="done");
  assert(moduleTimings[0].samples[0].count==1);
  assert(server.doc["total_count"]==15 && server.doc["rows"][0]["max_us"]==15);
#ifdef ESP8266
  assert(server.doc["rows"].size()==8);
  ESP.heap=11240; request("",503); ESP.heap=20000;
  request(""); assert(server.doc["rows"].size()==8);
#else
  assert(server.doc["rows"].size()==15);
#endif
  assert(server.doc["rows"][0]["module"]=="same #3");
  request("clear");assert(!moduleTimings);
  request("start");
  {
    ModuleCallTimer late(models,SecondHook);
    request("stop");request("clear");request("start");us+=700;
  }
  assert(!moduleTimings[0].samples[SecondHook].count);
  loopModel(models);models[0].duration=5;loopModel(models);request("stop");
  assert(server.doc["rows"][0]["avg_us"]==3);
  ms+=299999;timingTick(ms);assert(moduleTimings);timingTick(ms+1);assert(!moduleTimings);
  for(unsigned i=0;i<32;i++)models[i].link=models+i+1;
  request("start",503);models[31].link=nullptr;request("start");
  loopModel(models);loopModelFast(models);loopSecondModel(models);sensorModel(models);renderModel(models);
  request("stop");
  const unsigned limit =
#ifdef ESP8266
    8;
#else
    40;
#endif
  assert(server.doc["total_count"]==160 && server.doc["rows"].size()==limit);
  for(unsigned i=1;i<limit;i++)
    assert(server.doc["rows"][i-1]["max_us"].as<unsigned>() >= server.doc["rows"][i]["max_us"].as<unsigned>());
  request("clear");
  assert(!moduleTimings);
#endif
}
'''.replace('DISPATCH', dispatch).replace('REPLY', reply.replace('!out.reserve(length + 1)', '(out.reserve(length + 1), false)'))
with TemporaryDirectory() as tmp:
    for flags in (['-DESP8266'], ['-DESP8266','-DSYSTEM_STATUS'], ['-DESP32','-DSYSTEM_STATUS'], ['-DESP32','-DSYSTEM_STATUS','-DENABLE_MODULE_TIMING']):
        run(['g++','-std=c++17','-O0','-iquote',base,'-I',root/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src',
             *flags,'-x','c++','-','-o',tmp+'/test'], input=code, text=True,check=True)
        run([tmp+'/test'],check=True,cwd=tmp)
print('PASS: dispatch, clocks, session isolation, HTTP, top 8/40, expiry, low memory and disabled builds')
