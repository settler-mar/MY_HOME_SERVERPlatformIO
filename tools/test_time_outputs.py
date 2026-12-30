"""Проверка выходов часов. HTTP и файл работают в памяти."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
module = (root / 'src/module/time.h').read_text()
include = root / '.pio/libdeps/didgi_clock/ArduinoJson/src'


def section(start, end):
    i = module.index(start)
    return module[i:module.index(end, i)]


host = r'''
#include <ArduinoJson.h>
#include <vector>
#include <cassert>
using byte = uint8_t;
struct String : std::string {
  using std::string::string;
  String(const std::string& s):std::string(s){}
  bool endsWith(const char* s){return length() >= strlen(s) && compare(length()-strlen(s),strlen(s),s)==0;}
  void remove(size_t i){erase(i);}
  String substring(size_t start, size_t end){return substr(start,end-start);}
};
#include "signal_address.h"
#include "address_storage.h"
#define HTTP_POST 1
#define to_debug(...) ((void)0)
#define loadInt(x,key,r) if(r.containsKey(key))x=r[key].as<int>()
#define loadStr(x,key,r) if(r.containsKey(key))x=r[key].as<std::string>()
int StringToInt(String s){return atoi(s.c_str());}
struct {
  int status=0, verb=HTTP_POST;
  std::vector<std::pair<String,String>> fields;
  String response;
  int method(){return verb;}
  int args(){return fields.size();}
  String argName(int i){return fields.at(i).first;}
  String arg(int i){return fields.at(i).second;}
  bool hasArg(String key){for(auto& p:fields) if(p.first==key)return true; return false;}
  String arg(String key){for(auto& p:fields) if(p.first==key)return p.second; return "";}
  void send(int code,const char*,String out){status=code;response=out;}
} server;
String config;
int writes=0; bool failSave=false;
enum StorageGroup { StorageOther };
bool loadJsonFile(const String& path,JsonDocument& doc,bool* recovered){
  assert(path=="/config/clock.json");
  *recovered=false;
  return SignalStore::read(doc,config);
}
bool saveJsonFileAtomic(const String& path,JsonDocument& doc,StorageGroup,bool recovered){
  assert(path=="/config/clock.json" && !recovered);
  if(failSave) return false;
  String packed;
  if(!SignalStore::prepare(doc,packed))return false;
  if(packed!=config){config=packed;++writes;}
  return true;
}
struct {
  void fixedTime(){}
  String getFormattedTime(){return "01:02:03";}
  String getFormattedDate(){return "24/12/2026";}
  unsigned getTimestamp(){return 123;}
  int temp(){return 100;}
} timeClient,rtc;
struct MqttTopicSet {
  std::vector<String> topics;
  void add(const String &s) { if (!s.empty() && s[0]=='m') topics.push_back(s); }
  void add(const SignalAddress &s) { add(s.text()); }
};
struct BaseModule {
  virtual void dataIn(const String&,const String&) {}
  virtual void dataIn(const String&,const String&,const String&,byte) {}
  virtual void dataInSignal(const String &a,const String &v,uint32_t) { dataIn(a,v); }
  BaseModule *next(){return nullptr;}
};
void wdtFeed(){}
struct TIME_Module : BaseModule {
  bool recovered=false;
  bool migrationPending=false;
  String url="clock", name="clock", command;
  void parseDateTime(String s){command=s;}
  void init(){}
  void load();
  bool save(JsonDocument &root);
  bool config_http(String);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);
''' + section('  enum OutputIndex', '  bool recovered') + section('  void collectMqtt(MqttTopicSet &out)', '\n#endif').replace(' override', '') + section('  byte summer_time', '  String old_time_short') + section('  unsigned long updateInterval', '  byte upd,') + '};\n' + section('const TIME_Module::Output TIME_Module::outputs', 'TIME_Module::TIME_Module()')

base_source = (root / 'src/base/base_module.h').read_text()
dispatch_start = base_source.index('void DataSet(BaseModule *model, const String &addr, const String &val_s, const String &addr08, byte j, uint32_t key)')
dispatch_end = base_source.index('void DataSet(BaseModule *model, const String &addr, const String &val_s, const String &addr08, byte j)', dispatch_start)
dispatch = base_source[dispatch_start:dispatch_end]
tests = dispatch + r'''
int main(){
  TIME_Module clock;
  config=R"({"time_addr":"m/old","timestamp_addr":"m/stamp","time_zone":0})";
  clock.load();
  assert(clock.time_addr=="m/old" && clock.zone==0 && clock.date_addr.empty());
  auto request=[&](int status){
    assert(clock.config_http("/clock") && server.status==status);
  };
  request(200);
  DynamicJsonDocument readback(2048);
  assert(!deserializeJson(readback,server.response));
  assert(readback["timestamp_addr"]=="lclock.timestamp");
  assert(readback["set_addr"]=="");
  assert(readback["time_addr"]=="lclock.time" && readback["time_short_addr"]=="lclock.time_sh");
  assert(readback["date_addr"]=="lclock.date" && readback["datetime_addr"]=="lclock.datetime");
#if TIME_C > 0
  assert(readback["temp_addr"]=="lclock.temp" && readback["temp_val"].as<int>()==1);
#else
  assert(!readback.containsKey("temp_addr") && !readback.containsKey("temp_val"));
#endif
  DynamicJsonDocument catalog(2048);
  catalog.to<JsonArray>();
  clock.val(catalog);
  JsonArray outputs=catalog[0]["data"].as<JsonArray>();
  assert(outputs.size()==(TIME_C>1 ? 6 : 5));
  const char* codes[]={"clock.time","clock.time_sh","clock.date","clock.datetime","clock.timestamp","clock.temp"};
  const char* routes[]={"m/old","","","","m/stamp",""};
  for(size_t i=0;i<outputs.size();++i){
    assert(outputs[i]["code"]==codes[i] && outputs[i]["type"]=="in.text");
    if (*routes[i]) assert(outputs[i]["mqtt"]==routes[i]);
    else assert(!outputs[i].containsKey("mqtt"));
  }
  assert(outputs[0]["val"]=="01:02:03" && outputs[1]["val"]=="01:02");
  assert(outputs[2]["val"]=="24/12/2026" && outputs[3]["val"]=="24/12/2026 01:02:03");
  assert(outputs[4]["val"].is<unsigned>() && outputs[4]["val"].as<unsigned>()==123);
#if TIME_C > 1
  assert(outputs[5]["val"].is<int>() && outputs[5]["val"].as<int>()==1);
#endif
  MqttTopicSet topics; clock.collectMqtt(topics);
  assert(topics.topics.empty());
  DataSet(&clock,"m/clock/set","legacy","m",255,0);
  assert(clock.command.empty());
  for(auto key: {"time_addr","time_short_addr","date_addr","datetime_addr","timestamp_addr","temp_addr"}){
    String value=readback[key].as<std::string>();
    if(String(key)=="temp_addr")value=clock.temp_addr;
    server.fields={{"summer_time","0"},{"set_addr","lnew"},{"set","42"},{key,"other"}};
    request(400);
    server.fields.back()={String(key)+"[]",value};
    request(400);
    server.fields.back()={key,value};
    server.fields.push_back({key,value});
    request(400);
    assert(!writes && clock.command.empty() && clock.set_addr.empty() && clock.summer_time==1);
  }
  server.fields={{"summer_time","0"},{"timestamp_addr","lclock.timestamp"},{"set_addr","lnew"},{"set","42"}};
  request(200);
  assert(writes==1 && clock.command=="42");
  TIME_Module saved;
  saved.load();
  assert(saved.set_addr=="lnew" && saved.summer_time==0 && saved.zone==0);
  assert(saved.timestamp_addr=="m/stamp" && saved.time_addr=="m/old");
  assert(saved.server_url=="pool.ntp.org" && saved.updateInterval==60000);
  server.fields={{"summer_time","1"}};
  request(200);
  assert(writes==2 && clock.set_addr=="lnew");
  server.verb=0;
  server.fields={{"summer_time","0"},{"set_addr","lost"}};
  request(200);
  assert(writes==2 && clock.set_addr=="lnew" && clock.summer_time==1);
  server.fields={{"set","55"}};
  request(200);
  assert(clock.command=="55" && writes==2);
  saved.command="";
  DataSet(&saved,"m/clock/set","ignored","m",255,0);
  assert(saved.command.empty());
  topics.topics.clear(); saved.collectMqtt(topics); assert(topics.topics.empty());
  DataSet(&saved,"lnew","new","l",255,0);
  assert(saved.command=="new");
  config=R"({"set_addr":"m/clock/set","time_zone":120,"date_addr":"m/clock/date","legacy_set_mqtt":true})";
  TIME_Module migrated; int before=writes; migrated.load();
  assert(writes==before+1 && migrated.set_addr.empty() && migrated.date_addr.empty());
  TIME_Module reload; reload.load();
  assert(writes==before+1 && reload.set_addr.empty());
  topics.topics.clear(); reload.collectMqtt(topics);
  assert(topics.topics.empty());
  config=R"({"set_addr":"m/clock/set","time_zone":120})";
  failSave=true; TIME_Module fail; before=writes; fail.load();
  assert(writes==before && fail.migrationPending && fail.set_addr.empty());
  server.verb=HTTP_POST; server.fields={{"summer_time","0"},{"set_addr","lother"},{"set","42"}};
  assert(fail.config_http("/clock") && !deserializeJson(readback,server.response));
  assert(fail.command.empty() && fail.set_addr.empty() && fail.summer_time==1);
  assert(writes==before && readback["err"]=="Clock migration not saved.");
  failSave=false; TIME_Module retry; retry.load();
  assert(writes==before+1 && !retry.migrationPending);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / 'clock.cpp'
    exe = Path(tmp) / 'clock'
    source.write_text(host + section('void TIME_Module::load()', '/*\nvoid TIME_Module::printRTC') +
                      section('__attribute__((noinline)) void TIME_Module::writeOutputs', 'void TIME_Model_init') + tests)
    for rtc in (0, 1, 2):
        subprocess.run(['g++', '-std=c++11', '-I', str(include), '-I', root/'src/base', f'-DTIME_C={rtc}',
                        str(source), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
        print(f'TIME_C={rtc} — пройдено')
