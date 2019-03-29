class MODES : public BaseModule { 
  public:  
    MODES(byte,String);  
    //void loop();
    //void loopFast();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void addrIn(String,String,String,byte);
    #ifdef MQTT_CLIENT
      void mqttIn(String,String,byte,String);
    #endif

  private:
    void configJson();
    void loadData();

    void dataIn(String,String);
    void gotoMode(byte);

    byte mode_cnt = 0;
    byte mode_select=0;

    String baseJson="/pages_base/modes.json";
    String name;
    String url;

    String mqtt_next = "m/modes/next";
    String mqtt_status = "m/modes/status";
    String mqtt_send = "m/modes/mqtt_send";
    String mqtt_up = "m/encoder/right";
    String mqtt_down = "m/encoder/left";

    byte mode[10];
    String addr[10];
    float val_max[10];
    float val_min[10];
    float val_delta[10];
    float val_mode[10];
    float val_old[10];
};

void MODES::configJson(){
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

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

void MODES::loadData(){
  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open ENCODER config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"parseObject() failed");
    return;
  }

  mqtt_next = root["mqtt_next"].as<String>();
  mqtt_status = root["mqtt_status"].as<String>();
  mqtt_send = root["mqtt_send"].as<String>();
  mqtt_up = root["mqtt_up"].as<String>();
  mqtt_down = root["mqtt_down"].as<String>();

  mode_cnt = root["addr"].size();
  for ( byte i = 0; i < mode_cnt; i++ ) {
    mode[i]=StringToInt(root["mode"][i].as<String>());
    addr[i]=root["addr"][i].as<String>();
    val_max[i]=StringToFloat(root["mode_max"][i].as<String>());
    val_min[i]=StringToFloat(root["mode_min"][i].as<String>());
    val_delta[i]=StringToFloat(root["mode_delta"][i].as<String>());
  }
}

MODES::MODES(byte i,String name_){
  url="modes-"+String(i);
  name=name_;

  configJson();
  
  loadData();
}

void MODES::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool MODES::config_http(String url_){
  uint8_t i;

  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();


  if (server.hasArg("id")){
    mode_cnt=0;

    mqtt_status = (String)server.arg("mqtt_status_type")+(String)server.arg("mqtt_status");
    mqtt_next = (String)server.arg("mqtt_next_type")+(String)server.arg("mqtt_next");
    mqtt_send = (String)server.arg("mqtt_send_type")+(String)server.arg("mqtt_send");
    mqtt_up = (String)server.arg("mqtt_up_type")+(String)server.arg("mqtt_up");
    mqtt_down = (String)server.arg("mqtt_down_type")+(String)server.arg("mqtt_down");

    byte cnt_mode=0;
    byte cnt_a=0;
    byte cnt_b=0;
    byte cnt_c=0;
    String value_t;
    for ( i = 0; i < server.args(); i++ ) {
      if(server.argName ( i )=="mode_type" || server.argName ( i )=="mode_type[]"){
        addr[mode_cnt] = (String)server.arg ( i );
        mode_cnt++;
      }

      if(server.argName ( i )=="mode_mode" || server.argName ( i )=="mode_mode[]"){
        mode[cnt_mode] = StringToInt((String)server.arg ( i ));
        cnt_mode++;
      }

      if(server.argName ( i )=="mode_min" || server.argName ( i )=="mode_min[]"){
        value_t = (String)server.arg ( i );
        if(value_t==""){
          val_min[cnt_a]=0;
        }else{
          val_min[cnt_a]=StringToFloat(value_t);
        }
        cnt_a++;
      }

      if(server.argName ( i )=="mode_max" || server.argName ( i )=="mode_max[]"){
        value_t = (String)server.arg ( i );
        if(value_t==""){
          val_max[cnt_b]=100;
        }else{
          val_max[cnt_b]=StringToFloat(value_t);
        }
        cnt_b++;
      }

      if(server.argName ( i )=="mode_delta" || server.argName ( i )=="mode_delta[]"){
        value_t = (String)server.arg ( i );
        if(value_t==""){
          val_delta[cnt_c]=1;
        }else{
          val_delta[cnt_c]=StringToFloat(value_t);
        }
        cnt_c++;
      }
    }

    mode_cnt=0;
    for ( i = 0; i < server.args(); i++ ) {
      if(server.argName ( i )=="mode" || server.argName ( i )=="mode[]"){
        addr[mode_cnt] = addr[mode_cnt]+(String)server.arg ( i );
        mode_cnt++;
      }
    }
  }

  root["mqtt_status"]=mqtt_status;
  root["mqtt_next"]=mqtt_next;
  root["mqtt_send"]=mqtt_send;
  root["mqtt_up"]=mqtt_up;
  root["mqtt_down"]=mqtt_down;

  JsonArray& mode_min = root.createNestedArray("mode_min");
  JsonArray& mode_max = root.createNestedArray("mode_max");
  JsonArray& mode_delta = root.createNestedArray("mode_delta");
  JsonArray& mode_s = root.createNestedArray("mode");
  JsonArray& mode_a = root.createNestedArray("addr");
  for ( i = 0; i < mode_cnt; i++ ) {
    mode_min.add(val_min[i]);
    mode_max.add(val_max[i]);
    mode_delta.add(val_delta[i]);
    mode_s.add(mode[i]);
    mode_a.add(addr[i]);
  }
  
  if (server.hasArg("id")){
    File configFile = SPIFFS.open("/config/"+url+".json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing"); 
      return false;
    }else{
      root.printTo(configFile);
      configFile.close();
    }
  }

  JsonArray& data = root.createNestedArray("mode");
  JsonArray& data_t = root.createNestedArray("mode_type");
  JsonArray& data_m = root.createNestedArray("mode_mode");

  for (int j=0;j<mode_cnt;j++){
    data.add(addr[j].substring(1));
    data_t.add(addr[j].substring(0,1));
    data_m.add(mode[j]);
  }
  root["mqtt_status_type"]=mqtt_status.substring(0,1);
  root["mqtt_status"]=mqtt_status.substring(1);
  root["mqtt_next_type"]=mqtt_next.substring(0,1);
  root["mqtt_next"]=mqtt_next.substring(1);
  root["mqtt_send_type"]=mqtt_send.substring(0,1);
  root["mqtt_send"]=mqtt_send.substring(1);
  root["mqtt_up_type"]=mqtt_up.substring(0,1);
  root["mqtt_up"]=mqtt_up.substring(1);
  root["mqtt_down_type"]=mqtt_down.substring(0,1);
  root["mqtt_down"]=mqtt_down.substring(1);

  root["id"]="mode";
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void MODES::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray& array2=data.createNestedArray("data");

  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".mode";
    data["type"]="in.analog";
    data["min"]=0;
    data["max"]=mode_cnt-1;
    data["val"]=mode_select; 
    data["mqtt"]=mqtt_status.substring(0,1)+": "+mqtt_status.substring(1);
  }

  for (int j=0;j<mode_cnt;j++){
    {
      JsonObject& data = array2.createNestedObject();
      data["code"]=url+".val."+String(j);
      data["type"]="in.analog";
      data["min"]=val_min[j];
      data["max"]=val_max[j];
      data["val"]=val_mode[j];
      data["mqtt"]=addr[j].substring(0,1)+": "+addr[j].substring(1);
    }
  }

}

