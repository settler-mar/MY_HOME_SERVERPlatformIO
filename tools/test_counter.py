"""Run the firmware's counter methods with memory files and a virtual clock."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
include=root/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src'
module = (root/'src/module/counter.h').read_text()
def section(start, end):
    i = module.index(start)
    return module[i:module.index(end, i)]

host = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
using std::isfinite;
using byte = uint8_t;
bool failText;
unsigned textConversions;
struct String : std::string {
  using std::string::string;
  String(char *text):std::string(failText ? "" : text){++textConversions;}
  String(const std::string &s):std::string(s){}
  template<class T> explicit String(T x):std::string(std::to_string(x)){}
  void trim() { erase(find_last_not_of(" \r\n")+1); }
  float toFloat(){return atof(c_str());}
  bool startsWith(const char *s) const { return !find(s); }
};
enum { OK, OPEN, SHORT, READ, ROTATE, RENAME, CORRUPT } fault;
struct File {
  std::string *s;
  operator bool(){return s;}
  void close(){}
  size_t size(){return s->size();}
  size_t readBytes(char *p,size_t n){return fault == READ ? 0 : s->copy(p,n);}
  String readStringUntil(char c){return s->substr(0,s->find(c));}
  size_t write(uint8_t b){return write(&b,1);}
  size_t write(const uint8_t *p,size_t n){
    if (fault==SHORT) --n;
    s->append((const char*)p,n);
    if (fault==CORRUPT) s->at(0)='9';
    return n;
  }
  void println(float f){*s=std::to_string(f)+"\n";}
};
struct {
  std::map<std::string,std::string> files;
  int writes=0;
  bool exists(String p){return files.count(p);}
  File open(String p,String mode){
    if(mode=="w"){
      ++writes;
      if(fault==OPEN)return {nullptr};
      files[p].clear();
    }
    return {exists(p)?&files[p]:nullptr};
  }
  void remove(String p){files.erase(p);}
  bool rename(String a,String b){
    if(!exists(a) || (fault==ROTATE && a.find(".txt")!=a.npos) ||
       (fault==RENAME && a.find(".tmp")!=a.npos))return false;
    files[b]=files[a];remove(a);return true;
  }
} FileFS;
uint32_t now_ms;
uint32_t millis(){return now_ms;}
struct BaseModule { String name="test",url="counter-4"; };
#include <ArduinoJson.h>
void convertFromJson(JsonVariantConst value, String &out) {
  out = value.as<std::string>();
}
#include "signal_address.h"
enum {StorageCounter, StoragePages};
struct StorageWrite { StorageWrite(int){} void bytes(size_t,size_t){} void success(){} void renameAttempt(){} };
#define FALLING 2
#define to_debug(...) ((void)0)
std::string sentTotal, localTotal;
unsigned sentCount, localCount;
std::map<String,unsigned> published;
void pub_value(String address, String text){
  ++published[address];
  if(address=="mwater/total"){sentTotal=text;++sentCount;}
}
void ModelSetLocalStart(String address, String text){
  ++published["l"+address];
  if(address=="counter-4.reacalc"){localTotal=text;++localCount;}
}
'''
rtc=(root/'src/module/counter_rtc.h').read_text()
rtc=rtc[rtc.index('struct CounterSnapshot'):]
code = (host + '''
#define COUNTER_PINS {4,5}
#define ESP32
#define RTC_NOINIT_ATTR
#define ESP_RST_SW 1
int reason=1;
int esp_reset_reason(){return reason;}
''' + rtc + section('class CounterModule', 'CounterModule::CounterModule').replace('private:', 'public:') +
        'CounterModule::CounterModule(uint8_t,String,int,byte){}\n' +
        section('static bool counter_parse_total', 'void CounterModule::inc_count') +
        section('static String counter_total_text', 'static int counter_limit'))
test = r'''
int main(){
  CounterModule output(4);
  output.addr_reacalc="mwater/total";
  output.value_loaded=true;
  output.reacalc=16777217.25;
  output.loop();
  output.loop();
  assert(sentTotal=="16777217.25" && localTotal==sentTotal);
  assert(sentCount==1 && localCount==1 && textConversions==1);
  failText=true;
  now_ms+=3000;
  assert(output.sensor() && sentCount==1 && localCount==1 && textConversions==2);
  failText=false;
  for(double invalid : {std::nan(""),double(INFINITY),1e100}){
    output.reacalc=invalid;
    now_ms+=3000;
    assert(output.sensor() && sentCount==1 && localCount==1);
  }
  output.reacalc=12.506;
  now_ms+=3000;
  assert(output.sensor() && sentCount==2 && localCount==2 && textConversions==3);
  assert(sentTotal=="12.51" && localTotal==sentTotal);
  std::cout<<"Counter output: one conversion, two decimals, failed conversion suppressed"<<std::endl;
  CounterModule own(4);
  own.value_loaded=true;
  own.addr_counter="lcounter-4.counter";
  own.addr_reacalc="lcounter-4.reacalc";
  own.addr_rate="lcounter-4.rate";
  own.addr_rate_raw="lcounter-4.rate_raw";
  published.clear();
  own.loop();
  own.loop();
  assert(published.size()==2 && published["lcounter-4.counter"]==1 && published["lcounter-4.reacalc"]==1);
  published.clear();
  assert(own.sensor() && published.size()==4);
  for (auto entry:published) assert(entry.second==1);
  published.clear();
  own.url="counter-5";
  now_ms+=3000;
  assert(own.sensor() && published.size()==8);
  for (auto entry:published) assert(entry.second==1);
  CounterModule c(4);
  String path="/values/counter-4.txt";
  FileFS.files[path]="2.00\n";
  c.init();
  c.min_delta_to_save=1;
  c._count=2;
  now_ms=3000;
  c.sensor();
  double check;
  assert(counter_read_value_file(path,check));
  std::cout<<"RAM "<<c.reacalc<<" disk "<<check<<std::endl;
  assert(check==4);
  for(auto f : {OPEN,SHORT,READ,ROTATE,RENAME,CORRUPT}){
    fault=f;
    c._count+=2;
    now_ms+=3000;
    c.sensor();
    assert(c.pending==2 && c.retry);
    int attempts=FileFS.writes;
    now_ms+=3000;
    c.sensor();
    assert(FileFS.writes==attempts);
    fault=OK;
    now_ms+=7000;
    c.sensor();
    assert(!c.pending && !c.retry);
    assert(counter_read_value_file(path,check) && check==c.reacalc);
  }
  FileFS.files[path]="broken";
  CounterModule backup(4);
  backup.init();
  assert(backup.value_loaded && backup.from_backup && backup.reacalc==c.reacalc-2);
  assert(backup.saveValue(25.4f));
  assert(counter_read_value_file(path,check) && check==25.4f);
  for(auto bad: {"garbage","-1","inf","nan","1kg","","5.2\n9","1e-999"})
    assert(!counter_parse_total(bad,check));
  c.use_limits=true;
  c.save_min_s=3600;
  c.save_max_s=90;
  c.save_max_pulses=200;
  c.init();
  now_ms=UINT32_MAX-100;
  c.last_save=now_ms;
  c._count++;
  c.sensor();
  assert(c.pending==1);
  now_ms+=3000;
  c._count++;
  c.sensor();
  assert(c.pending==2);
  CounterSnapshot saved=counterRtc[0];
  auto restart=[&](bool expected){
    CounterModule copy(4);
    copy.use_limits=true;
    copy.init();
    assert(copy.value_loaded && copy.pending==(expected ? 2u:0u));
    assert(copy.reacalc==copy.primary+(expected ? 2:0));
  };
  fault=READ;
  CounterModule transient(4);
  transient.use_limits=true;
  transient.init();
  assert(!transient.value_loaded && counterRtc[0].format);
  fault=OK;
  restart(true);
  counterRtc[0].checksum++;
  restart(false);
  counterRtc[0]=saved;
  reason=0;
  restart(false);
  reason=1;
  counterRtc[0]=saved;
  FileFS.files[path]="40";
  restart(false);
  counterRtc[0]=saved;
  FileFS.files[path]="25.4";
  restart(false); // Different double, even though both numbers round to the same float.
  FileFS.files[path]="25.399999618530273";
  for(int change=0;change<4;change++){
    CounterSnapshot wrong=saved;
    if(change==0)wrong.division=2;
    if(change==1)wrong.channel=1;
    if(change==2)wrong.pin=5;
    if(change==3)wrong.generation=0;
    wrong.checksum=wrong.crc();
    counterRtc[0]=wrong;
    restart(false);
  }
  counterRtc[0]=saved;
  CounterModule restored(4);
  restored.use_limits=true;
  restored.init();
  now_ms+=3000;
  restored.sensor();
  assert(restored.reacalc==c.reacalc && !restored.pending && !counterRtc[0].format);
  restart(false);
  CounterModule limit(4);
  limit.init();
  limit.use_limits=true;
  limit.save_min_s=900;
  limit.save_max_s=9;
  limit.save_max_pulses=1000;
  limit.last_save=now_ms;
  limit._count=1;
  limit.sensor();
  for(int i=1;i<=3;i++){
    now_ms+=3000;
    limit.sensor();
    assert(limit.pending==(i==3 ? 0u:1u));
  }
  int clean=FileFS.writes;
  for(int i=0;i<10;i++){
    now_ms+=3000;
    limit.sensor();
    assert(FileFS.writes==clean);
  }
  limit._count_last=UINT32_MAX;
  limit._count=1;
  now_ms+=3000;
  limit.sensor();
  assert(limit.pending==2);
  for(float v : {0.004858299f, 1234.12345f, 1000000.125f}){
    assert(limit.saveValue(v));
    assert(counter_read_value_file(path, check) && check==v);
  }
  FileFS.files[path]="broken";
  FileFS.files["/values/counter-4.bak"]="bad";
  CounterModule broken(4);
  broken.init();
  assert(!broken.value_loaded);
  int attempts=FileFS.writes;
  assert(!broken.sensor() && FileFS.writes==attempts);
  auto daily=[&](int policy,bool bursts){
    FileFS.files[path]="0";
    now_ms=0;
    FileFS.writes=0;
    CounterModule day(4);
    day.init();
    day.interval=10;
    day.use_limits=policy;
    day.save_min_s=policy==1?300:1800;
    day.save_max_s=policy==1?900:3600;
    day.save_max_pulses=policy==1?500:5000;
    uint64_t maximum=0;
    double previous=0;
    for(int i=1;i<=8640;i++){
      now_ms+=10000;
      if(!bursts || (i-1)%12==0)day._count+=bursts?120:10;
      assert(day.sensor());
      assert(day.reacalc>=previous);
      previous=day.reacalc;
      maximum=std::max(maximum,day.pending);
    }
    assert(day.reacalc==86400);
    const int expected[3][2]={{85,720},{172,288},{48,48}};
    assert(FileFS.writes==expected[policy][bursts]);
    std::cout<<policy<<" bursts="<<bursts<<" writes="<<FileFS.writes<<" max="<<maximum<<std::endl;
  };
  for(int i=0;i<3;i++){daily(i,false);daily(i,true);}
  FileFS.files[path]="16777215.00\n";
  CounterModule large(4);
  large.init();
  for(unsigned i=1;i<=3;i++){
    large._count++;
    now_ms+=3000;
    assert(large.sensor());
    assert(large.reacalc==16777215.0+i);
  }
  assert(large.saveValue(large.reacalc));
  assert(counter_read_value_file(path,check) && check==16777218.0);
  // The panel divides by 205.83333 pulses/L. Test a fraction below float precision.
  for(float divisor : {1.0f,205.83333f}) {
    FileFS.files[path]="16777216.125\r\n";
    CounterModule water(4);
    water.use_limits=true;
    water.division=divisor;
    water.save_max_s=3600;
    water.save_max_pulses=1000;
    water.init();
    water._count=1;
    now_ms+=3000;
    assert(water.sensor() && water.pending==1);
    const double expected=16777216.125+1.0/divisor;
    assert(water.reacalc==expected && water.reacalc>water.primary);
    CounterSnapshot before=counterRtc[0];
    CounterModule warm(4);
    warm.use_limits=true;
    warm.division=divisor;
    warm.init();
    assert(warm.reacalc==expected && warm.pending==1);
    now_ms+=3000;
    assert(warm.sensor() && !warm.pending);
    assert(counter_read_value_file(path,check) && check==expected);
    counterRtc[0]=before; // Reset after successful rename but before RTC invalidation.
    CounterModule flushed(4);
    flushed.use_limits=true;
    flushed.division=divisor;
    flushed.init();
    assert(!flushed.pending && flushed.reacalc==expected);
  }
  // A retry after a full filesystem may have more than 32 bits of pending pulses.
  FileFS.files[path]="1";
  CounterModule full(4);
  full.init();
  full.use_limits=true;
  full.pending=UINT32_MAX;
  full._count=2;
  fault=OPEN;
  now_ms+=3000;
  assert(full.sensor() && full.pending==4294967297ULL && full.retry);
  fault=OK;
  CounterModule afterFull(4);
  afterFull.use_limits=true;
  afterFull.init();
  assert(afterFull.pending==4294967297ULL && afterFull.reacalc==4294967298.0);
  now_ms+=3000;
  assert(afterFull.sensor() && !afterFull.pending);
  // A v1 snapshot can have equal totals due to rounding even with pending pulses.
  struct {
    uint32_t format,pin,channel,generation;
    float division,primary,total;
    uint32_t pulses,checksum;
  } old={0x43540001,4,0,5,1,16777216,16777216,1,0};
  FileFS.files[path]="16777216";
  memcpy(&counterRtc[0],&old,sizeof(old));
  counterRtc[0].checksum=counterRtc[0].crc();
  CounterModule legacy(4);
  legacy.use_limits=true;
  legacy.init();
  assert(legacy.pending==1 && legacy.reacalc==16777217.0);
  assert(counterRtc[0].format==0x43540002);
  old.channel=1;
  memcpy(&counterRtc[0],&old,sizeof(old));
  counterRtc[0].checksum=counterRtc[0].crc();
  CounterModule otherChannel(4);
  otherChannel.use_limits=true;
  otherChannel.init();
  assert(otherChannel.pending==0 && otherChannel.reacalc==16777216);
  FileFS.files[path]="9007199254740992";
  CounterModule huge(4);
  huge.init();
  huge.min_delta_to_save=0;
  huge._count=1;
  now_ms+=3000;
  int prior=FileFS.writes;
  assert(huge.sensor() && huge.pending==1 && huge.retry && FileFS.writes==prior);
  ++huge._count;
  now_ms+=10000;
  assert(huge.sensor() && !huge.pending && huge.primary==9007199254740994.0);
  std::cout<<"Counter precision, fractional units, RTC v1/v2 and pending rollover passed"<<std::endl;
  counterRtc[0]=saved;
  counterInvalidateArchive("/values/counter-44.txt");
  assert(!counterArchiveChanged[0]);
  counterInvalidateArchive("/values/counter-4.txt");
  assert(counterArchiveChanged[0] && !counterArchiveChanged[1]);
  assert(!counterRtc[0].format && !restored.saveValue(13));
  std::cout<<"RTC bytes "<<sizeof(CounterSnapshot)<<std::endl;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    cpp=Path(tmp)/'counter.cpp'
    cpp.write_text(code+test)
    exe=Path(tmp)/'test'
    subprocess.run(['g++','-std=c++11','-Wall','-Wextra','-I',str(include),'-I',str(root/'src/base'),str(cpp),'-o',str(exe)], check=True)
    subprocess.run([str(exe)],cwd=tmp,check=True)
    cpp.write_text(host + """
