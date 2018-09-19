class RDM6300Model : public BaseModule { 
  public:  
    RDM6300Model(String name_="RDM6300");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
   
  private:
   
    void configJson();
    String baseJson="/pages_base/rdm6300.json";
    String name;
    String url;
    String value="";
    String buff;
    float interval = 0.5;
    int time = 0;

    #ifdef MQTT_CLIENT
      String mqtt;
    #endif
};

void RDM6300Model::configJson(){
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

RDM6300Model::RDM6300Model(String name_){
  name=name_;
  url="RDM6300";

  if(debug_lavel<2){
    debug_lavel = 2;
  }
  Serial.begin(9600);
  

  #ifdef MQTT_CLIENT
    mqtt="/RDM6300";
  #endif
  configJson();

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/rdm6300.json", "r");
    if (!configFile) {
      to_debug(3,"Failed to open RDM6300 config file for reding");
      return;
    }
  }
  
  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"RDM6300 read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt = root["mqtt"].as<String>();
    #endif
    interval=StringToFloat(root["interval"].as<String>());
  }

  to_debug(2,"RDM6300 init",name_);
}

bool RDM6300Model::config_http(String url_){
    Serial.println();
    Serial.println(url_);
    Serial.println(url);
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){
    #ifdef MQTT_CLIENT
      mqtt = server.arg("mqtt");
    #endif
    interval = StringToFloat(server.arg("interval"));
  }

  #ifdef MQTT_CLIENT
    root["mqtt"] = mqtt;
  #endif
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

void RDM6300Model::loop(){
  byte buf;
  String value_;
  while (Serial.available() > 0) {    
    buf=Serial.read();

    if(buf==0x03){
      value_=buff;
      buff="";
    }else if(buf==0x02){
      buff="";
      continue;
    }else{
      buff+=char(buf);
      continue;
    }
    
    if (value_ == 0 || (value_==value && time<pulse_perion*interval)) {

    } else {
      value = value_;
      time=0;


      #ifdef MQTT_CLIENT
        mqtt_pub(mqtt,value);
      #endif

      local_pub(url,value);
    }
  }

  if(time<pulse_perion*interval)time++;
}

void RDM6300Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void RDM6300Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url;
  data["type"]="in.analog";
  data["val"]=value;
  #ifdef MQTT_CLIENT
    data["mqtt"]=mqtt;
  #endif
}

void RDM6300Model_init(){
  #ifdef RDM6300_NAME
    addModel(new RDM6300Model(RDM6300_NAME));
  #else
    addModel(new RDM6300Model());
  #endif
}