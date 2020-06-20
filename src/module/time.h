#include <WiFiUdp.h>
#include <NTPClient.h>

class TIME_Module : public BaseModule { 
  public:  
    TIME_Module();  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void dataIn(String,String,String,byte);

  private:
    void configJson();
    void load();
    void init();
    boolean save();
    void parseDateTime(String);
    unsigned int parseTime(String,unsigned int);
    unsigned int parseDate(String,unsigned int);
  
    String url="clock";
    String name = "clock";

    byte summer_time = 1;
    byte zone = 2*60;

    String time_addr = "m/clock/time";
    String date_addr = "m/clock/date";
    String set_addr = "m/clock/set";
    String server_url = "ntp.time.in.ua";

    WiFiUDP ntpUDP;
    NTPClient timeClient = NTPClient(ntpUDP);

    unsigned long updateInterval = 60000;
    byte upd = 0;
};

TIME_Module::TIME_Module(){
  configJson();
  load();
  init();
}

void TIME_Module::configJson(){
  File configFile = SPIFFS.open("/pages_base/time.json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonBuffer jsonBuffer;
  JsonObject& JSON = jsonBuffer.parseObject(buf.get());

  JSON["title"]=name;
  JSON["url"]="/"+url;

  addProtocolList(JSON);

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

unsigned int TIME_Module::parseTime(String str,unsigned int t){
  if(str.length()!=8 && str.length()!=5) return t;
  int h=0;
  int m=0;
  int s=0;

  int it=str.indexOf(":");
  if(it!=2)return t;
  h = StringToInt(str.substring(0,2));
  m = StringToInt(str.substring(3,5));
  if(str.length()==8){
    it=str.indexOf(":",3);
    if(it!=5)return t;
    s = StringToInt(str.substring(6,7));
  }
  t = (h*60+m)*60+s;
  return t;
}

unsigned int TIME_Module::parseDate(String str,unsigned int d_){
  if(str.length()!=8 && str.length()!=10) return d_;
  int d=0;
  int m=0;
  int y=0;

  int it=str.indexOf("/");
  if(it!=2)return d_;
  it=str.indexOf("/",3);
  if(it!=5)return d_;

  d = StringToInt(str.substring(0,2));
  m = StringToInt(str.substring(3,5));
  y = StringToInt(str.substring(6));
  if(y<100)y+=2000;
  y-=1970;
  m-=1;
  d-=1;

  byte leap = y%4;
  d_ = y/4*(365*4+1)+(y%4)*365+(leap>2?1:0)+d;
  for(;m>0;m--){
    d_+=timeClient.getDayInMonth(m-1,leap==2);
  }

  return d_;
}

void TIME_Module::parseDateTime(String str){
  timeClient.fixedTime();

  unsigned int t = timeClient.getTimestamp()%86400;
  unsigned int d = timeClient.getTimestamp()/86400;

  str.replace("-", "/");
  int i = str.indexOf(" ");
  int it=str.indexOf(":");
  int id=str.indexOf("/");
  
  if( i > 0){
    if(i>it && i<id){
      t = parseTime(str.substring(0,i),t);
      d = parseDate(str.substring(i+1),d);
    }else if(i<it && i>id){
      t = parseTime(str.substring(i+1),t);
      d = parseDate(str.substring(0,i),d);
    }
    d = d*86400+ t;
    timeClient.setLocalTimeStamp(d);
    return;
  }else if( it > 0){
    t = parseTime(str,t);
    d = d*86400 + t;
    timeClient.setLocalTimeStamp(d);
    return;
  }else if(id > 0){
    d = parseDate(str,d);
    d = d*86400+ t;
    timeClient.setLocalTimeStamp(d);
    return;
  }else{
    d = strtoul(StringToChar(str), 0, 10);
    timeClient.setTimeStamp(d);
    return;
  }
}

void TIME_Module::load(){
  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open Clock config file for reding");
    return;
  }
  
  DynamicJsonBuffer jsonBuffer;

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"Clock read cofig","parseObject() failed");
    return;
  }

  time_addr = root["time_addr"].as<String>();
  date_addr = root["date_addr"].as<String>();
  set_addr = root["set_addr"].as<String>();
  server_url = root["server"].as<String>();
  summer_time = StringToInt(root["summer_time"].as<String>()); 
  if(summer_time>2 or summer_time<0)summer_time = 1;
  zone = StringToInt(root["time_zone"].as<String>());
  updateInterval = StringToInt(root["updateInterval"].as<String>());
}

bool TIME_Module::save(){
  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  root["time_addr"] = time_addr;
  root["date_addr"] = date_addr;
  root["set_addr"]=set_addr; 
  root["summer_time"] = summer_time;
  root["time_zone"] = zone;
  root["server"] = server_url;
  root["updateInterval"]=updateInterval;  

  File configFile = SPIFFS.open("/config/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing"); 
    return false;
  }else{
    root.printTo(configFile);
    configFile.close();
  }

  init();
  return true;
}

void TIME_Module::init(){
  timeClient.setPoolServerName(StringToCharH(server_url));
  timeClient.setUpdateInterval(updateInterval);
  timeClient.hasSammerTime = summer_time;
  timeClient.setTimeOffset(zone);

  if(wifiMulti.run()== WL_CONNECTED){
    timeClient.forceUpdate();
  }
}

void TIME_Module::loop(){
  if(wifiMulti.run()== WL_CONNECTED){
    timeClient.update();
  }

  upd++;
  if(upd>=T_PERIOD){
    upd=0;
    timeClient.fixedTime();

    String t = timeClient.getFormattedTime();
    ModelSetLocalStart(url+".time",t);
    pub_value(time_addr,t);
  
    String d = timeClient.getFormattedDate();
    ModelSetLocalStart(url+".date",d);
    pub_value(date_addr,d);

    timeClient.update();
  }
}

void TIME_Module::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool TIME_Module::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("summer_time")){
    time_addr = server.arg("time_addr");
    date_addr = server.arg("date_addr");
    set_addr = server.arg("set_addr");
    server_url = server.arg("server");
    summer_time = StringToInt(server.arg("summer_time"));
    if(summer_time>2 or summer_time<0)summer_time = 1;
    zone = StringToInt(server.arg("time_zone"));
    updateInterval = StringToInt(server.arg("updateInterval"));
  }

  if (server.hasArg("set") && server.arg("set")!=""){
    parseDateTime(server.arg("set"));
  }

  //задаем параметры с хначениями в массив
  root["time"] = timeClient.getFormattedTime();
  root["time_addr"] = time_addr;
  root["date"] = timeClient.getFormattedDate();
  root["date_addr"] = date_addr;
  root["set"]="";
  root["set_addr"]=set_addr; 
  root["summer_time"] = summer_time;
  root["time_zone"] = zone;
  root["server"] = server_url;
  root["updateInterval"]=updateInterval;

  if (server.hasArg("summer_time")){
    if(save()){
      root["msg"]="Data updated.";   
    }else{
      root["err"]="Data updated error.";
    }
  }

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void TIME_Module::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;

  timeClient.fixedTime();
  
  JsonArray& array2=data.createNestedArray("data");
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".time";
    data["type"]="in.text";
    data["val"]=timeClient.getFormattedTime();
    data["mqtt"]=time_addr;
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".date";
    data["type"]="in.text";
    data["val"]=timeClient.getFormattedDate();  
    data["mqtt"]=date_addr;
  }
}

void TIME_Module::dataIn(String addr,String val,String addr08,byte j){
  if(addr == set_addr){
    parseDateTime(val);
    return;
  }  
}

void TIME_Model_init() {
  addModel(new TIME_Module());
}