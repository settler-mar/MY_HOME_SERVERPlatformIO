class PIDModel : public BaseModule { 
  public:  
    PIDModel(uint8_t p,String name_="PID");  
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
    void dataIn(String,String);
    String baseJson="/pages_base/pid.json";
    
    String pid_temp_in_mqtt[10];
    float  pid_temp_in[10];
    double  pid_in;
    byte   pid_temp_in_cnt;
    String pid_z_mqtt;
    double  pid_z;
    String pid_out_mqtt;
    String pid_out_mqtt_z;
    String pid_temp_in_v;
    String pid_out_relay_mqtt;
    byte pid_relay_status;
    double  pid_out_t;
    double  pid_out;
    float pid_out_d;
    float  pid_out_max;
    double  pid_p;
    double  pid_i;
    double  pid_d;
    byte   pid_time;

    PID PIDtemp;

    byte pin;
    String name;
    String url;

    int intrval;
};

void PIDModel::configJson(){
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

PIDModel::PIDModel(uint8_t p,String name_){
  name=name_;
  pin=p;
  url="PID-"+String(pin);

  PIDtemp.config(&pid_in, &pid_out, &pid_z, 2.0, 5.0, 1.0);

  for (int j=0;j<10;j++){
    pid_temp_in_mqtt[j]="";
    pid_temp_in[j]=0;
  }
  pid_temp_in_cnt=0;
  pid_z_mqtt="m/pid/in";
  pid_z=24.3;
  pid_out_mqtt="m/pid/out_val";
  pid_out_mqtt_z="m/pid/pid_out_mqtt_z";
  pid_temp_in_v="m/pid/pid_temp_in";
  pid_out_relay_mqtt="m/pid/relay";
  pid_out_max=90;
  pid_p=8.6;
  pid_i=0.5;
  pid_d=1.1;
  pid_time=10;
  pid_out_d=1.0;
  pid_relay_status=0;
  pid_out_t=25;

  PIDtemp.SetMode(AUTOMATIC);

  configJson();
  load();


  PIDtemp.SetOutputLimits(20, pid_out_max);
  PIDtemp.SetTunings(pid_i, pid_i, pid_d);

  to_debug(2,"PID init",name_);
}

void PIDModel::upd(){
    for(byte i=0;i<pid_temp_in_cnt;i++  ) {
        mqtt_add_out_mode(pid_temp_in_mqtt[i]);
    }
    mqtt_add_out_mode(pid_z_mqtt);
    mqtt_add_out_mode(pid_out_mqtt);
} 

void PIDModel::load(){
      DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/pid.json", "r");
    to_debug(3,"Failed to open PID config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
    //Serial.println(line);
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
   Serial.println("parseObject() failed");
  }else{
    for( const auto& value : root["pid_temp_in_mqtt"].as<JsonArray>() ) {
      pid_temp_in_mqtt[pid_temp_in_cnt]=value.as<String>();
      pid_temp_in_cnt++;
    }
      
    pid_z = StringToFloat(root["pid_z"].as<String>());
    pid_z_mqtt = root["pid_z_mqtt"].as<String>();
    pid_out_mqtt = root["pid_out_mqtt"].as<String>();
    pid_out_mqtt_z = root["pid_out_mqtt_z"].as<String>();
    pid_temp_in_v = root["pid_temp_in_v"].as<String>();
    pid_out_relay_mqtt = root["pid_out_relay_mqtt"].as<String>();
    pid_out_max = StringToFloat(root["pid_out_max"].as<String>());
    pid_p = StringToFloat(root["pid_p"].as<String>());
    pid_i = StringToFloat(root["pid_i"].as<String>());
    pid_d = StringToFloat(root["pid_d"].as<String>());
    pid_time = StringToInt(root["pid_t"].as<String>());
    if(pid_time<3)pid_time=3;
    pid_out_d = StringToFloat(root["pid_out_d"].as<String>());

    upd();
  }
}

void PIDModel::mqttIn(String mqtt_str,String mqtt08,byte index,String val_s){
    mqtt_str="m"+mqtt_str;
    dataIn(mqtt_str,val_s);
}

void PIDModel::addrIn(String addr,String val,String addr08,byte j){
    addr="l"+addr;
    dataIn(addr,val);
}

void PIDModel::dataIn(String mqtt_str,String val_s){
    for(byte i=0;i<pid_temp_in_cnt;i++  ) {
        if(pid_temp_in_mqtt[i]==mqtt_str){
            pid_temp_in[i]=StringToFloat(val_s);
        }
    }

    if((pid_z_mqtt==mqtt_str) || (mqtt_str=="l"+url+".temp_z")){
        pid_z=StringToFloat(val_s);
        save();
        local_pub(url+".temp_z",pid_z); 
    }

    if(pid_out_mqtt==mqtt_str){
        pid_out_t=StringToFloat(val_s);
        //сильное охлаждение
        if(pid_out_t<pid_out-pid_out_d && pid_relay_status==0){
            pid_relay_status=255;
            pub_value(pid_out_relay_mqtt,255);
        }

        //перегрев
        if(pid_out_t>pid_out+pid_out_d && pid_relay_status!=0){
        pid_relay_status=0;
            pub_value(pid_out_relay_mqtt,0);
        }
    }
}

bool PIDModel::save(){
  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  root["pid_z"]=pid_z;
  root["pid_temp_in_v"]=pid_temp_in_v;
  root["pid_out_relay_mqtt"]=pid_out_relay_mqtt;
  root["pid_out_max"]=pid_out_max;
  root["pid_p"]=pid_p;
  root["pid_i"]=pid_i;
  root["pid_d"]=pid_d;
  root["pid_t"]=pid_time;
  root["pid_out_d"]=pid_out_d;

  root["pid_z_mqtt"]=pid_z_mqtt;
  root["pid_out_mqtt"]=pid_out_mqtt;
  root["pid_out_mqtt_z"]=pid_out_mqtt_z;

  JsonArray& data = root.createNestedArray("pid_temp_in_mqtt");
  for (int j=0;j<pid_temp_in_cnt;j++){
    data.add(pid_temp_in_mqtt[j]);
  }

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

bool PIDModel::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("pid_z_mqtt")){
    pid_temp_in_cnt=0;

    if(server.hasArg("pid_temp_in_mqtt_type")){
      pid_temp_in_mqtt[0]=(String)server.arg("pid_temp_in_mqtt_type");
    }
    for ( uint8_t i = 0; i < server.args(); i++ ) {
      if(server.argName ( i )=="pid_temp_in_mqtt_type[]"){
        pid_temp_in_mqtt[pid_temp_in_cnt] = (String)server.arg ( i );
        pid_temp_in_cnt++;
      }
    }

    pid_temp_in_cnt=0;
    if(server.hasArg("pid_temp_in_mqtt")){
      pid_temp_in_mqtt[0]=pid_temp_in_mqtt[0]+(String)server.arg("pid_temp_in_mqtt");
      pid_temp_in_cnt=1;
    }
    for ( uint8_t i = 0; i < server.args(); i++ ) {
      if(server.argName ( i )=="pid_temp_in_mqtt[]"){
        pid_temp_in_mqtt[pid_temp_in_cnt]=pid_temp_in_mqtt[pid_temp_in_cnt]+(String)server.arg ( i );
        pid_temp_in_cnt++;
      }
    }

    pid_z = StringToFloat(server.arg("pid_z"));
    pid_z_mqtt = server.arg("pid_z_mqtt_type")+server.arg("pid_z_mqtt");
    pid_out_mqtt = server.arg("pid_out_mqtt_type")+server.arg("pid_out_mqtt");
    pid_out_mqtt_z = server.arg("pid_out_mqtt_z_type")+server.arg("pid_out_mqtt_z");
    pid_temp_in_v = server.arg("pid_temp_in_v");
    pid_out_relay_mqtt = server.arg("pid_out_relay_mqtt_type")+server.arg("pid_out_relay_mqtt");
    pid_out_max = StringToFloat(server.arg("pid_out_max"));
    pid_p = StringToFloat(server.arg("pid_p"));
    pid_i = StringToFloat(server.arg("pid_i"));
    pid_d = StringToFloat(server.arg("pid_d"));
    pid_out_d = StringToFloat(server.arg("pid_out_d"));
    pid_time = StringToInt(server.arg("pid_t"));
    if(pid_time<3)pid_time=3;

    PIDtemp.SetOutputLimits(25, pid_out_max);
    PIDtemp.SetTunings(pid_i, pid_i, pid_d);
  }

  root["pid_z"]=pid_z;
  root["pid_temp_in_v"]=pid_temp_in_v;
  root["pid_out_max"]=pid_out_max;
  root["pid_p"]=pid_p;
  root["pid_i"]=pid_i;
  root["pid_d"]=pid_d;
  root["pid_t"]=pid_time;
  root["pid_out_d"]=pid_out_d;

  if (server.hasArg("pid_z_mqtt")){
    if(save()){
      root["msg"]="Data updated.";   
    }else{
      root["err"]="Data updated error.";
    }
  }
  
  JsonArray& data = root.createNestedArray("pid_temp_in_mqtt");
  JsonArray& data_t = root.createNestedArray("pid_temp_in_mqtt_type");

  for (int j=0;j<pid_temp_in_cnt;j++){
    //to_debug(3,pid_temp_in_mqtt[j]);
    data.add(pid_temp_in_mqtt[j].substring(1));
    data_t.add(pid_temp_in_mqtt[j].substring(0,1));
  }

  root["pid_z_mqtt"]=pid_z_mqtt.substring(1);
  root["pid_z_mqtt_type"]=pid_z_mqtt.substring(0,1);
  root["pid_out_mqtt"]=pid_out_mqtt.substring(1);
  root["pid_out_mqtt_type"]=pid_out_mqtt.substring(0,1);
  root["pid_out_mqtt_z"]=pid_out_mqtt_z.substring(1);
  root["pid_out_mqtt_z_type"]=pid_out_mqtt_z.substring(0,1);
  root["pid_out_relay_mqtt"]=pid_out_relay_mqtt.substring(1);
  root["pid_out_relay_mqtt_type"]=pid_out_relay_mqtt.substring(0,1);

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void PIDModel::loop(){
  byte temp_period=(t_sec % (pid_time * T_PERIOD));
  if(temp_period!=T_PERIOD) return;

  //level= PIDRead(pin);
  #ifdef MQTT_CLIENT
    //mqtt_pub(mqtt,String(level));
  #endif
  //local_pub(url,level);

      //Serial.print("t_sec= ");
    //Serial.println(t_sec);
    byte k;
    byte i;
    k=0;
    pid_in=0;
    for(i=0;i<pid_temp_in_cnt;i++  ) {
      if(pid_temp_in[i]!=0){
        k++;
        pid_in=pid_in+pid_temp_in[i];
      }
    }
    if(k==0)return;
    pid_in=pid_in/k;
    PIDtemp.Compute();
    /*Serial.print("pid_in= ");
    Serial.println(pid_in);
    Serial.print("pid_z= ");
    Serial.println(pid_z);
    Serial.print("pid_out= ");
    Serial.println(pid_out);
    Serial.print("pid_relay_status= ");
    Serial.println(pid_relay_status);
    Serial.println();*/
    pub_value(pid_out_mqtt_z,pid_out);
    local_pub(url+".temp_out",pid_out); 
    pub_value(pid_temp_in_v,pid_in);
    local_pub(url+".temp_sr",pid_in); 
    pub_value(pid_z_mqtt,pid_z);
    local_pub(url+".temp_z",pid_z); 
        
    //сильное охлаждение
    if(pid_out_t<pid_out-pid_out_d /*&& pid_relay_status==0*/){
      pid_relay_status=255;
      pub_value(pid_out_relay_mqtt,255);
      local_pub(url+".relay",255); 
    }

    //перегрев
    if(pid_out_t>pid_out+pid_out_d /*&& pid_relay_status!=0*/){
      pid_relay_status=0;
      pub_value(pid_out_relay_mqtt,0);
      local_pub(url+".relay",0); 
    }
}

void PIDModel::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void PIDModel::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;

  JsonArray& array2=data.createNestedArray("data");
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".temp_sr";
    data["type"]="in.analog";
    data["min"]="-40";
    data["max"]="150";
    data["val"]=pid_in;
    data["mqtt"]=pid_temp_in_v.substring(1);
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".temp_z";
    data["type"]="out.analog";
    data["min"]="-40";
    data["max"]="150";
    data["val"]=pid_z;
    data["mqtt"]=pid_z_mqtt.substring(1);
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".temp_out";
    data["type"]="in.analog";
    data["min"]="-10";
    data["max"]="50";
    data["val"]=pid_out;
    data["mqtt"]=pid_out_mqtt_z.substring(1);
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".relay";
    data["type"]="in.didgi";
    data["val"]=pid_relay_status;
    data["mqtt"]=pid_out_relay_mqtt.substring(1);
  }
}

void PIDModel_init(){
    const String NAME_[] = PID_NAME;

    int cnt=COUNT(NAME_);
    for(int i=0;i<cnt;i++){
      addModel(new PIDModel(i,NAME_[i]));
    }
}