class TERMOSTATModel : public BaseModule { 
  public:  
    TERMOSTATModel(uint8_t p,String name_="TERMOSTAT");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);

    void mqttIn(String,String,byte,String);
    void addrIn(String,String,String,byte);
  private:
    void configJson();
    void load();
    bool save();
    void upd();
    void recalc();
    void dataIn(String,String);
    String baseJson="/pages_base/termost.json";
    
    String temp_mqtt;
    double temp_v;
    String z_mqtt;
    double temp_z;
    byte type;
    float out_d;
    String out_relay_mqtt;
    byte relay;
    int interval_;

    byte pin;
    String name;
    String url;
};

void TERMOSTATModel::configJson(){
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

TERMOSTATModel::TERMOSTATModel(uint8_t p,String name_){
  name=name_;
  pin=p;
  url="TERMOSTAT-"+String(pin);

  temp_mqtt="m/temp/in";
  z_mqtt="m/temp/set";
  temp_z=30;
  type=0;
  out_d=5;
  out_relay_mqtt="m/temp/relay";
  interval_=20;
  relay = 0;
    
  configJson();
  load();

  to_debug(2,"TERMOSTT init",name_);
}

void TERMOSTATModel::upd(){
    mqtt_add_out_mode(temp_mqtt);
    mqtt_add_out_mode(z_mqtt);
} 

void TERMOSTATModel::load(){
  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open TERMOSTAT config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
    //Serial.println(line);
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"parseObject() failed");
  }else{
     

    temp_mqtt=root["temp_mqtt"].as<String>();
    z_mqtt=root["z_mqtt"].as<String>();
    temp_z=StringToFloat(root["temp_z"].as<String>());;
    type=StringToInt(root["type"].as<String>());
    out_d=StringToFloat(root["temp_z"].as<String>());;
    out_relay_mqtt=root["out_relay_mqtt"].as<String>();
    interval_=StringToInt(root["interval_"].as<String>());
    if(interval_<3)interval_=3;
    upd();
  }
}

void TERMOSTATModel::mqttIn(String mqtt_str,String mqtt08,byte index,String val_s){
    mqtt_str="m"+mqtt_str;
    dataIn(mqtt_str,val_s);
}

void TERMOSTATModel::addrIn(String addr,String val,String addr08,byte j){
    addr="l"+addr;
    dataIn(addr,val);
}

void TERMOSTATModel::dataIn(String mqtt_str,String val_s){
    if((temp_mqtt==mqtt_str) || (mqtt_str=="l"+url+".temp_v")){
        temp_v=StringToFloat(val_s);
        save();
        recalc();
    }
    if((z_mqtt==mqtt_str) || (mqtt_str=="l"+url+".temp_z")){
        temp_z=StringToFloat(val_s);
        save();
        recalc();
    }
}

void TERMOSTATModel::recalc(){
    if(temp_z+out_d<temp_v){
      relay = type?255:0;
      pub_value(out_relay_mqtt,relay);
    }
    if(temp_z-out_d>temp_v){
      relay = type?0:255;
      pub_value(out_relay_mqtt,relay);
    }
    pub_value(out_relay_mqtt,relay);
}

bool TERMOSTATModel::save(){
  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  root["temp_mqtt"]=temp_mqtt;
  root["z_mqtt"]=z_mqtt;
  root["temp_z"]=temp_z;
  root["type"]=type;
  root["out_d"]=out_d;
  root["out_relay_mqtt"]=out_relay_mqtt;
  root["interval_"]=interval_;

  File configFile = SPIFFS.open("/config/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing"); 
    return false;
  }else{
    root.printTo(configFile);
    configFile.close();
  }

  upd();
  return true;
}

bool TERMOSTATModel::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("temp_mqtt_type")){
    temp_mqtt=server.arg("temp_mqtt_type")+server.arg("temp_mqtt");
    z_mqtt=server.arg("z_mqtt_type")+server.arg("z_mqtt");
    temp_z=StringToFloat(server.arg("temp_z"));
    type=StringToInt(server.arg("type"));
    out_d=StringToFloat(server.arg("out_d"));
    out_relay_mqtt=server.arg("out_relay_mqtt_type")+server.arg("out_relay_mqtt");
    interval_=StringToInt(server.arg("interval_"));
    if(interval_<3)interval_=3;
  }

  root["temp_z"]=temp_z;
  root["out_d"]=out_d;
  root["type"]=type;
  root["interval_"]=interval_;

  if (server.hasArg("temp_mqtt")){
    if(save()){
      root["msg"]="Data updated.";   
    }else{
      root["err"]="Data updated error.";
    }
  }
  
  root["temp_mqtt"]=temp_mqtt.substring(1);
  root["temp_mqtt_type"]=temp_mqtt.substring(0,1);
  root["z_mqtt"]=z_mqtt.substring(1);
  root["z_mqtt_type"]=z_mqtt.substring(0,1);
  root["out_relay_mqtt"]=out_relay_mqtt.substring(1);
  root["out_relay_mqtt_type"]=out_relay_mqtt.substring(0,1);

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void TERMOSTATModel::loop(){
  byte temp_period=(t_sec % (interval_ * T_PERIOD));
  if(temp_period!=T_PERIOD) return;

  recalc();
}

void TERMOSTATModel::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void TERMOSTATModel::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".relay";
  data["type"]="in.didgi";
  data["val"]=relay;
  data["mqtt"]=out_relay_mqtt.substring(1);
}

void TERMOSTATModel_init(){
    const String NAME_[] = TERMOSTAT_NAME;

    int cnt=COUNT(NAME_);
    for(int i=0;i<cnt;i++){
      addModel(new TERMOSTATModel(i,NAME_[i]));
    }
}