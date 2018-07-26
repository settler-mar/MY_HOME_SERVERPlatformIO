class BH1750Model : public BaseModule { 
  public:  
    BH1750Model(uint8_t addr_,String name_="BH1750");  
    BH1750Model(String name_="BH1750");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);

  private:
    void configJson();
    void init();
    String baseJson="/pages_base/bh1750.json";
    uint8_t addr;
    String name;
    String url;

    uint16_t lux=0;

    BH1750 bme;

    #ifdef MQTT_CLIENT
        String mqtt;
    #endif

    boolean active;
    int intrval;
};

void BH1750Model::configJson(){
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

void BH1750Model::init(){
  url="bh1750-"+PrintBytes(addr);

  if(addr>0){
    bme.setArrd(addr);
  }

  if (!bme.begin(BH1750::ONE_TIME_HIGH_RES_MODE)) {
    to_debug(3,"Could not find a valid BH1750("+PrintBytes(addr)+") sensor, check wiring! ");
    active = false;
  }

  intrval=3;
  #ifdef MQTT_CLIENT
    mqtt = "/home/"+url;
  #endif

  configJson();

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open BH1750 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"BH1750 read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt = root["mqtt"].as<String>();
    #endif
    intrval=StringToInt(root["intrval"].as<String>());
    if(intrval<3)intrval=3;
    active = true;
  }


  to_debug(2,"BH1750("+PrintBytes(addr)+") init",String(name));
}

BH1750Model::BH1750Model(String name_){
  name=name_;
  addr=0x23;
  init();
}

BH1750Model::BH1750Model(uint8_t addr_,String name_){
  name=name_;
  addr=addr_;
  init();
}

bool BH1750Model::config_http(String url_){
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

  root["val"]=lux;
  root["local_name"]=url;
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void BH1750Model::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));
  if(temp_period!=0) return;

  lux = bme.readLightLevel();

  if(active){
    #ifdef MQTT_CLIENT
        mqtt_pub(mqtt,String(lux));
    #endif
  }
  local_pub(url,lux);
}

void BH1750Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void BH1750Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  data["code"]=url;
  data["type"]="in.analog";
  data["val"]=lux;
  data["units"]="lux";
  data["min"]=0;
  data["max"]=65535;
  #ifdef MQTT_CLIENT
    data["mqtt"]=mqtt;
  #endif

}

void BH1750Model_init()  {
    constexpr uint8_t ADDR[] = BH1750_ADDR;
    #ifdef BH1750_NAME
      const String NAME_[] = BH1750_NAME;
    #endif

    int cnt=COUNT(ADDR);
    for(int i=0;i<cnt;i++){
      #ifdef NAME_
        if(ADDR[i]==0){
          addModel(new BH1750Model(NAME_[i]));
        }else{
          addModel(new BH1750Model(ADDR[i],NAME_[i]));
        }
      #else
        if(ADDR[i]==0){
          addModel(new BH1750Model());
        }else{
          addModel(new BH1750Model(ADDR[i]));
        }
      #endif
    }
  }