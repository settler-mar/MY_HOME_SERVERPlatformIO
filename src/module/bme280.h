class Bme280Model : public BaseModule { 
  public:  
    Bme280Model(uint8_t addr_,String name_="BME280");  
    Bme280Model(String name_="BME280");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);

  private:
    void configJson();
    void init();
    String baseJson="/pages_base/bme280.json";
    uint8_t addr;
    String name;
    String url;

    float temp=0;
    float pre=0;
    float hum=0;

    Adafruit_BME280 bme;

    #ifdef MQTT_CLIENT
        String mqtt_temp;
        String mqtt_pre;
        String mqtt_hum;
    #endif
    boolean active;
    int intrval;
};

void Bme280Model::configJson(){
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
    removeItemByName(JSON["data"],"mqtt_temp");
    removeItemByName(JSON["data"],"mqtt_pre");
    removeItemByName(JSON["data"],"mqtt_hum");
  #endif

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

void Bme280Model::init(){
  url="bme280-"+PrintBytes(addr);

  if (!bme.begin(addr)) {
    to_debug(3,"Could not find a valid BME280("+PrintBytes(addr)+") sensor, check wiring! ");
    active = false;
  }

  intrval=3;
  #ifdef MQTT_CLIENT
    mqtt_temp = "/home/"+url+"/temp";
    mqtt_pre = "/home/"+url+"/pre";
    mqtt_hum = "/home/"+url+"/hum";
  #endif

  configJson();

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/bme280.json", "r");
    if (!configFile) {
      to_debug(3,"Failed to open bme280 config file for reding");
      return;
    }
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"bme280 read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt_temp = root["mqtt_temp"].as<String>();
      mqtt_pre = root["mqtt_pre"].as<String>();
      mqtt_hum = root["mqtt_hum"].as<String>();
    #endif
    intrval=StringToInt(root["intrval"].as<String>());
    if(intrval<3)intrval=3;
    active = true;
  }


  to_debug(2,"BME280("+PrintBytes(addr)+") init",String(name));
}

Bme280Model::Bme280Model(String name_){
  name=name_;
  addr=BME280_ADDRESS;
  init();
}

Bme280Model::Bme280Model(uint8_t addr_,String name_){
  name=name_;
  addr=addr_;
  init();
}

bool Bme280Model::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("intrval")){
    #ifdef MQTT_CLIENT
      mqtt_temp = server.arg("mqtt_temp");
      mqtt_pre = server.arg("mqtt_pre");
      mqtt_hum = server.arg("mqtt_hum");
    #endif
    intrval = StringToInt(server.arg("intrval"));
    if(intrval<3)intrval=3;
    active = true;
  }

  #ifdef MQTT_CLIENT
    root["mqtt_temp"] = mqtt_temp;
    root["mqtt_pre"] = mqtt_pre;
    root["mqtt_hum"] = mqtt_hum;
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

  root["val_temp"]=temp;
  root["val_pre"]=pre;
  root["val_hum"]=hum;

  #ifdef LOACAL_DO
    root["local_name_temp"] = url+".temp";
    root["local_name_pre"] = url+".pre";
    root["local_name_hum"] = url+".hum";
  #endif
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void Bme280Model::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));
  if(temp_period!=0) return;

  temp=bme.readTemperature();
  hum=bme.readHumidity();
  
  pre=(float)bme.readPressure();
  if( PRESSURE_TYPE == 2){
      pre=pre/133.322;
  }

  if(active){
    #ifdef MQTT_CLIENT
        mqtt_pub(mqtt_temp,String(temp));
        mqtt_pub(mqtt_hum,String(hum));
        mqtt_pub(mqtt_pre,String(pre));
    #endif
  }
  local_pub(url+".temp",temp);
  local_pub(url+".hum",hum);
  local_pub(url+".pre",pre);
}

void Bme280Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void Bme280Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray& array2=data.createNestedArray("data");

  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".temp";
    data["type"]="in.analog";
    data["val"]=temp;   
    data["units"]="*C";
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_temp;
    #endif
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".pre";
    data["type"]="in.analog";
    data["val"]=pre;
    data["units"]=PRESSURE_TXT; 
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_pre;
    #endif
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".hum";
    data["type"]="in.analog";
    data["val"]=hum;  
    data["units"]="%";
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_hum;
    #endif
  }
}

void Bme280Model_init(){
    constexpr uint8_t BME_ADDR[] = BME_280;
    #ifdef BME_280_NAME
      const String BME_280_NAME_[] = BME_280_NAME;
    #endif

    int cnt=COUNT(BME_ADDR);
    for(int i=0;i<cnt;i++){
      #ifdef BME_280_NAME
        if(BME_ADDR[i]==0){
          addModel(new Bme280Model(BME_280_NAME_[i]));
        }else{
          addModel(new Bme280Model(BME_ADDR[i],BME_280_NAME_[i]));
        }
      #else
        if(BME_ADDR[i]==0){
          addModel(new Bme280Model());
        }else{
          addModel(new Bme280Model(BME_ADDR[i]));
        }
      #endif
    }
}