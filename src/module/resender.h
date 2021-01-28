class ReSender : public BaseModule { 
  public:  
    ReSender(int, String);  
    void menuItem(JsonDocument& root);
    bool config_http(String url);
    void dataIn(String addr,String val_s);
    void loop();
    String get_name(){return url;};

  private:
    void configJson();
    void reSubscribe();
    void load();
    bool save();
    void delay_process();
    void fade_process();

    String baseJson="/pages_base/rewriter.json";
    String name;
    String url;

    byte mode_cnt = 0;
    String to_[maxLineCount];
    String from_[maxLineCount];
    byte mode_[maxLineCount];
    String check[maxLineCount];
    String val[maxLineCount];
    String params[maxLineCount];

    long values_byte[maxLineCount];//для храннения прошллого знаения
    long values_t[maxLineCount];//для храннения промежуточного знаения
    long values_param[maxLineCount];//для храннения параметров длярасчетов знаения
 
    boolean has_delay=false;
    boolean has_fade=false;
    String delay_value[maxLineCount];
    unsigned long delay_time[maxLineCount]; 
};

ReSender::ReSender(int i,String name_){
  name=name_;
  url="rewriter-"+String(i);

  configJson();
  load();
}

void ReSender::delay_process(){
  boolean w_do = false;
  for(int i=0;i<maxLineCount;i++){
    if(delay_time[i]>0){
      if(delay_time[i]<millis()){
        pub_value(to_[i],delay_value[i]);
        delay_time[i] = 0;
      }else{
        w_do = true;
      }
    }
  }
  has_delay = w_do;
}

void ReSender::fade_process(){
  boolean w_do = false;
  for ( byte i = 0; i < mode_cnt; i++ ) {
    if(mode_[i]==5 or mode_[i]==6){ //fade
      if(values_t[i]!=values_byte[i]){
        Serial.println("Fade update");
        Serial.print(values_t[i]);
        Serial.print(" + ");
        Serial.print(values_param[i]);
        Serial.print(" => ");
        Serial.println(values_byte[i]);
        values_t[i]+=values_param[i];
        
        if(values_param[i]>0){
          if(values_t[i]>values_byte[i]){
            values_t[i]=values_byte[i];
          }else{
            w_do=true;
          }
        }else{  
          if(values_t[i]<values_byte[i]){
            values_t[i]=values_byte[i];
          }else{
            w_do=true;
          }
        }

        pub_value(to_[i],String(values_t[i]));
      }
    }
  }
  has_fade=w_do;
}

void ReSender::loop(){
  if(has_delay) delay_process();
  if(has_fade) fade_process();
}

void ReSender::load(){
  DynamicJsonDocument root(2048);

  File configFile = FileFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open RESENDER config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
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
    params[i]=root["params"][i].as<String>();
  }

  reSubscribe();
}

void ReSender::menuItem(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool ReSender::save(){
  DynamicJsonDocument root(3000);
  JsonArray mode_to = root.createNestedArray("to");
  JsonArray mode_from = root.createNestedArray("from");
  JsonArray mode_mo = root.createNestedArray("mode");
  JsonArray mode_ch = root.createNestedArray("check");
  JsonArray mode_val = root.createNestedArray("val");
  JsonArray mode_params = root.createNestedArray("params");

  for (byte i = 0; i < mode_cnt; i++ ) {
    mode_to.add(to_[i]);
    mode_from.add(from_[i]);
    mode_mo.add(mode_[i]);
    mode_ch.add(check[i]);
    mode_params.add(params[i]);
    mode_val.add(val[i]);
  }
  File configFile = FileFS.open("/config/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing"); 
    return false;
  }
  
  serializeJson(root, configFile);
  configFile.close();
  reSubscribe();
  return true;
}

bool ReSender::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonDocument root(3000);

  if (server.hasArg("id")){
    mode_cnt=0;
    byte cnt_a=0;
    byte cnt_b=0;
    byte cnt_d=0;
    byte cnt_c=0;
    byte cnt_e=0;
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

      if(name_t=="mode_type" || name_t=="mode_type[]"){
        mode_[cnt_b] = StringToInt(value_t);
        cnt_b++;
      }

      if(name_t=="mode_check" || name_t=="mode_check[]"){
        check[cnt_d] = value_t;
        cnt_d++;
      }

      if(name_t=="mode_params" || name_t=="mode_params[]"){
        params[cnt_e] = value_t;
        cnt_e++;
      }

      if(name_t=="mode_val" || name_t=="mode_val[]"){
        val[cnt_c] = value_t;
        cnt_c++;
      }
    }

    if(save()){
      root["msg"]="Data updated.";   
    }else{
      root["err"]="Data updated error.";
    }
  }

  JsonArray data = root.createNestedArray("mode");
  JsonArray data_m = root.createNestedArray("mode_type");
  JsonArray data_a = root.createNestedArray("mode_addr_to");
  JsonArray data_c = root.createNestedArray("mode_check");
  JsonArray data_p = root.createNestedArray("mode_params");
  JsonArray data_v = root.createNestedArray("mode_val");
  for (int j=0;j<mode_cnt;j++){
    data.add(from_[j]);
    data_a.add(to_[j]);
    data_m.add(mode_[j]);
    data_c.add(check[j]);
    data_v.add(val[j]);
    data_p.add(params[j]);
  }

  root["id"] = url;
  String out;
  serializeJson(root, out);
  server.send ( 200, "text/html", out );
  return true;
}

