class EncoderMY : public BaseModule { 
  public:  
    EncoderMY(const uint8_t [3],String name = "encoder");  
    void loop();
    void loopFast();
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

    uint8_t pins_btn;
    Rotary enc = Rotary();

    byte mode_cnt = 0;

    String baseJson="/pages_base/encoder.json";
    String name;
    String url;

    String buttom_mqtt = "m/encoder_btn";
    byte buttom_mode = 2;
    byte value=0;

    byte mode[10];
    String addr[10];
    float val_max[10];
    float val_min[10];
    float val_delta[10];
    float val_mode[10];

    #ifdef UN_drebizg
      word last_satate_dreb[UN_drebizg];
      byte last_satate_dreb_cnt=0;
    #endif
};

void EncoderMY::configJson(){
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

  if(pins_btn<=0){
    removeItemByName(JSON["data"],"buttom_mqtt");
    removeItemByName(JSON["data"],"buttom_mode");
  }

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

void EncoderMY::loadData(){

}

EncoderMY::EncoderMY(const uint8_t pins[3],String name_){
  url="encoder-"+String(pins[0]);
  name=name_;

  //enc =  Rotary(D4,D5);
  enc.init(pins[0],pins[1]);
  pins_btn = pins[2];
  if(pins_btn>0){
    pinMode(pins_btn, INPUT);
  }
  enc.begin();

  configJson();
  
  loadData();
}

void EncoderMY::loopFast(){
    unsigned char result = enc.process();
    if (result) {
        to_debug(3,"encoder",result == DIR_CW ? "Right" : "Left");
    }
}

void EncoderMY::loop(){
  int buf = digitalRead(pins_btn);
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

  local_pub(url+".btn",value);
/*  #ifdef MQTT_CLIENT
    if(value){
        mqtt_pub(mqtt, "255");
    }else{
        mqtt_pub(mqtt, "0");
    }
  #endif*/
}

void EncoderMY::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool EncoderMY::config_http(String url_){
  uint8_t i;

  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){
    mode_cnt=0;

    buttom_mqtt = (String)server.arg("buttom_mqtt_type")+(String)server.arg("buttom_mqtt");
    buttom_mode = StringToInt(server.arg("buttom_mode"));

    //byte mode[10];
    //String addr[10];
    //float val_max[10];
    //float val_min[10];
    //float val_delta[10];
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

  root["buttom_mqtt"]=buttom_mqtt;
  root["buttom_mode"]=buttom_mode;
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
    mode_a.add(addr);
  }
   //тут делаем запись в фаил


  JsonArray& data = root.createNestedArray("mode");
  JsonArray& data_t = root.createNestedArray("mode_type");
  JsonArray& data_m = root.createNestedArray("mode_mode");

  for (int j=0;j<mode_cnt;j++){
    data.add(addr[j].substring(1));
    data_t.add(addr[j].substring(0,1));
    data_m.add(mode[i]);
  }
  root["buttom_mqtt_type"]=buttom_mqtt.substring(0,1);
  root["buttom_mqtt"]=buttom_mqtt.substring(1);
  
  root["id"]="encoder";
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void EncoderMY::val(JsonVariant root){
  /*JsonArray& array = root;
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
  #endif*/
}

void EncoderMY::addrIn(String a,String b,String c,byte d){
    
}

#ifdef MQTT_CLIENT
    void EncoderMY::mqttIn(String a,String b,byte c ,String d){

    }
#endif

void EncoderMY_Model_init()  {
  //addModel(new EncoderMY());

  constexpr uint8_t  CODE_[][3] = ENCODER;
  #ifdef ENCODER_NAME
    const String NAME_[] = ENCODER_NAME;
  #endif

  int cnt=COUNT(CODE_);
  for(int i=0;i<cnt;i++){
    #ifdef ENCODER_NAME
      addModel(new EncoderMY(CODE_[i],NAME_[i]));
    #else
      addModel(new EncoderMY(CODE_[i]));
    #endif
  }
}