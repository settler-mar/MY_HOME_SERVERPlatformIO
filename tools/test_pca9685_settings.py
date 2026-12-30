"""Actual PCA9685 settings and driver dispatch against RAM FS. No hardware/network."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from test_settings_storage import ROOT, base, host, part

fixture = r'''
#include "signal_address.h"
using word = uint16_t;
using byte = uint8_t;
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define pulse_perion 3
#define PCA9685_ADDR {0x40}
#define SERVO_PINS {12}
String PrintBytes(byte n) { char buf[3]; snprintf(buf,sizeof(buf),"%02x",n); return buf; }
String str(const String& s) { return s; }
String str(const char* s) { return std::string(s); }
template<class T> String str(T v) { return std::to_string(v); }
#define String(v) str(v)
long StringToInt(const String& s) { return strtol(s.c_str(),nullptr,10); }
word StringToWord(const String& s) { word n=0; for(char c:s) {if(c<'0'||c>'9') break; n=n*10+c-'0';} return n; }
template<class T> long StringToInt(T v) { return StringToInt(v.template as<String>()); }
template<class T> word StringToWord(T v) { return StringToWord(v.template as<String>()); }
byte isTrue(const String& s) { return StringToInt(s)>0; }
#define mapW(x,in_min,in_max,out_min,out_max) (((x)-(in_min))*((out_max)-(out_min))/((in_max)-(in_min))+(out_min))
bool operator==(const String& text,const SignalAddress& addr) { return addr.matches(text); }
bool operator!=(const String& text,const SignalAddress& addr) { return !addr.matches(text); }
using Event=std::pair<String,int>;
std::vector<Event> localEvents, driverEvents;
std::map<String,int> remembered;
unsigned refreshes=0;
struct MqttTopicSet {
  std::vector<String> values;
  void add(const SignalAddress& a,const char* suffix="") {if(a.route()==SignalAddress::Route::Mqtt) values.push_back(a.text()+suffix);}
};
struct BaseModule {
  String name,url;
  virtual void dataIn(const String&,const String&) {}
  virtual void dataIn(const String&,const String&,const String&,byte) {}
  virtual void collectMqtt(MqttTopicSet&) {}
};
BaseModule* feedbackTarget=nullptr;
bool feedbackAlias=false;
void dispatch(BaseModule& model,String address,const String& value) {
  if (address.empty()) return;
  if (address[0]=='e') {
    size_t begin=address[1]=='/' ? 2 : 1, colon=address.find(':');
    if(colon==String::npos || address.substr(begin,colon-begin)!=model.url) return;
    address="l"+address.substr(colon+1);
  }
  size_t index=address.rfind('.');
  if(index!=String::npos && index+1<address.length() && address.find_first_not_of("0123456789",index+1)==String::npos)
    model.dataIn(address,value,address.substr(0,index),byte(StringToInt(address.substr(index+1))));
  else model.dataIn(address,value);
}
void addModel(BaseModule*) {}
void mqttRequestTopics() {refreshes++;}
template<class... T> void to_debug(int,T...) {}
void ModelSetLocalStart(const String& address,int value) {
  auto it=remembered.find(address);
  if(it!=remembered.end() && it->second==value) return;
  remembered[address]=value;
  localEvents.emplace_back(address,value);
  if(!feedbackTarget || localEvents.size()>32) return;
  // Same normalized address as a synchronous MODULE2MODULE self alias.
  dispatch(*feedbackTarget, feedbackAlias ? "e/"+feedbackTarget->url+":"+address : "l"+address, String(value));
}
struct PCA9685 {
  void resetDevices() {}
  void init(int) {}
  void setPWMFrequency(int) {}
  void setChannelPWM(int i,int v) {driverEvents.emplace_back(String(i),v);}
};
struct WireStub { void beginTransmission(int) {} int endTransmission(){return 0;} } Wire;
struct Servo {
  void attach(int p){driverEvents.emplace_back("attach",p);}
  void detach(){driverEvents.emplace_back("detach",0);}
  void write(int v){driverEvents.emplace_back("write",v);}
};
enum Method{HTTP_GET,HTTP_POST};
struct Request {
  Method verb=HTTP_GET;
  std::vector<std::pair<String,String>> fields;
  String body;
  int status=0;
  Method method(){return verb;}
  int args(){return fields.size();}
  String argName(int i){return fields.at(i).first;}
  String arg(int i){return fields.at(i).second;}
  String arg(const String& key){for(const auto& f:fields) if(f.first==key)return f.second;return "";}
  bool hasArg(const String& key){for(const auto& f:fields)if(f.first==key)return true;return false;}
  void send(int code,const char*,const String& data){status=code;body=data;}
} server;
void removeItemByName(JsonVariant,const char*){} // old firmware uses this only without MQTT
bool shortResponse=false;
template<class... Args> size_t serializeModelJson(Args&&... args) {return serializeJson(std::forward<Args>(args)...);}
size_t serializeModelJson(DynamicJsonDocument& doc,String& out) {
  size_t size=serializeJson(doc,out);
  if(shortResponse && size){out.resize(out.size()-1);return size-1;}
  return size;
}
#define serializeJson serializeModelJson
'''
common = r'''
const String path="/config/pca9685-40.json", url="/pca9685-40";
const String legacy=R"JSON({"mqtt_d":"m/legacy/d","mqtt_analog":"m/legacy/analog","mode":32769,"type":[1,2,3,4,5,6,7,0,0,0,0,0,0,0,0,1]})JSON";
DynamicJsonDocument response(4096);
void setup(const String& cfg=legacy) {
  disk.clear(); if(!cfg.empty()) disk[path]=cfg;
  disk["/pages_base/pca9685.json"]=String(schema)+char(0); // old generator deserializes unbounded char buffer
  feedbackTarget=nullptr; feedbackAlias=false; remembered.clear(); localEvents.clear(); driverEvents.clear();
}
void request(PCA9685Model& d,Method method,std::initializer_list<std::pair<String,String>> fields,int status=200){
  server.verb=method; server.fields=fields; server.status=0;
  assert(d.config_http(url));
  if(server.status!=status) std::cerr<<"Expected "<<status<<" got "<<server.status<<" "<<server.body<<'\n';
  assert(server.status==status && !deserializeJson(response,server.body));
}
void command(PCA9685Model& d,const String& prefix,const String& value,byte i){
  BaseModule& base=d; base.dataIn(prefix+"."+String(i),value,prefix,i);
}
'''
baseline = r'''
int main(){
  setup(); PCA9685Model d(0x40);
  // GET must not change either runtime level or storage.
  command(d,"lpca9685-40.analog","100",1); word level=d.level[1];
  driverEvents.clear(); localEvents.clear(); unsigned n=writes, refresh=refreshes;
  request(d,HTTP_GET,{});
  bool levelOK=d.level[1]==level;
  request(d,HTTP_GET,{{"id","64"},{"mqtt_analog","m/new"}});
  bool writeOK=writes==n && refreshes==refresh;
  std::cout<<"GET preserved level="<<levelOK<<" writes="<<writes-n<<" refresh="<<refreshes-refresh<<"\n";
  setup(); PCA9685Model off(0x40);
  bool offOK=driverEvents.size()==16 && driverEvents[0].second==4095 && driverEvents[6].second==4095;
  std::cout<<"OFF boot level="<<driverEvents[0].second<<" expected 4095\n";
  return levelOK && writeOK && offOK ? 0:1;
}
'''
checks = r'''

void get(PCA9685Model& d){request(d,HTTP_GET,{});}
void checkSettings(int m,const String& analog="m/legacy/analog",const String& digital="m/legacy/d") {
  assert(response["mode"]==m && response["mqtt_analog"]==analog && response["mqtt_d"]==digital);
  assert(response["type"].size()==16 && response["type_type"].size()==16);
}
void directPost(PCA9685Model& d,int code){
  server.verb=HTTP_POST;server.status=0;assert(d.config_http(url));
  if(server.status!=code)std::cerr<<"POST expected "<<code<<" got "<<server.status<<'\n';
  assert(server.status==code && !deserializeJson(response,server.body));
}
void settingsTest(){
  setup();PCA9685Model d(0x40); driverEvents.clear();
  DynamicJsonDocument schema(4096);assert(loadJsonFile("/pages/pca9685-40.json",schema));
  unsigned n=writes, refresh=refreshes; auto before=disk[path];
  request(d,HTTP_GET,{{"id","64"},{"mqtt_analog","m/wrong"},{"mode","2"}});
  checkSettings(32769); assert(response["type"][0]==1 && response["type"][6]==7);
  assert(disk[path]==before && writes==n && refreshes==refresh && driverEvents.empty());
  request(d,HTTP_POST,{{"mode","0"}});checkSettings(0);assert(disk[path]!=before && writes==n+1);
  assert(refreshes==refresh && driverEvents.empty() && response["type"][0]==1);
  n=writes; request(d,HTTP_POST,{{"mode","0"}});assert(writes==n);
  request(d,HTTP_POST,{{"type_mode","32769"}});checkSettings(32769);
  request(d,HTTP_POST,{{"type_mode[]","1"},{"type_mode[]","32768"},{"type_mode[]",""}});assert(response["mode"]==32769);
  request(d,HTTP_POST,{{"type_mode[]","0"}});checkSettings(0);
  request(d,HTTP_POST,{{"mqtt_d","m/changed/d"}});checkSettings(0,"m/legacy/analog","m/changed/d");assert(refreshes==refresh+1);
  request(d,HTTP_POST,{{"id","64"}});checkSettings(0,"m/legacy/analog","m/changed/d");
  server.fields.clear();for(int i=0;i<16;i++)server.fields.push_back({"type_type[]","0"});directPost(d,200);
  for(int i=0;i<16;i++)assert(response["type_type"][i]==0 && d.type[i]==0);
  n=writes;before=disk[path];directPost(d,200);assert(writes==n && disk[path]==before);
  server.fields.resize(15);directPost(d,400);assert(writes==n);
  server.fields.resize(17,{"type_type[]","0"});directPost(d,400);
  server.fields.resize(256,{"type_type[]","0"});directPost(d,400);assert(writes==n);
  server.fields.resize(256,{"ignored","0"});for(auto& field:server.fields) field={"ignored","0"};
  server.fields.push_back({"mode","1"});directPost(d,200);assert(response["mode"]==1);
  assert(driverEvents.empty() && localEvents.empty());
  PCA9685Model reloaded(0x40);get(reloaded);checkSettings(1,"m/legacy/analog","m/changed/d");
  for(int i=0;i<16;i++)assert(response["type_type"][i]==0);
  setup("");PCA9685Model missing(0x40);get(missing);checkSettings(0,"","");
  setup(R"({"mqtt_analog":"/home/pca9685-40/analog","mqtt_d":"m/workshop/pca"})");
  PCA9685Model factoryRoute(0x40);get(factoryRoute);checkSettings(0,"","m/workshop/pca");
  setup(R"({"mqtt_d":"/raw/d","type":[1]})");PCA9685Model partial(0x40);get(partial);checkSettings(0,"","/raw/d");
  assert(response["type_type"][0]==1 && response["type_type"][15]==0);
}
void malformedTest(){
  setup(); PCA9685Model d(0x40); driverEvents.clear(); auto before=disk[path]; unsigned n=writes, refresh=refreshes;
  for(String val:{"-1","65536","1.0","1x","","42949672960"})request(d,HTTP_POST,{{"mode",val}},400);
  request(d,HTTP_POST,{{"mode","0"},{"type_mode","0"}},400);
  request(d,HTTP_POST,{{"mode","0"},{"type_mode[]","1"}},400);
  request(d,HTTP_POST,{{"type_mode[]","3"}},400);
  request(d,HTTP_POST,{{"type_mode[]","1"},{"type_mode[]","1"}},400);
  request(d,HTTP_POST,{{"type_mode[]","65536"}},400);
  request(d,HTTP_POST,{{"mqtt_d","m/one"},{"mqtt_d","m/two"}},400);
  request(d,HTTP_POST,{{"mqtt_d",std::string(3000,'x')}},500);
  request(d,HTTP_POST,{{"mqtt_d",std::string("m/x\0y",5)}},400);
  request(d,HTTP_POST,{{"mqtt_d","m/legacy/analog"}},400);
  for(String prefix:{"lpca9685-40.analog","epca9685-40:pca9685-40.analog","e/pca9685-40:pca9685-40.analog"})
    request(d,HTTP_POST,{{"mqtt_d",prefix}},400);
  for(String bad:{"8","-1","0.1","1foo",""}) {
    server.fields.clear(); for(int i=0;i<16;i++)server.fields.push_back({"type_type[]",i==15?bad:"0"});directPost(d,400);
  }
  assert(disk[path]==before && writes==n && refreshes==refresh && driverEvents.empty() && localEvents.empty());
}
void faultsTest(){
  setup();PCA9685Model d(0x40);driverEvents.clear();auto before=disk[path];unsigned n=writes,refresh=refreshes;
  shortResponse=true;request(d,HTTP_POST,{{"mqtt_analog","m/new"}},500);shortResponse=false;
  assert(writes==n && disk[path]==before);
  failOpen=true;request(d,HTTP_POST,{{"mode","1"}},500);failOpen=false;
  full=true;request(d,HTTP_POST,{{"mode","1"}},500);full=false;
  corrupt=true;request(d,HTTP_POST,{{"mode","1"}},500);corrupt=false;
  for(int i:{1,2}){failRename=renames+i;request(d,HTTP_POST,{{"mode","1"}},500);failRename=0;assert(disk[path]==before);}
  get(d);checkSettings(32769);assert(disk[path]==before && refreshes==refresh && driverEvents.empty());
  request(d,HTTP_POST,{{"mode","0"}});get(d);checkSettings(0);auto backup=disk[path+".bak"];
  disk[path]="!";PCA9685Model recovered(0x40);driverEvents.clear();get(recovered);checkSettings(32769);
  request(recovered,HTTP_POST,{{"mode","32769"}});assert(disk[path]!="!" && disk[path+".bak"]==backup && driverEvents.empty());
  setup("!");disk[path+".bak"]="?";PCA9685Model bad(0x40);assert(driverEvents.empty());
  request(bad,HTTP_GET,{},409);request(bad,HTTP_POST,{{"mode","0"}},409);
  command(bad,"lpca9685-40.analog","100",1);assert(driverEvents.empty());
  command(bad,"lpca9685-40.d","0",1);assert(driverEvents.size()==1 && driverEvents.back().second==0);
  for(String cfg:{R"({"type":[8]})",R"({"mode":65536})",R"({"type":[0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]})"}) {
    setup(cfg);PCA9685Model invalid(0x40);assert(driverEvents.empty());
    request(invalid,HTTP_GET,{},409);request(invalid,HTTP_POST,{{"mode","0"}},409);
    command(invalid,"lpca9685-40.analog","100",0);assert(driverEvents.empty() && disk[path]==cfg);
  }
}
void runtimeTest(){
  setup();PCA9685Model d(0x40);driverEvents.clear();localEvents.clear();remembered.clear();feedbackTarget=&d;
  for(int i=0;i<6;i++)d.loop();assert(driverEvents.empty());
  command(d,"m/legacy/analog","100",0);assert(driverEvents.size()==1 && d.state==1);
  auto level=d.level[0];assert(level==3995 && driverEvents.back().second==3995);
  get(d);assert(d.level[0]==level && driverEvents.size()==1);
  request(d,HTTP_POST,{{"mode","0"}},409);
  request(d,HTTP_POST,{{"mqtt_d","m/new"}},409);
  server.fields.clear();for(int i=0;i<16;i++)server.fields.push_back({"type_type[]","0"});directPost(d,409);
  assert(driverEvents.size()==1);
  d.loop();d.loop();assert(driverEvents.size()==1); d.loop();assert(d.state==0 && driverEvents.size()==2 && driverEvents.back().second==4095);
  for(int i=0;i<9;i++)d.loop();assert(driverEvents.size()==2);
  // The same explicit value after OFF must activate exactly once.
  command(d,"m/legacy/analog","100",0);assert(driverEvents.size()==3 && d.state==1);
  command(d,"lpca9685-40.d","0",0);assert(d.state==0 && driverEvents.size()==4 && driverEvents.back().second==4095);
  auto n=driverEvents.size();
  for(String bad:{"","nan","-1","65536","1x"}){
    command(d,"m/legacy/analog",bad,0);command(d,"m/legacy/d",bad,0);
  }
  command(d,"", "255",0);command(d,"unknown","255",0);command(d,"m/legacy/d","255",16);assert(driverEvents.size()==n);
  request(d,HTTP_POST,{{"mqtt_analog",""},{"mqtt_d",""}});get(d);checkSettings(32769,"","");
  DynamicJsonDocument catalog(16384);catalog.to<JsonArray>();d.val(catalog);for(JsonVariantConst row:catalog[0]["data"].as<JsonArrayConst>())assert(!row.containsKey("mqtt"));
  command(d,"","255",0);assert(driverEvents.size()==n);
  // Legacy ambiguous shared route: ambiguous ON ignored; canonical OFF always works.
  setup(R"({"mqtt_analog":"lpca9685-40.d","mqtt_d":"lpca9685-40.d","type":[1],"mode":0})");
  PCA9685Model alias(0x40);driverEvents.clear();feedbackTarget=&alias;
  command(alias,"lpca9685-40.analog","100",0);assert(alias.state==1 && driverEvents.size()==1);
  command(alias,"lpca9685-40.d","0",0);assert(alias.state==0 && driverEvents.size()==2 && driverEvents.back().second==4095);
  feedbackTarget=nullptr;
}

void portMatrixTest(){
  setup(R"({"mqtt_analog":"m/legacy/analog","mqtt_d":"m/legacy/d","mode":0,"type":[0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]})");
  PCA9685Model model(0x40);driverEvents.clear();feedbackTarget=&model;
  auto catalogue=[&](){
    DynamicJsonDocument root(16384);root.to<JsonArray>();model.val(root);assert(!root.overflowed());
    auto rows=root[0]["data"].as<JsonArrayConst>();assert(rows.size()==32);
    for(unsigned j=0;j<16;j++){
      bool on=model.state&(word(1)<<j);
      assert(rows[j]["code"].as<String>()==model.url+".d."+String(j));
      assert(rows[j]["val"]==(on?255:0));
      assert(rows[j+16]["code"].as<String>()==model.url+".analog."+String(j));
      assert(rows[j+16]["val"]==(on?model.level[j]:0));
      assert(rows[j]["mqtt"].as<String>()=="m/legacy/d/"+String(j));
      assert(rows[j+16]["mqtt"].as<String>()=="m/legacy/analog/"+String(j));
    }
  };
  auto publication=[&](unsigned j,word digital,word analog){
    assert(localEvents==std::vector<Event>({{model.url+".d."+String(j),digital},{model.url+".analog."+String(j),analog}}));
    localEvents.clear();
  };
  catalogue();assert(!model.state);
  for(unsigned j=0;j<16;j++){
    unsigned oldWrites=driverEvents.size();
    feedbackAlias=j%2;
    command(model,"m/legacy/analog","321",j);assert(model.state==(word(1)<<j));publication(j,255,321);
    assert(driverEvents.size()==oldWrites+1 && driverEvents.back()==Event(String(j),321));catalogue();
    dispatch(model,(j%2?"e":"e/")+model.url+":"+model.url+".d."+String(j),"0");
    assert(!model.state);publication(j,0,0);assert(driverEvents.back()==Event(String(j),0));catalogue();
    command(model,"l"+model.url+".d","0",j);assert(localEvents.empty());
  }
  for(unsigned j=0;j<16;j++){
    command(model,"m/legacy/d","255",j);assert(model.state==word((uint32_t(1)<<(j+1))-1));publication(j,255,321);
  }
  assert(model.state==0xffff);catalogue();
  for(unsigned j=0;j<16;j++){
    command(model,"m/legacy/d","0",j);assert(model.state==word(0xffffU<<(j+1)));publication(j,0,0);catalogue();
  }
  assert(!model.state);size_t writesNow=driverEvents.size();
  command(model,"m/legacy/d","255",16);assert(!model.state && localEvents.empty() && driverEvents.size()==writesNow);
  feedbackTarget=nullptr;
}
int main(){settingsTest();malformedTest();faultsTest();runtimeTest();portMatrixTest();std::cout<<"PASS: PCA settings, masks, recovery, active guards, feedback, timers and all 16 ports/catalogue\n";}

'''

def run(module, page, common, cases, mqtt=True):
    source=host.split('#include "storage_status.h"')[0].replace(
        'int(disk[path][pos++])', 'int((unsigned char)disk[path][pos++])').replace(
        '&& path == "/state.tmp"', '&& path.size()>4 && path.substr(path.size()-4)==".tmp"')
    source+=part(base/'config_f.h','inline bool loadJsonFile','\n#endif')
    source+=fixture
    if mqtt: source+='#define MQTT_CLIENT\n'
    source+=f'const char* schema=R"JSON({page.read_text()})JSON";\n'
    text=module.read_text().replace('#include "ServoSmooth.h"','').replace('private:', 'public:', 1)
    source+=text+common+cases
    with TemporaryDirectory() as tmp:
        exe=Path(tmp)/'test'
        subprocess.run(['g++','-std=c++11','-fsanitize=undefined','-fno-sanitize-recover=all','-I',base,
                        '-I',ROOT/'.pio/libdeps/industrial_panel_eth01/ArduinoJson/src','-x','c++','-','-o',exe],
                       input=source,text=True,check=True)
        subprocess.run([exe],cwd=tmp,check=True)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--baseline',action='store_true'); args=p.parse_args()
    for mqtt in (True,False):
        run(ROOT/'src/module/pca9685_.h',ROOT/'data/pages_base/pca9685.json',common,baseline if args.baseline else checks,mqtt)
