class DHTModel : public BaseModule { 
  public:  
    DHTModel(uint8_t pin_,uint8_t type_,String name_="DHT");   
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);

  private:
    void configJson();
    void init();
    DHT_Unified dht;

    String baseJson="/pages_base/dht.json";
    uint8_t pin;
    uint8_t type;
    String name;
    String url;

    float temp=0;
    float hum=0;

    String mqtt_temp;
    String mqtt_hum;

    boolean active;
    int intrval;
};

void DHTModel::configJson(){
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

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

void DHTModel::init(){
  url="dht-"+String(pin);

  intrval=3;
  mqtt_temp = "_/home/"+url+"/temp";
  mqtt_hum = "_/home/"+url+"/hum";

  configJson();

  sensor_t sensor;
  dht.temperature().getSensor(&sensor);
  to_debug(2);
  to_debug(2,"Temperature");
  to_debug(2,"Sensor:",sensor.name);
  to_debug(2,"Driver Ver:",sensor.version);
  to_debug(2,"Unique ID:",sensor.sensor_id);
  to_debug(2,"Max Value,  *C:",sensor.max_value);
  to_debug(2,"Min Value,  *C:",sensor.min_value);
  to_debug(2,"Resolution, *C:",sensor.resolution);
  to_debug(2);
  // Print humidity sensor details.*/
  dht.humidity().getSensor(&sensor);
  to_debug(2,"Humidity");
  to_debug(2,"Sensor:",sensor.name);
  to_debug(2,"Driver Ver:",sensor.version);
  to_debug(2,"Unique ID:",sensor.sensor_id);
  to_debug(2,"Max Value,  %:",sensor.max_value);
  to_debug(2,"Min Value,  %:",sensor.min_value);
  to_debug(2,"Resolution, %:",sensor.resolution);  
  to_debug(2);

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/dht.json", "r");
    if (!configFile) {
      to_debug(3,"Failed to open dht config file for reding");
      return;
    }
  }
  
  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
  to_debug(3,"dht read cofig","parseObject() failed");
  }else{
    mqtt_temp = root["mqtt_temp"].as<String>();
    mqtt_hum = root["mqtt_hum"].as<String>();
    intrval=StringToInt(root["intrval"].as<String>());
    if(intrval<3)intrval=3;
    active = true;
  }


  to_debug(2,"DHT("+String(pin)+") init",String(name));
}

DHTModel::DHTModel(uint8_t pin_,uint8_t type_,String name_):
  dht(pin_, type_)
{
  name=name_;
  pin=pin_;
  type=type_;
  init();
}

bool DHTModel::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("intrval")){
    mqtt_temp = server.arg("mqtt_temp");
    mqtt_hum = server.arg("mqtt_hum");

    intrval = StringToInt(server.arg("intrval"));
    if(intrval<3)intrval=3;
    active = true;
  }

  root["mqtt_temp"] = mqtt_temp;
  root["mqtt_hum"] = mqtt_hum;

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
  root["val_hum"]=hum;
  root["local_name_temp"] = url+".temp";
  root["local_name_hum"] = url+".hum";
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void DHTModel::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));
  if(temp_period!=0) return;

  sensors_event_t event;  
  dht.temperature().getEvent(&event);
  if (isnan(event.temperature)) {
    to_debug(3,"Error reading temperature!");
  }else{
    temp=event.temperature;
    if(active){
      pub_value(mqtt_temp,String(temp));
    }
    ModelSetLocalStart(url+".temp",temp);
  }

  dht.humidity().getEvent(&event);
  if (isnan(event.relative_humidity)) {
    to_debug(3,"Error reading temperature!");
  }else{
    hum=event.relative_humidity;
    if(active){
      pub_value(mqtt_hum,String(hum));
    }
    ModelSetLocalStart(url+".hum",hum);
  }
}

void DHTModel::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void DHTModel::val(JsonVariant root){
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
    data["mqtt"]=mqtt_temp;
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".hum";
    data["type"]="in.analog";
    data["val"]=hum;  
    data["mqtt"]=mqtt_hum;
  }
}

void DHTModel_init()  {
    constexpr uint8_t DHT_PIN_[] = DHT_PIN;
    constexpr uint8_t DHT_TYPE_[] = DHT_TYPE;
    #ifdef DHT_NAME
      const String DHT_NAME_[] = DHT_NAME;
    #endif

    int cnt=COUNT(DHT_PIN_);
    for(int i=0;i<cnt;i++){
      #ifdef ANALOG_NAME
        addModel(new DHTModel(DHT_PIN_[i],DHT_TYPE_[i],DHT_NAME_[i]));
      #else
        addModel(new DHTModel(DHT_PIN_[i],DHT_TYPE_[i]));
      #endif
    }
  }