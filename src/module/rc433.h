#include <RCSwitch.h>

class RC433Model : public BaseModule { 
  public:  
    RC433Model(uint8_t p,String name_="RC433");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
   
  private:
    RCSwitch rc433 = RCSwitch();
    
    void configJson();
    String baseJson="/pages_base/rc433.json";
    uint8_t pin;
    String name;
    String url;
    int value=0;
    float interval = 0.5;
    int time = 0;

    String mqtt;
};

void RC433Model::configJson(){
  File configFile = SPIFFS.open(baseJson, "r");
  if (!configFile) {
    to_debug(3,"Failed to open json file",baseJson);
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

RC433Model::RC433Model(uint8_t p,String name_){
  name=name_;
  pin=p;
  url="rc433-"+String(pin);
  mqtt="/rc433";
  configJson();

  rc433.enableReceive(pin);

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/rs433.json", "r");
    if (!configFile) {
      to_debug(3,"Failed to open RC433 config file for reding");
      return;
    }
  }
  
  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"RC433 read cofig","parseObject() failed");
  }else{
    mqtt = root["mqtt"].as<String>();
    interval=StringToFloat(root["interval"].as<String>());
  }

  to_debug(2,"RC433 init",name_);
}

bool RC433Model::config_http(String url_){
    Serial.println();
    Serial.println(url_);
    Serial.println(url);
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){
    mqtt = server.arg("mqtt");
    interval = StringToFloat(server.arg("interval"));
  }

  root["mqtt"] = mqtt;
  root["interval"]=interval;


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

  }

  root["val"]=value;
  root["id"]=url;
  root["local_name"] = url;
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void RC433Model::loop(){
  if (rc433.available()) {
    
    int value_ = rc433.getReceivedValue();
    
    if (value_ == 0 || (value_==value && time<pulse_perion*interval)) {

    } else {
      value = value_;
      time=0;

      pub_value(mqtt,String(value));
      ModelSetLocalStart(url,value);
      //pub_value(rc433_mqtt,String(value));
      /*Serial.print("Received ");
      Serial.print( rc433.getReceivedValue() );
      Serial.print(" / ");
      Serial.print( rc433.getReceivedBitlength() );
      Serial.print("bit ");
      Serial.print("Protocol: ");
      Serial.println( rc433.getReceivedProtocol() );*/
    }
    rc433.resetAvailable();
  }

  if(time<pulse_perion*interval)time++;
}

void RC433Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void RC433Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url;
  data["type"]="in.analog";
  data["val"]=value;
  data["mqtt"]=mqtt;
}

void RC433Model_init(){
    //#error "SERVO_DEACTIVATION_DELAY is deprecated. Use SERVO_DELAY instead."
    constexpr uint8_t RC433_PINS_[] = RC433_PINS;
    #ifdef RC433_NAME
      const String RC433_NAME_[] = RC433_NAME;
    #endif

    int cnt=COUNT(RC433_PINS_);
    for(int i=0;i<cnt;i++){
      #ifdef RC433_NAME
        addModel(new RC433Model(RC433_PINS_[i],RC433_NAME_[i]));
      #else
        addModel(new RC433Model(RC433_PINS_[i]));
      #endif
    }
}