class DidgiModel : public BaseModule { 
  public:  
    DidgiModel(uint8_t p,String name_="Didgi pin");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void addrIn(String,String,String,byte);
    #ifdef MQTT_CLIENT
      void mqttIn(String,String,byte,String);
    #endif

  private:
    void configJson();
    void set(String);
    String baseJson="/pages_base/didgi.json";
    uint8_t pin;
    String name;
    String url;
    int value=0;
    byte invert=0;
    byte mode=0;
    byte role=0;
    word timer=0;

    #ifdef MQTT_CLIENT
      String mqtt;
    #endif

    #ifdef UN_drebizg
      word last_satate_dreb[UN_drebizg];
      byte last_satate_dreb_cnt=0;
    #endif
};

void DidgiModel::configJson(){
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

DidgiModel::DidgiModel(uint8_t p,String name_){
  name=name_;
  pin=p;
  url="didgi-"+String(pin);

  #ifdef MQTT_CLIENT
    mqtt="/home/room1/Didgi_test";
  #endif
  configJson();


  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/didgi.json", "r");
    if (!configFile) {
      to_debug(3,"Failed to open Didgi config file for reding");
      return;
    }
  }
  
  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
  to_debug(3,"Didgi read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt = root["mqtt"].as<String>();
    #endif
    role=StringToInt(root["role"].as<String>());
    mode=StringToInt(root["mode"].as<String>());
    invert=StringToInt(root["invert"].as<String>());
  }

  if(role){
    pinMode(pin, OUTPUT);
  }else{
    pinMode(pin, INPUT);
  }
  to_debug(2,"Didgi init",name_);
}

bool DidgiModel::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("pin")){
    #ifdef MQTT_CLIENT
      mqtt = server.arg("mqtt");
    #endif

    invert=0;
    mode=0;
    role=0;
    if (server.hasArg("role")){
        role=StringToInt(server.arg("role"));
    }
    if (server.hasArg("mode")){
        mode=StringToInt(server.arg("mode"));
    }
    if (server.hasArg("invert")){
        invert=StringToInt(server.arg("invert"));
    }

    if(role){
      pinMode(pin, OUTPUT);
    }else{
      pinMode(pin, INPUT);
    }
  }

  #ifdef MQTT_CLIENT
    root["mqtt"] = mqtt;
  #endif
  
  root["invert"]=invert;
  root["mode"]=mode;
  root["role"]=role;

  if (server.hasArg("pin")){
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
  root["local_name"] = url; 
  root["pin"]=pin;

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void DidgiModel::loop(){
  if(role==1){
    timer++;
    if(timer>=pulse_perion){
       timer=0;
       digitalWrite(pin, LOW);
       local_pub(url,0);
    }    
    return;
  }

  int buf = digitalRead(pin);
  //Serial.print(role);
  //Serial.print(" - ");
  //Serial.println(buf);

  int t_buf;
  int val=1;

  #ifdef UN_drebizg
    t_buf=buf;
    uint8_t t_buf_n=buf;
    for (int j=0;j<UN_drebizg;j++){
      t_buf=t_buf & last_satate_dreb[j];
      t_buf_n=t_buf_n | last_satate_dreb[j];
    }
    last_satate_dreb[last_satate_dreb_cnt]=buf;
    last_satate_dreb_cnt++;
    if(last_satate_dreb_cnt>=UN_drebizg)last_satate_dreb_cnt=0;
    
    buf=t_buf^t_buf_n;
    t_buf=1^buf;
    buf = (value & buf) | (t_buf & t_buf_n);
  #endif
  
  t_buf=buf ^ value;
  if(t_buf==0)return;
  value=buf?1:0;
  if(invert)value=1-value;

  local_pub(url,value);
  #ifdef MQTT_CLIENT
    if(value){
        mqtt_pub(mqtt, "255");
    }else{
        mqtt_pub(mqtt, "0");
    }
  #endif
  //byte temp_period=(t_sec % (intrval*T_PERIOD));
  //if(temp_period!=0) return;

  //level= analogRead(pin);
  /*if(active){
    #ifdef MQTT_CLIENT
      mqtt_pub(mqtt,String(level));
    #endif
  }
  local_pub(url,level);*/  
}

#ifdef MQTT_CLIENT
  void DidgiModel::mqttIn(String mqtt_full,String mqtt08,byte j,String val_s){
    if(mqtt_full!=mqtt)return;
    if(role==0) return;
    if(val_s!="0"){
        value=1;
    }else{
        value=0;
    }

    if(value==1)timer=0;
    if(invert){
       value=value?0:1;
    }

    digitalWrite(pin, value?HIGH:LOW);
    local_pub(url,value);
  }
#endif

void DidgiModel::addrIn(String addr,String val,String addr08,byte j){
    if(addr!=url)return;
    if(role==0) return;
    if(val!="0"){
        value=1;
        digitalWrite(pin, LOW);
    }else{
        value=0;
        digitalWrite(pin, HIGH);
    }
    if(value==1)timer=0;
    local_pub(url,value);
}

void DidgiModel::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void DidgiModel::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url;
  data["val"]=value;
  if(role==0){
    data["type"]="in.didgi";
  }else{
    data["type"]="out.didgi";
  };
  
  #ifdef MQTT_CLIENT
    data["mqtt"]=mqtt;
  #endif
}

void DidgiModel_init(){
    constexpr uint8_t PINS[] = DIDGI_PINS;
    #ifdef DIDGI_NAME
      const String NAME_[] = DIDGI_NAME;
    #endif

    int cnt=COUNT(PINS);
    for(int i=0;i<cnt;i++){
      #ifdef DIDGI_NAME
        addModel(new DidgiModel(PINS[i],NAME_[i]));
      #else
        addModel(new DidgiModel(PINS[i]));
      #endif
    }
}
