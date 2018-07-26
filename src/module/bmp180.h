class Bmp180Model : public BaseModule { 
  public:  
    Bmp180Model(uint8_t addr_,String name_="BMP180");  
    Bmp180Model(String name_="BMP180");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);

  private:
    void configJson();
    void init();
    String baseJson="/pages_base/bmp180.json";
    uint8_t addr;
    String name;
    String url;

    float temp=0;
    float pre=0;

    Adafruit_BMP085 bme;

    #ifdef MQTT_CLIENT
        String mqtt_temp;
        String mqtt_pre;
    #endif
    boolean active;
    int intrval;
};

void Bmp180Model::configJson(){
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
  #endif
  #ifndef LOACAL_DO
    removeItemByName(JSON["data"],"local_name_temp");
    removeItemByName(JSON["data"],"local_name_pre");
  #endif

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

void Bmp180Model::init(){
  url="bmp180-"+PrintBytes(addr);

  if (!bme.begin(addr)) {
    to_debug(3,"Could not find a valid BMP180("+PrintBytes(addr)+") sensor, check wiring! ");
    active = false;
  }

  intrval=3;
  #ifdef MQTT_CLIENT
    mqtt_temp = "/home/"+url+"/temp";
    mqtt_pre = "/home/"+url+"/pre";
  #endif

  configJson();

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/bmp180.json", "r");
    if (!configFile) {
      to_debug(3,"Failed to open bmp180 config file for reding");
      return;
    }
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
  to_debug(3,"bmp180 read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt_temp = root["mqtt_temp"].as<String>();
      mqtt_pre = root["mqtt_pre"].as<String>();
    #endif
    intrval=StringToInt(root["intrval"].as<String>());
    if(intrval<3)intrval=3;
    active = true;
  }


  to_debug(2,"BMP180("+PrintBytes(addr)+") init",String(name));
}

Bmp180Model::Bmp180Model(String name_){
  name=name_;
  addr=BMP085_I2CADDR;
  init();
}

Bmp180Model::Bmp180Model(uint8_t addr_,String name_){
  name=name_;
  addr=addr_;
  init();
}

bool Bmp180Model::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("intrval")){
    #ifdef MQTT_CLIENT
      mqtt_temp = server.arg("mqtt_temp");
      mqtt_pre = server.arg("mqtt_pre");
    #endif
    intrval = StringToInt(server.arg("intrval"));
    if(intrval<3)intrval=3;
    active = true;
  }

  #ifdef MQTT_CLIENT
    root["mqtt_temp"] = mqtt_temp;
    root["mqtt_pre"] = mqtt_pre;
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

  #ifdef LOACAL_DO
    root["local_name_temp"] = url+".temp";
    root["local_name_pre"] = url+".pre";
  #endif
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void Bmp180Model::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));
  if(temp_period!=0) return;

  temp=bme.readTemperature();
  
  pre=(float)bme.readPressure();
  if( PRESSURE_TYPE == 2){
      pre=pre/133.322;
  }

  if(active){
    #ifdef MQTT_CLIENT
        mqtt_pub(mqtt_temp,String(temp));
        mqtt_pub(mqtt_pre,String(pre));
    #endif
  }
  local_pub(url+".temp",temp);
  local_pub(url+".pre",pre);
}

void Bmp180Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void Bmp180Model::val(JsonVariant root){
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
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_temp;
    #endif
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".pre";
    data["type"]="in.analog";
    data["val"]=pre;  
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_pre;
    #endif
  }
}

void Bmp180Model_init()  {
    constexpr uint8_t BME_ADDR[] = BMP_180;
    #ifdef BMP_180_NAME
      const String BMP_180_NAME_[] = BMP_180_NAME;
    #endif

    int cnt=COUNT(BME_ADDR);
    for(int i=0;i<cnt;i++){
      #ifdef BMP_180_NAME
        if(BME_ADDR[i]==0){
          addModel(new Bmp180Model(BMP_180_NAME_[i]));
        }else{
          addModel(new Bmp180Model(BME_ADDR[i],BMP_180_NAME_[i]));
        }
      #else
        if(BME_ADDR[i]==0){
          addModel(new Bmp180Model());
        }else{
          addModel(new Bmp180Model(BME_ADDR[i]));
        }
      #endif
    }
  }