void ReSender::configJson(){
  File configFile = FileFS.open(baseJson, "r");
  if (!configFile) {
    to_debug(3,"Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(2048);
  deserializeJson(JSON, buf.get());


  JSON["title"]=name;
  JSON["url"]="/"+url;

  addProtocolList(JSON);
  setMaxListLen(JSON, maxLineCount);

  configFile = FileFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
};
/*void ReSender::val(JsonDocument& root){
}*/

void ReSender::reSubscribe(){
  for ( byte i = 0; i < mode_cnt; i++ ) {
    subscribe_value(from_[i]);

    if(params[i].length()<5) continue;
    
    DynamicJsonDocument JSON(1024);
    deserializeJson(JSON, params[i]);
    if(JSON.containsKey("if")){
      byte if_size = JSON["if"].size();
      String addr;
      for ( byte j = 0; j < if_size; j++ ) {
        ArrAddAddrArhiveIfStr(JSON["if"][j][0]);
        ArrAddAddrArhiveIfStr(JSON["if"][j][2]);
      }
    }
    ArrAddAddrArhiveIfStrTestKey(JSON,"a");
    ArrAddAddrArhiveIfStrTestKey(JSON,"b");
    ArrAddAddrArhiveIfStrTestKey(JSON,"c");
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
    DynamicJsonDocument JSON(1024);
    if(params[i].length()>5){
      Serial.println(params[i]);
      deserializeJson(JSON, params[i]);
      if (JSON.isNull()) {
        to_debug(3,"parse cron param failed",i);
        continue;
      }

      if(JSON.containsKey("if")){
        boolean is_or = JSON.containsKey("if_is_or");
        byte if_size = JSON["if"].size();
        boolean result = !is_or;
        for ( byte j = 0; j < if_size; j++ ) {
          String addr;
          JsonArray array = JSON["if"][j];
          float v1 = StrToMemory(array[0]);
          float v2 = StrToMemory(array[2]);

          if(comparison(v1,array[1].as<String>(),v2)){
            if (is_or){
              result = false;
              break;
            }
          }else{
            if (!is_or){
              result = false;
              break;
            }
          }          
        }
        if(!result) continue;
      }
    }
    if(val[i]!=""){
      val_ = val[i];
    }else{
      double v = StringToWord(val_);
      if(mode_[i]==1){//transit

      }else if(mode_[i]==2){//didgi invert
        val_=(val_=="0"?"255":"0");
      }else if(mode_[i]==3){//min-max
        double min_v = JSON["min"];
        double max_v = JSON["max"];
        if(JSON.containsKey("min_in")){
          double min_in = JSON["min_in"];
          double max_in = JSON["max_in"];

          if(v>max_in)v=max_in;
          if(v<min_in)v=min_in;
          v = min_v+(max_v-min_v)*(v-min_in)/(max_in-min_in);
        }else{
          if(v>max_v)v=max_v;
          if(v<min_v)v=min_v;
        }
        val_=String(v);
      }else if(mode_[i]==4){ //triger
        values_byte[i] = values_byte[i]==255?0:255;
        val_=String(values_byte[i]);
      }else if(mode_[i]==5 or mode_[i]==6){ //fade
        values_byte[i]=StringToFloat(val_);
        if(mode_[i]==5){ // fade time
          values_param[i]=(values_byte[i] - values_t[i])/(JSON["time"].as<long>()*T_PERIOD);
        }
        if(mode_[i]==6){ // fade step
          if(values_byte[i] < values_t[i]){
            values_param[i]=-JSON["step"].as<long>();
          }else{
            values_param[i]=JSON["step"].as<long>();
          }
        }
        has_fade=true;
        continue;
      }else if(mode_[i]>=20){
        float a = StrToMemoryWithValidate(JSON,"a",1);
        float b = StrToMemoryWithValidate(JSON,"b",1);
        float c = StrToMemoryWithValidate(JSON,"c",1);

        if(mode_[i]==20){// 20 a*(x+b)+c
          v=a*(v+b)+c;
        }else if(mode_[i]==21){// 21 a/(x+b)+c
          v=a*(v+b)+c;
        }
        val_=String(v);
      }else{
        continue;
      }
    }

    if(params[i].length()>5 && JSON.containsKey("delay")){
      has_delay=true;
      delay_value[i]=val_;
      delay_time[i]=millis()+JSON["delay"].as<int>(); 
    }else{
      pub_value(to_[i],val_);
    }
  }
}

void ReSender_Model_init()  {
  const String NAME_[] = RESENDER;

  int cnt=COUNT(NAME_);
  for(int i=0;i<cnt;i++){
    addModel(new ReSender(i,NAME_[i]));
  }
}
