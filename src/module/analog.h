class AnalogModel : public BaseModule { 
  public:  
    AnalogModel(uint8_t p,String name_="Analog pin");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);

  private:
    void configJson();
    String baseJson="/pages_base/analog.json";
    uint8_t pin;
    String name;
    String url;
    int level=0;

    #ifdef MQTT_CLIENT
      String mqtt;
    #endif
    boolean active;
    int intrval;
};

void AnalogModel::configJson(){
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

  #ifndef MQTT_CLIENT
    removeItemByName(JSON["data"],"mqtt");
  #endif

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

AnalogModel::AnalogModel(uint8_t p,String name_){
  name=name_;
  pin=p;
  url="analog-"+String(pin);

  intrval=3;
  #ifdef MQTT_CLIENT
    mqtt="/home/room1/analog_test";
  #endif
  configJson();

  pinMode(pin, INPUT);
  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/analog.json", "r");
    if (!configFile) {
      to_debug(3,"Failed to open ANALOG config file for reding");
      return;
    }
  }
  
  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
  to_debug(3,"Analog read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt = root["mqtt"].as<String>();
    #endif
    intrval=StringToInt(root["intrval"].as<String>());
    if(intrval<3)intrval=3;
    active = true;
  }


  to_debug(2,"Analog init",name_);
}

bool AnalogModel::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("intrval")){
    #ifdef MQTT_CLIENT
      mqtt = server.arg("mqtt");
    #endif
    intrval = StringToInt(server.arg("intrval"));
    if(intrval<3)intrval=3;
    active = true;
  }

  #ifdef MQTT_CLIENT
    root["mqtt"] = mqtt;
  #endif
  root["intrval"]=intrval;

  if (server.hasArg("intrval")){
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

  root["val"]=level;
  #ifdef LOACAL_DO
    root["local_name"] = url;
  #endif
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void AnalogModel::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));
  if(temp_period!=0) return;

  level= analogRead(pin);
  if(active){
    #ifdef MQTT_CLIENT
      mqtt_pub(mqtt,String(level));
    #endif
  }
  local_pub(url,level);  
}

void AnalogModel::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void AnalogModel::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url;
  data["type"]="in.analog";
  data["val"]=level;
  #ifdef MQTT_CLIENT
    data["mqtt"]=mqtt;
  #endif
}

void AnalogModel_init(){
    //#error "SERVO_DEACTIVATION_DELAY is deprecated. Use SERVO_DELAY instead."
    constexpr uint8_t ANALOG_PINS[] = ANALOG;
    #ifdef ANALOG_NAME
      const String ANALOG_NAME_[] = ANALOG_NAME;
    #endif

    int cnt=COUNT(ANALOG_PINS);
    for(int i=0;i<cnt;i++){
      #ifdef ANALOG_NAME
        addModel(new AnalogModel(ANALOG_PINS[i],ANALOG_NAME_[i]));
      #else
        addModel(new AnalogModel(ANALOG_PINS[i]));
      #endif
    }
}