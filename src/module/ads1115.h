class ADS1115Model : public BaseModule { 
  public:  
    ADS1115Model(uint8_t ,String name_="ADS1115");  
    void loop();
    void menuItem(JsonVariant);
    bool config_http(String);
    void val(JsonVariant);

  private:
    void configJson();
    String baseJson="/pages_base/ds2450.json";
    uint8_t addr;
    String name;
    String url;
    float level[4];

    Adafruit_ADS1115 ads;

    #ifdef MQTT_CLIENT
      String mqtt;
    #endif
    boolean active;
    int intrval;
};


void ADS1115Model::configJson(){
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

  removeItemByName(JSON["data"],"code");
  removeItemByName(JSON["data"],"id");
  removeItemByName(JSON["data"],"pin");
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

ADS1115Model::ADS1115Model(uint8_t p,String name_){
  name=name_;
  addr=p;
  url="ads1115-"+PrintBytes(addr);

  intrval=3;
  #ifdef MQTT_CLIENT
    mqtt="/home/room1/analog_test";
  #endif
  configJson();


  if(addr>0){
    ads.begin(addr);  
  }else{
    ads.begin();
  }

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open ADS1115 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"ADS1115 read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt = root["mqtt"].as<String>();
    #endif
    intrval=StringToInt(root["intrval"].as<String>());
    if(intrval<3)intrval=3;
    active = true;
  }

  to_debug(2,"ADS1115 init",name_);
}

bool ADS1115Model::config_http(String url_){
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

void ADS1115Model::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));

  if(temp_period!=0)return;

  int16_t adc0;
  for(byte i=0;i<4;i++){
    adc0=ads.readADC_SingleEnded(i);
    level[i]=(adc0 * 0.1875)/1000;   //пересчитываем в привычные вольты
    if(active){
      #ifdef MQTT_CLIENT
        mqtt_pub(mqtt+"/"+String(i),String(level[i]));
      #endif
    }
    local_pub(url+"."+String(i),level[i]);
  }
}

void ADS1115Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void ADS1115Model::val(JsonVariant root){
  JsonArray& array_ = root;
  JsonObject& data = array_.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;

  JsonArray& array=data.createNestedArray("data");
  for(byte i=0;i<4;i++){
    JsonObject& data = array.createNestedObject();
    data["code"]=url+"."+String(i);
    data["type"]="in.analog";
    data["val"]=level[i];
    data["min"]=0;
    data["max"]=5.1;
    data["units"]="V";
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt+"/"+String(i);
    #endif
  }
}

void ADS1115_init()  {
    constexpr uint8_t ADDR[] = ADS1115_ADDR;
    #ifdef ADS1115_NAME
      const String NAME_[] = ADS1115_NAME;
    #endif

    int cnt=COUNT(ADDR);
    for(int i=0;i<cnt;i++){
      #ifdef ADS1115_NAME
        addModel(new ADS1115Model(ADDR[i],NAME_[i]));
      #else
        addModel(new ADS1115Model(ADDR[i]));
      #endif
    }
  }