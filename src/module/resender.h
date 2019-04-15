class ReSender : public BaseModule { 
  public:  
    ReSender(int, String);  
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void dataIn(String addr,String val_s);

  private:
    void configJson();
    void reSubscribe();
    void load();

    String baseJson="/pages_base/rewriter.json";
    String name;
    String url;

    byte mode_cnt = 0;
    String to_[10];
    String from_[10];
    byte mode_[10];
    String check[10];
    String val[10];
};

ReSender::ReSender(int i,String name_){
  name=name_;
  url="rewriter-"+String(i);

  configJson();
  load();
}

void ReSender::load(){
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

  mode_cnt = root["to"].size();
  for ( byte i = 0; i < mode_cnt; i++ ) {
    to_[i]=root["to"][i].as<String>();
    from_[i]=root["from"][i].as<String>();
    mode_[i]=StringToInt(root["mode"][i].as<String>());
    check[i]=root["check"][i].as<String>();
    val[i]=root["val"][i].as<String>();
  }

  reSubscribe();
}

void ReSender::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool ReSender::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){
    mode_cnt=0;
    byte cnt_a=0;
    byte cnt_b=0;
    byte cnt_d=0;
    byte cnt_c=0;
    int i;
    String value_t;
    String name_t;

    for ( i = 0; i < server.args(); i++ ) {
      value_t = server.arg ( i );
      name_t = server.argName ( i );
      if(name_t=="mode" || name_t=="mode[]"){
        from_[mode_cnt] = value_t;
        mode_cnt++;
      }

      if(name_t=="mode_addr_to" || name_t=="mode_addr_to[]"){
        to_[cnt_a] = value_t;
        cnt_a++;
      }

      if(name_t=="mode_mode" || name_t=="mode_mode[]"){
        mode_[cnt_b] = StringToInt(value_t);
        cnt_b++;
      }

      if(name_t=="mode_check" || name_t=="mode_check[]"){
        check[cnt_d] = value_t;
        cnt_d++;
      }

      if(name_t=="mode_val" || name_t=="mode_val[]"){
        val[cnt_c] = value_t;
        cnt_c++;
      }
    }

    JsonArray& mode_to = root.createNestedArray("to");
    JsonArray& mode_from = root.createNestedArray("from");
    JsonArray& mode_mo = root.createNestedArray("mode");
    JsonArray& mode_ch = root.createNestedArray("check");
    JsonArray& mode_val = root.createNestedArray("val");

    for ( i = 0; i < mode_cnt; i++ ) {
      mode_to.add(to_[i]);
      mode_from.add(from_[i]);
      mode_mo.add(mode_[i]);
      mode_ch.add(check[i]);
      mode_val.add(val[i]);
    }
    File configFile = SPIFFS.open("/config/"+url+".json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing"); 
      return false;
    }else{
      root.printTo(configFile);
      configFile.close();
      reSubscribe();
    }
  }

  JsonArray& data = root.createNestedArray("mode");
  JsonArray& data_m = root.createNestedArray("mode_mode");
  JsonArray& data_a = root.createNestedArray("mode_addr_to");
  JsonArray& data_c = root.createNestedArray("mode_check");
  JsonArray& data_v = root.createNestedArray("mode_val");
  for (int j=0;j<mode_cnt;j++){
    data.add(from_[j]);
    data_a.add(to_[j]);
    data_m.add(mode_[j]);
    data_c.add(check[j]);
    data_v.add(val[j]);
  }

  root["id"] = url;
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void ReSender::configJson(){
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
};
/*void ReSender::val(JsonVariant root){
}*/

void ReSender::reSubscribe(){
  for ( byte i = 0; i < mode_cnt; i++ ) {
    subscribe_value(from_[i]);
  }
}

void ReSender::dataIn(String addr,String val_s){
  for ( byte i = 0; i < mode_cnt; i++ ) {
    if(from_[i]!=addr){
      continue;
    } 
    if(check[i]!="" && check[i]!=val_s){
      continue;
    }    
    String val_ = val_s;
    if(val[i]!=""){
      val_ = val[i];
    }else{
      if(mode_[i]==1){//transit

      }else if(mode_[i]==2){//didgi invert
        val_=(val_=="0"?"255":"0");
      }
    }
    pub_value(to_[i],val_);
  }
}

void ReSender_Model_init()  {
  const String NAME_[] = RESENDER;

  int cnt=COUNT(NAME_);
  for(int i=0;i<cnt;i++){
    addModel(new ReSender(i,NAME_[i]));
  }
}