#define COUNTER_PINS {0,1,2,3,4,5,6,7,8,9,10}
#define ESP8266
#define REASON_SOFT_RESTART 4
struct {
  int reason=4;
  uint8_t data[512]={};
  bool rtcUserMemoryWrite(size_t word,uint32_t *input,size_t n) {
    assert(word>=32 && word*4+n<=512);
    memcpy(data+word*4,input,n);return true;
  }
  bool rtcUserMemoryRead(size_t word,uint32_t *output,size_t n) {
    assert(word>=32 && word*4+n<=512);
    memcpy(output,data+word*4,n);return true;
  }
  auto getResetInfoPtr()->decltype(this){return this;}
} ESP;
""" + rtc + """
int main(){
  CounterSnapshot test={};
  assert(counterWarmStart());
  for(byte i=0;i<10;i++){
    test.pin=i;
    assert(counterSnapshotIO(i,test,true));
  }
  assert(!counterSnapshotIO(10,test,true));
  for(byte i=0;i<10;i++){
    assert(counterSnapshotIO(i,test,false) && test.pin==i);
  }
  counterInvalidateArchive("/config/counter-2.json");
  assert(counterSnapshotIO(2,test,false) && test.pin==0);
  std::cout<<"ESP8266 RTC bounds passed"<<std::endl;
}
""")
    subprocess.run(['g++','-std=c++11','-Wall','-Wextra','-I',str(include),'-I',str(root/'src/base'),str(cpp),'-o',str(exe)], check=True)
    subprocess.run([str(exe)],cwd=tmp,check=True)
    # Check the real HTTP handler and round-trip its settings with ArduinoJson.
    http = r'''
#define MIN_INTERVAL 1
#define HTTP_POST 1
struct {
  int method() {return verb;}
  int verb=HTTP_POST;
  int args(){return fields.size();}
  String argName(int i){return std::next(fields.begin(),i)->first;}
  String arg(int i){return fields.at(argName(i));}
  std::map<std::string,String> fields;
  int status;
  String response;
  bool hasArg(String key) {return fields.count(key);}
  String arg(String key) {return hasArg(key)?fields.at(key):String();}
  void send(int code,const char*,String out){status=code;response=out;}
} server;
long StringToInt(String s){return atol(s.c_str());}
float StringToFloat(String s){return atof(s.c_str());}
std::string config;
#define trySave(name,path,root) config.clear();serializeJson(root,config)
#define tryLoad(name,path,root,size) DynamicJsonDocument root(String(path)=="/pages_base/blank.json" ? size * sizeof(void*) / 4 : size); if(deserializeJson(root,String(path)=="/pages_base/blank.json" ? "{\"type\":\"form\",\"data\":[]}" : config))return false; File configFile{nullptr}
#define loadInt(x,key,r) if(r.containsKey(key))x=r[key].as<int>()
#define loadFloat(x,key,r) if(r.containsKey(key))x=r[key].as<float>()
#define loadStr(x,key,r) if(r.containsKey(key))x=r[key].as<std::string>()
'''
    form = r'''
int main(){
  CounterModule c(4);
  assert(c.configJson());
  assert(FileFS.files["/pages/counter-4.json"]==
    "{\"type\":\"form\",\"data\":["
    R"gold({"type":"hidden","title":"","name":"url"},)gold"
    R"gold({"type":"text","title":"Pulses since boot","name":"count"},)gold"
    R"gold({"type":"text","title":"Saved total","name":"reacalc"},)gold"
    R"gold({"type":"input","title":"Set saved total","name":"reculc_set"},)gold"
    R"gold({"type":"input","title":"Sample interval, s","name":"interval"},)gold"
    R"gold({"type":"input","title":"Total divider","name":"division"},)gold"
    R"gold({"type":"input","title":"CPM per output unit","name":"rate_division"},)gold"
    R"gold({"type":"input","title":"Average samples (window = samples × interval)","name":"average_samples"},)gold"
    R"gold({"type":"text","title":"Current raw rate, CPM","name":"rate_raw"},)gold"
    R"gold({"type":"text","title":"Current averaged rate, CPM","name":"rate_average"},)gold"
    R"gold({"type":"text","title":"Rejected short pulses","name":"rejected_pulses"},)gold"
    R"gold({"type":"input","title":"Minimum pulses per sample","name":"min_delta"},)gold"
    R"gold({"type":"input","title":"Maximum pulses per sample","name":"max_delta"},)gold"
    R"gold({"type":"text","title":"Pulse count address","readonly":true,"name":"addr_counter"},)gold"
    R"gold({"type":"text","title":"Saved total address","readonly":true,"name":"addr_reacalc"},)gold"
    R"gold({"type":"input","title":"Save after pulse change","name":"min_delta_to_save"},)gold"
    R"gold({"type":"input","title":"Save idle timeout, s","name":"min_time_to_save"},)gold"
    R"gold({"type":"input","title":"Minimum save interval, s","name":"save_min_s"},)gold"
    R"gold({"type":"input","title":"Maximum unsaved time, s (0 = legacy)","name":"save_max_s"},)gold"
    R"gold({"type":"input","title":"Maximum unsaved pulses (0 = legacy)","name":"save_max_pulses"})gold"
    R"gold(],"title":"test","url":"/counter-4"})gold");
  // Fixed historical JSON order for settings and the four signal rows.
  CounterModule golden(4);
  golden.addr_counter="mwater/pulses";
  golden.addr_reacalc="mwater/total";
  golden.addr_rate="mwater/rate";
  golden.addr_rate_raw="mwater/raw";
  golden._count=42;
  golden.value_loaded=true;
  golden.reacalc=3.5;
  golden.rate=1.25;
  golden.rate_raw=2.5;
  golden.rate_average=1.5;
  golden._rejected_pulses=2;
  golden.rate_unit="L/min";
  assert(golden.save());
  assert(config==R"({"interval":3,"division":1,"rate_division":1,"average_samples":1,"min_delta":0,"max_delta":1000,"min_delta_to_save":1000,"min_time_to_save":10,"save_min_s":0,"save_max_s":0,"save_max_pulses":0,"addr_counter":"mwater/pulses","addr_reacalc":"mwater/total","addr_rate":"mwater/rate","addr_rate_raw":"mwater/raw"})");
  server.verb=0;
  assert(golden.config_http("/counter-4") && server.status==200);
  assert(server.response==R"({"title":"test","url":"/counter-4","interval":3,"division":1,"rate_division":1,"average_samples":1,"min_delta":0,"max_delta":1000,"min_delta_to_save":1000,"min_time_to_save":10,"save_min_s":0,"save_max_s":0,"save_max_pulses":0,"addr_counter":"mwater/pulses","addr_reacalc":"mwater/total","count":42,"reacalc":3.5,"rate_raw":2.5,"rate_average":1.5,"rate":1.25,"rejected_pulses":2})");
  DynamicJsonDocument catalog(2048);
  golden.val(catalog);
  std::string catalogText;
  serializeJson(catalog,catalogText);
  assert(catalogText==R"([{"title":"test","href":"/#counter-4","data":[{"code":"counter-4.counter","title":"test pulses since boot","type":"in.analog","val":42,"mqtt":"mwater/pulses"},{"code":"counter-4.reacalc","title":"test saved total","type":"in.analog","val":3.5,"mqtt":"mwater/total"},{"code":"counter-4.rate","title":"test average","type":"in.analog","val":1.25,"unit":"L/min","mqtt":"mwater/rate"},{"code":"counter-4.rate_raw","title":"test raw CPM","type":"in.analog","val":2.5,"unit":"CPM","mqtt":"mwater/raw"}]}])");
  server.verb=HTTP_POST;

  c.init();
  auto request=[&](int status){
    assert(c.config_http("/counter-4") && server.status==status);
  };
  server.fields={{"interval","3"},{"division","1"},{"save_min_s","60"},
                 {"save_max_s","600"},{"save_max_pulses","120"},{"max_delta","1000"}};
  request(200);
  for(auto bad: {"257","0","31","-1","x","1x"}){
    server.fields["average_samples"]=bad;
    request(400);
  }
  server.fields["average_samples"]="30";
  request(200);
  assert(c.average_samples==30);
  server.fields.erase("average_samples");
  CounterModule reload(4);
  assert(reload.load() && reload.use_limits && reload.save_min_s==60 &&
         reload.save_max_s==600 && reload.save_max_pulses==120);
  config=R"({"save_min_s":0,"save_max_s":-1,"save_max_pulses":3})";
  assert(reload.load() && !reload.use_limits);
  config=R"({"interval":10})";
  assert(reload.load() && !reload.use_limits && reload.interval==10);
  for(auto bad: {"0","x","2x","-1","2147483648"}){
    server.fields["save_max_s"]=bad;
    request(400);
  }
  server.fields["save_max_s"]="600";
  server.fields["division"]="2";
  c._count=3;
  request(409);
  now_ms=3000;
  c.sensor();
  assert(c.pending==3 && c.reacalc==3);
  request(200);
  assert(c.primary==3 && !c.pending && c.division==2);
  server.fields["reculc_set"]="invalid";
  request(400);
  now_ms+=3000;
  c._count+=2;
  c.sensor();
  assert(c.pending==2 && c.reacalc==4);
  server.fields["reculc_set"]="3";
  fault=OPEN;
  request(500);
  assert(c.pending==2 && c.reacalc==4 && counterRtc[0].format);
  fault=OK;
  request(200);
  assert(!c.pending && c.reacalc==3 && !counterRtc[0].format);
  server.fields.clear();
  int writes=FileFS.writes;
  request(200);
  assert(FileFS.writes==writes);
  DynamicJsonDocument response(4096);
  for (bool loaded : {false, true}) {
    c.value_loaded=loaded;
    request(200);
    assert(!deserializeJson(response,server.response));
    assert(response.containsKey("reacalc") && response["reacalc"].isNull()==!loaded);
    if(loaded) assert(response["reacalc"]==3);
    response.clear();
    c.val(response);
    auto total=response[0]["data"][1];
    assert(total["code"]=="counter-4.reacalc");
    assert(total.containsKey("val") && total["val"].isNull()==!loaded);
    if(loaded) assert(total["val"]==3);
  }
  config=R"({"division":-2})";
  c.division=10;
  assert(c.load() && c.division==10);
  config=R"({"division":0})";
  assert(c.load() && c.division==1);
  server.fields={{"interval","3"},{"division","2"},{"max_delta","1000"},
                 {"min_delta_to_save","10"},{"addr_reacalc","lwater.total"},
                 {"addr_counter","mwater/pulses"},{"reculc_set","16777216.125"}};
  c.addr_reacalc="lwater.total";
  c.addr_counter="mwater/pulses";
  server.fields["addr_counter"]="lwrong";
  request(400);
  assert(c.addr_counter=="mwater/pulses" && c.reacalc!=16777216.125);
  server.fields.erase("addr_counter");
  server.fields.erase("addr_reacalc");
  server.verb=0;
  request(200);
  assert(c.reacalc!=16777216.125);
  server.verb=HTTP_POST;
  request(200);
  assert(c.reacalc==16777216.125 && c.primary==c.reacalc);
  assert(server.response.find("\"reacalc\":16777216.125")!=String::npos);
  now_ms+=3000;
  ++c._count;
  assert(c.sensor() && c.reacalc==16777216.625);
  server.fields.erase("reculc_set");
  server.fields["division"]="1";
  request(200);
  assert(!c.pending && c.primary==16777216.625 && c.division==1);
  response.clear();
  c.val(response);
  std::string values;
  serializeJson(response,values);
  assert(values.find("\"val\":16777216.625")!=String::npos);
  assert(values.find("lwater.total")!=String::npos && values.find("mwater/pulses")!=String::npos);
  assert(values.find("counter-4.reacalc")!=String::npos);
  c.addr_counter="lcounter-4.counter";
  c.addr_reacalc="lcounter-4.reacalc";
  c.addr_rate="lcounter-4.rate";
  c.addr_rate_raw="lcounter-4.rate_raw";
  assert(c.save() && reload.load());
  response.clear();
  reload.val(response);
  JsonArray items=response[0]["data"].as<JsonArray>();
  assert(items.size()==4);
  for (JsonObject item:items)
    assert(item["mqtt"].as<String>()=="l"+item["code"].as<String>());
  std::cout<<"Counter form passed"<<std::endl;
}
'''
    cpp.write_text(code +
                   http + section('bool CounterModule::configJson()', 'static bool counter_parse_total') +
                   section('__attribute__((noinline)) void CounterModule::writeSettings', 'static String counter_total_text') +
                   section('static int counter_limit', 'void CounterModule::haDiscovery(') + form)
    subprocess.run(['g++','-std=c++11','-Wall','-Wextra','-I',str(include),'-I',str(root/'src/base'),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],cwd=tmp,check=True)
