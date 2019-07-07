#include <Servo.h>

class ServoModel : public BaseModule { 
  public:  
    ServoModel(uint8_t p,String name_="Servo pin");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void dataIn(String,String);

  private:
    void configJson();
    void set(String);

    void updateOutPin(String);
    void updateOut();
    void updateOutSt(String);

    String baseJson="/pages_base/servo.json";
    uint8_t pin;
    String name;
    String url;
    int value=0;
    int st=0;

    String  mqtt_analog = "";
    String  mqtt_d = "";
    byte  mode=0;
    byte  invert=0;

    word timer=0;

    Servo servo;

    String mqtt;

    #ifdef UN_drebizg
      word last_satate_dreb[UN_drebizg];
      byte last_satate_dreb_cnt=0;
    #endif
};

void ServoModel::configJson(){
  File configFile = SPIFFS.open(baseJson, "r");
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

  #ifndef MQTT_CLIENT
    removeItemByName(JSON["data"],"mqtt_analog");
    removeItemByName(JSON["data"],"mqtt_d");
  #endif

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

ServoModel::ServoModel(uint8_t p,String name_){
  name=name_;
  pin=p;
  url="servo-"+String(pin);

  mode=0;
  invert=0;

  mqtt_analog="/servo_test/analog-"+String(pin);
  mqtt_d="/servo_test/didgital-"+String(pin);
  configJson();

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open Servo config file for reding");
    return;
  }
  
  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"Servo read cofig","parseObject() failed");
  }else{
    mqtt_analog = root["mqtt_analog"].as<String>();
    mqtt_d = root["mqtt_d"].as<String>();
    mode=StringToInt(root["mode"].as<String>());
    invert=StringToInt(root["invert"].as<String>());

    subscribe_value(mqtt_analog);
    subscribe_value(mqtt_d);
  }

  servo.attach(pin);

  to_debug(2,"Servo init",name_);
}

void ServoModel::updateOutPin(String val_s){
  value = StringToWord(val_s);  
  st = 1;
  updateOut();
}


void ServoModel::updateOutSt(String val_s){
  st = isTrue(val_s);
  updateOut();
}

void ServoModel::updateOut(){
  if(!st){
    servo.detach();
    ModelSetLocalStart(url+".d",0);
  }else{
    servo.attach(pin);
    ModelSetLocalStart(url+".analog",value);
    ModelSetLocalStart(url+".d",255);
    timer = 0;
    if(invert){
      servo.write (180-value);
    }else{
      servo.write (value);
    }
  }
}

bool ServoModel::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){
    mqtt_analog = server.arg("mqtt_analog");
    mqtt_d = server.arg("mqtt_d");

    mode=0;
    if (server.hasArg("mode")){
      mode=StringToInt(server.arg("mode"));
    }

    invert=0;
    if (server.hasArg("invert")){
      mode=StringToInt(server.arg("mode"));
    }
  }

  root["mqtt_analog"] = mqtt_analog;
  root["mqtt_d"] = mqtt_d;
    
  root["invert"]=invert;
  root["mode"]=mode;

  if (server.hasArg("id")){
    File configFile = SPIFFS.open("/config/"+url+".json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing");
      root["err"]="Data updated error.";   
    }else{
      root.printTo(configFile);
      configFile.close();
      root["msg"]="Data updated.";      
    }

    subscribe_value(mqtt_analog);
    subscribe_value(mqtt_d);
  }

  //root["val"]=value;
  root["addr_analog"] = url+".analog"; 
  root["addr_d"] = url+".d"; 
  root["id"]="pin";

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void ServoModel::loop(){
    if(mode==1){
      timer++;
      if(timer>=pulse_perion){
        timer=0;
        ModelSetLocalStart(url+".d",0);
      }
    }    
}


void ServoModel::dataIn(String addr,String val_s){
  if(addr=="l"+url+".analog")updateOutPin(val_s);
  if(addr=="l"+url+".d")updateOutSt(val_s);

  if(addr!=mqtt_analog && addr!=mqtt_d)return;
  to_debug(3,"Set servo val "+addr,val_s);
  if(addr==mqtt_analog){
    updateOutPin(val_s);
  }else{
    updateOutSt(val_s);
  }
}

void ServoModel::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void ServoModel::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray& array2=data.createNestedArray("data");

  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".d";
    data["type"]="out.didgi";

    if(st){
      data["val"]=255;
    }else{
      data["val"]=0; 
    }
    data["mqtt"]=mqtt_d;
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".analog";
    data["type"]="out.analog";

    if(st){
      data["val"]=value;
    }else{
      data["val"]=0; 
    }

    data["min"]=0;
    data["max"]=180;

    data["mqtt"]=mqtt_analog;
  }
}

void ServoModel_init(){
    constexpr uint8_t PINS[] = SERVO_PINS;
    #ifdef SERVO_NAME
      const String NAME_[] = SERVO_NAME;
    #endif

    int cnt=COUNT(PINS);
    for(int i=0;i<cnt;i++){
      #ifdef SERVO_NAME
        addModel(new ServoModel(PINS[i],NAME_[i]));
      #else
        addModel(new ServoModel(PINS[i]));
      #endif
    }
}
