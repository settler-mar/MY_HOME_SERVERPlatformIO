"""Actual Servo settings and synchronous local feedback with RAM FS and host driver."""
import argparse
from test_pca9685_settings import ROOT, run

common=r'''
const String path="/config/servo-12.json", url="/servo-12";
const String legacy=R"JSON({"mqtt_d":"m/legacy/d","mqtt_analog":"m/legacy/analog","mode":0,"invert":0,"min_val":10,"max_val":170})JSON";
DynamicJsonDocument response(4096);
void setup(const String& cfg=legacy) {
  disk.clear(); if(!cfg.empty()) disk[path]=cfg;
  disk["/pages_base/servo.json"]=String(schema)+char(0); // old generator deserializes unbounded char buffer
  feedbackTarget=nullptr; feedbackAlias=false; remembered.clear(); localEvents.clear(); driverEvents.clear();
}
void request(ServoModel& d,Method method,std::initializer_list<std::pair<String,String>> fields,int status=200){
  server.verb=method; server.fields=fields; server.status=0;
  assert(d.config_http(url));
  if(server.status!=status) std::cerr<<"Expected "<<status<<" got "<<server.status<<" "<<server.body<<'\n';
  assert(server.status==status && !deserializeJson(response,server.body));
}
void command(ServoModel& d,const String& address,const String& value){BaseModule& base=d;base.dataIn(address,value);}
'''
baseline=r'''
int main(){
  setup(); ServoModel d(12); unsigned n=writes, refresh=refreshes;
  request(d,HTTP_GET,{{"id","pin"},{"invert","1"}});
  bool getOK=writes==n && refreshes==refresh;
  std::cout<<"GET writes="<<writes-n<<" refresh="<<refreshes-refresh<<"\n";
  request(d,HTTP_POST,{{"id","pin"},{"mode","0"},{"invert","1"}});
  bool invertOK=d.invert==1 && d.mqtt_d=="m/legacy/d";
  std::cout<<"POST invert="<<int(d.invert)<<" route preserved="<<(d.mqtt_d=="m/legacy/d")<<"\n";
  setup(); ServoModel echo(12); driverEvents.clear(); feedbackTarget=&echo;
  command(echo,"m/legacy/analog","200");
  unsigned writesNow=0; for(auto& e:driverEvents) if(e.first=="write") writesNow++;
  std::cout<<"Synchronous echo driver writes="<<writesNow<<" expected 1\n";
  return getOK && invertOK && writesNow==1 ? 0:1;
}
'''
checks=r'''

void get(ServoModel& d){request(d,HTTP_GET,{});}
void checkSettings(int mode,int invert,int lo,int hi,const String& analog="m/legacy/analog",const String& digital="m/legacy/d") {
  assert(response["mode"]==mode && response["invert"]==invert && response["min_val"]==lo && response["max_val"]==hi);
  assert(response["mqtt_analog"]==analog && response["mqtt_d"]==digital);
}
void settingsTest(){
  setup();ServoModel d(12);driverEvents.clear();auto before=disk[path];unsigned n=writes,refresh=refreshes;
  request(d,HTTP_GET,{{"id","pin"},{"mode","1"},{"mqtt_d","m/new/d"}});checkSettings(0,0,10,170);
  assert(disk[path]==before && writes==n && refreshes==refresh && driverEvents.empty());
  request(d,HTTP_POST,{{"invert","1"}});checkSettings(0,1,10,170);assert(writes==n+1);
  n=writes;request(d,HTTP_POST,{{"invert","1"}});assert(writes==n);
  request(d,HTTP_POST,{{"mode","1"}});checkSettings(1,1,10,170);
  request(d,HTTP_POST,{{"min_val","0"},{"max_val","180"}});checkSettings(1,1,0,180);
  request(d,HTTP_POST,{{"mqtt_analog","m/next/analog"}});checkSettings(1,1,0,180,"m/next/analog");
  assert(refreshes==refresh+1 && driverEvents.empty());
  request(d,HTTP_POST,{{"id","pin"}});checkSettings(1,1,0,180,"m/next/analog");
  ServoModel reloaded(12);get(reloaded);checkSettings(1,1,0,180,"m/next/analog");
  setup();ServoModel pages(12);DynamicJsonDocument schema(4096);assert(loadJsonFile("/pages/servo-12.json",schema));
  bool hasAnalog=false,hasDigital=false;
  for(JsonVariantConst field:schema["data"].as<JsonArrayConst>()){
    if(field["name"]=="mqtt_analog")hasAnalog=true;
    if(field["name"]=="mqtt_d")hasDigital=true;
  }
  assert(hasAnalog && hasDigital);
  setup("");ServoModel missing(12);get(missing);checkSettings(0,0,0,180,"","");
  setup(R"({"mode":0,"min_val":10})");ServoModel partial(12);get(partial);checkSettings(0,0,10,180,"","");
}
void malformedTest(){
  setup();ServoModel d(12);driverEvents.clear();auto before=disk[path];unsigned n=writes,refresh=refreshes;
  for(String name:{"mode","invert"})for(String val:{"-1","2","256","1x","","1.0"})request(d,HTTP_POST,{{name,val}},400);
  for(String name:{"min_val","max_val"})for(String val:{"-1","181","65536","1e2","1.5","nan"})request(d,HTTP_POST,{{name,val}},400);
  request(d,HTTP_POST,{{"min_val","171"}},400);request(d,HTTP_POST,{{"max_val","9"}},400);
  request(d,HTTP_POST,{{"invert","1"},{"invert","0"}},400);
  request(d,HTTP_POST,{{"mqtt_d",std::string(3000,'x')}},500);
  request(d,HTTP_POST,{{"mqtt_analog",std::string("m/x\0y",5)}},400);
  request(d,HTTP_POST,{{"mqtt_d","m/legacy/analog"}},400);
  for(String addr:{"lservo-12.analog","eservo-12:servo-12.analog","e/servo-12:servo-12.analog"})request(d,HTTP_POST,{{"mqtt_d",addr}},400);
  assert(writes==n && disk[path]==before && refreshes==refresh && driverEvents.empty());
  // Equal limits are valid: exact fixed position (no division).
  request(d,HTTP_POST,{{"min_val","90"},{"max_val","90"}});checkSettings(0,0,90,90);
}
void faultsTest(){
  setup();ServoModel d(12);driverEvents.clear();auto before=disk[path];unsigned n=writes,refresh=refreshes;
  shortResponse=true;request(d,HTTP_POST,{{"mqtt_analog","m/new"}},500);shortResponse=false;
  assert(writes==n && disk[path]==before);
  failOpen=true;request(d,HTTP_POST,{{"invert","1"}},500);failOpen=false;
  full=true;request(d,HTTP_POST,{{"invert","1"}},500);full=false;
  corrupt=true;request(d,HTTP_POST,{{"invert","1"}},500);corrupt=false;
  for(int i:{1,2}){failRename=renames+i;request(d,HTTP_POST,{{"invert","1"}},500);failRename=0;assert(disk[path]==before);}
  get(d);checkSettings(0,0,10,170);assert(disk[path]==before && refreshes==refresh && driverEvents.empty());
  request(d,HTTP_POST,{{"invert","1"}});get(d);checkSettings(0,1,10,170);auto backup=disk[path+".bak"];
  disk[path]="!";ServoModel recovered(12);driverEvents.clear();get(recovered);checkSettings(0,0,10,170);
  request(recovered,HTTP_POST,{{"invert","0"}});assert(disk[path]!="!" && disk[path+".bak"]==backup && driverEvents.empty());
  setup("!");disk[path+".bak"]="?";ServoModel invalid(12);assert(driverEvents.empty());
  request(invalid,HTTP_GET,{},409);request(invalid,HTTP_POST,{{"invert","1"}},409);
  command(invalid,"lservo-12.analog","100");assert(driverEvents.empty());
  command(invalid,"lservo-12.d","0");assert(driverEvents==std::vector<Event>({{"detach",0}}));
  for(String cfg:{R"({"mode":2})",R"({"invert":256})",R"({"min_val":181})",R"({"min_val":150,"max_val":100})"}) {
    setup(cfg);ServoModel invalidStored(12);assert(driverEvents.empty());
    request(invalidStored,HTTP_GET,{},409);request(invalidStored,HTTP_POST,{{"mode","0"}},409);
    command(invalidStored,"lservo-12.analog","100");assert(driverEvents.empty() && disk[path]==cfg);
  }
}
void runtimeTest(){
  setup();ServoModel d(12);driverEvents.clear();feedbackTarget=&d;
  request(d,HTTP_POST,{{"mode","1"},{"invert","1"}});assert(driverEvents.empty());
  for(int i=0;i<6;i++)d.loop();assert(driverEvents.empty());
  command(d,"m/legacy/analog","200");
  assert(d.st && d.value==170 && driverEvents==std::vector<Event>({{"attach",12},{"write",10}}));
  assert(localEvents==std::vector<Event>({{"servo-12.analog",170},{"servo-12.d",255}}));
  request(d,HTTP_POST,{{"mode","0"}},409);
  request(d,HTTP_POST,{{"invert","0"}},409);
  request(d,HTTP_POST,{{"min_val","0"}},409);
  request(d,HTTP_POST,{{"mqtt_d","m/new"}},409);
  assert(driverEvents.size()==2);
  d.loop();d.loop();assert(driverEvents.size()==2);d.loop();assert(!d.st && driverEvents.size()==3 && driverEvents.back()==Event("detach",0));
  for(int i=0;i<6;i++)d.loop();assert(driverEvents.size()==3);
  auto n=driverEvents.size();
  for(String bad:{"","nan","-1","65536","1x"}){
    command(d,"m/legacy/analog",bad);command(d,"m/legacy/d",bad);
  }
  command(d,"","255");command(d,"unknown","255");assert(driverEvents.size()==n);
  command(d,"m/legacy/d","255");assert(d.st && driverEvents.size()==n+2);
  command(d,"lservo-12.d","0");assert(!d.st && driverEvents.size()==n+3);
  request(d,HTTP_POST,{{"mqtt_analog",""},{"mqtt_d",""}});get(d);checkSettings(1,1,10,170,"","");
  n=driverEvents.size();command(d,"","255");assert(driverEvents.size()==n);
  setup(R"({"mqtt_analog":"lservo-12.d","mqtt_d":"lservo-12.d","mode":0,"invert":0,"min_val":0,"max_val":180})");
  ServoModel alias(12);feedbackTarget=&alias;feedbackAlias=true;driverEvents.clear();
  dispatch(alias,"eservo-12:servo-12.analog","90");assert(alias.st && driverEvents.size()==2);
  dispatch(alias,"e/servo-12:servo-12.d","0");assert(!alias.st && driverEvents.size()==3 && driverEvents.back()==Event("detach",0));
  feedbackTarget=nullptr;
}
int main(){settingsTest();malformedTest();faultsTest();runtimeTest();std::cout<<"PASS: Servo settings, ranges, recovery, active guards, feedback and timers\n";}
'''
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--baseline',action='store_true');args=p.parse_args()
    for mqtt in (True,False):
        run(ROOT/'src/module/servo.h',ROOT/'data/pages_base/servo.json',common,baseline if args.baseline else checks,mqtt)
