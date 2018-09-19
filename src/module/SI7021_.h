#include "Adafruit_Si7021.h"

class SI7021Model : public BaseModule { 
  public:  
    SI7021Model(String name_="SI7021");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);

  private:
    void configJson();
    void init();
    String baseJson="/pages_base/SI7021.json";
    uint8_t addr;
    String name;
    String url;

    float temp=0;
    float hum=0;

    //SI7021 sensor;
    Adafruit_Si7021 sensor = Adafruit_Si7021();

    #ifdef MQTT_CLIENT
        String mqtt_temp;
        String mqtt_hum;
    #endif

    boolean active;
    int intrval;
};

void SI7021Model::configJson(){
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

void SI7021Model::init(){
  url="SI7021";

  /*if (!sensor.begin()) {
    to_debug(3,"Could not find a valid SI7021 sensor, check wiring! ");
    active = false;
  }/**/

  intrval=3;
  #ifdef MQTT_CLIENT
    mqtt_temp = "/home/"+url+"/temp";
    mqtt_hum = "/home/"+url+"/hum";
  #endif

  configJson();

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open SI7021 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
  to_debug(3,"SI7021 read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt_temp = root["mqtt_temp"].as<String>();
      mqtt_hum = root["mqtt_hum"].as<String>();
    #endif

    intrval=StringToInt(root["intrval"].as<String>());
    if(intrval<3)intrval=3;
    active = true;
  }


  to_debug(2,"SI7021("+PrintBytes(addr)+") init",String(name));
}

SI7021Model::SI7021Model(String name_){
  name=name_;
  init();
}

bool SI7021Model::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("intrval")){
    #ifdef MQTT_CLIENT
      mqtt_temp = server.arg("mqtt_temp");
      mqtt_hum = server.arg("mqtt_hum");
    #endif
    intrval = StringToInt(server.arg("intrval"));
    if(intrval<3)intrval=3;
    active = true;
  }

  #ifdef MQTT_CLIENT
    root["mqtt_temp"] = mqtt_temp;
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
  root["val_hum"]=hum;
  
  switch(sensor.getModel()) {
    case SI_Engineering_Samples:
      root["model"]=("SI engineering samples"); break;
    case SI_7013:
      root["model"]=("Si7013"); break;
    case SI_7020:
      root["model"]=("Si7020"); break;
    case SI_7021:
      root["model"]=("Si7021"); break;
    case SI_UNKNOWN:
    default:
      root["model"]=("Unknown");
  }
  root["rev"]=sensor.getRevision();

  root["local_name_temp"] = url+".temp";
  root["local_name_hum"] = url+".hum";

  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void SI7021Model::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));
  if(temp_period!=0) return;

  temp=sensor.readTemperature();
  
  hum=sensor.readHumidity();

  if(active){
    #ifdef MQTT_CLIENT
        mqtt_pub(mqtt_temp,String(temp));
        mqtt_pub(mqtt_hum,String(hum));
    #endif
  }
  local_pub(url+".temp",temp);
  local_pub(url+".hum",hum);
}

void SI7021Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void SI7021Model::val(JsonVariant root){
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
    data["code"]=url+".hum";
    data["type"]="in.analog";
    data["val"]=hum;  
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_hum;
    #endif
  }
}

void SI7021Model_init()  {
  #ifdef SI7021_NAME
    addModel(new SI7021Model(SI7021_NAME));
  #else
    addModel(new SI7021Model());
  #endif
}