#ifdef MQTT_CLIENT
void MODES::mqttIn(String mqtt_str,String mqtt08,byte index,String val_s){
    mqtt_str="m"+mqtt_str;
    dataIn(mqtt_str,val_s);
}
#endif


void MODES::addrIn(String addr,String val,String addr08,byte j){
    addr="l"+addr;
    dataIn(addr,val);
}

void MODES::gotoMode(byte k){
  k=k%mode_cnt;
  val_mode[mode_select] = val_old[mode_select];
  local_pub(url+".val."+String(mode_select),val_mode[mode_select]); 
  mode_select = k;
  local_pub(url+".mode",mode_select); 
}

void MODES::dataIn(String mqtt_str,String val_s){
  for (int j=0;j<mode_cnt;j++){
    if(addr[j]==mqtt_str){
      val_mode[j]=StringToFloat(val_s);
      val_old[j] = val_mode[j];
      local_pub(url+".val."+String(j),val_mode[j]); 
    }
  }

  if(mqtt_status==mqtt_str){
    gotoMode(StringToInt(val_s));
  };

  if(StringToInt(val_s)!=255){
    return;
  }

  if(mqtt_next==mqtt_str){
    gotoMode(mode_select+1);
    pub_value(mqtt_status,mode_select); 
  };

  if(mqtt_send==mqtt_str){
    val_old[mode_select] = val_mode[mode_select];
    pub_value(addr[mode_select],val_mode[mode_select]);
  };

  if(mqtt_up==mqtt_str){
    val_mode[mode_select]=val_mode[mode_select]+val_delta[mode_select];
    if(val_mode[mode_select]>val_max[mode_select])
      val_mode[mode_select]=val_max[mode_select];

    local_pub(url+".val."+String(mode_select),val_mode[mode_select]); 
    
    if(val_mode[mode_select]==1){
      val_old[mode_select] = val_mode[mode_select];
      pub_value(addr[mode_select],val_mode[mode_select]);
    }
  };

  if(mqtt_down==mqtt_str){
    val_mode[mode_select]=val_mode[mode_select]-val_delta[mode_select];
    if(val_mode[mode_select]<val_min[mode_select])
      val_mode[mode_select]=val_min[mode_select];

    local_pub(url+".val."+String(mode_select),val_mode[mode_select]); 
    
    if(val_mode[mode_select]==1){
      val_old[mode_select] = val_mode[mode_select];
      pub_value(addr[mode_select],val_mode[mode_select]);
    }
  };
}

void MODES_init()  {
  const String NAME_[] = MODES_NAME;

  int cnt=COUNT(NAME_);
  for(int i=0;i<cnt;i++){
    addModel(new MODES(i,NAME_[i]));
  }
}