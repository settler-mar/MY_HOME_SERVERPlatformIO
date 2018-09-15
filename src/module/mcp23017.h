class MCP23017Model : public BaseModule { 
  public:  
    MCP23017Model(uint8_t,String name_="MCP23017");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    #ifdef MQTT_CLIENT
        void mqttIn(String,String,byte,String);
    #endif
    void addrIn(String,String,String,byte);

  private:
    void configJson();
    void init();
    void save();
    void load();
    void updateOutPin(byte,String,byte);
    Adafruit_MCP23017 mcp;
    
    String baseJson="/pages_base/mcp23017.json";
    uint8_t addr;
    String name;
    String url;

    word role=255;
    word invert=0;
    word mode=0;
    word timer[16];

    word last_satate;

    #ifdef UN_drebizg
      word last_satate_dreb[UN_drebizg];
      byte last_satate_dreb_cnt=0;
    #endif

    #ifdef MQTT_CLIENT
      String mqtt;
    #endif
};

void MCP23017Model::configJson(){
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

void MCP23017Model::init(){
  #ifdef MQTT_CLIENT
    if(role!=65535){
      mqtt_add_out(mqtt+"/#");
    }
  #endif

  word val=1;
  for (int j=0;j<16;j++){
    if(val & role){
      mcp.pinMode(j, INPUT);
      mcp.pullUp(j, LOW);  // turn on a 100K pullup internally
      //mcp.setupInterruptPin(j,CHANGE);
    }else{
      mcp.pinMode(j, OUTPUT);
    }
    //mcp.digitalWrite(j, LOW);
    val=val*2;
  }
}

void MCP23017Model::save(){
  File configFile = SPIFFS.open("/config/mcp-"+PrintBytes(addr)+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open MCP23017 config file for writing");
    return;
  }

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();
  
  #ifdef MQTT_CLIENT
      root["mqtt"]=mqtt;
  #endif

  root["invert"]=invert;
  root["role"]=role;
  root["mode"]=mode;

  root.printTo(configFile);
  configFile.close();

  init();
}

MCP23017Model::MCP23017Model(uint8_t addr_,String name_){
  url="mcp23017-"+PrintBytes(addr_);

  addr=addr_;
  name=name_;
  mcp.begin(addr);      // use default address 0
  //mcp.setupInterrupts(true,false,LOW);
  configJson();
  load();
  init();

  last_satate=mcp.readGPIOAB();
}

void MCP23017Model::load(){
  DynamicJsonBuffer jsonBuffer;
  
  File configFile = SPIFFS.open("/config/mcp-"+PrintBytes(addr)+".json", "r");
  if (!configFile) {
    configFile = SPIFFS.open("/mcp.json", "r");
    if (!configFile) {
      Serial.println("Failed to open MCP config file for reding");
      return;
    }
  }
  
  String line = configFile.readStringUntil('\n');
      //Serial.println(line);
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
   Serial.println("parseObject() failed");
   return;
  }

  #ifdef MQTT_CLIENT
    mqtt = root["mqtt"].as<String>();
  #endif

  role = StringToWord(root["role"].as<String>());
  invert = StringToWord(root["invert"].as<String>());
  mode = StringToWord(root["mode"].as<String>());
}

bool MCP23017Model::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){

    #ifdef MQTT_CLIENT     
      mqtt =server.arg("mqtt");
      if(role!=65535){
        mqtt_add_out(mqtt+"/#");
      }
    #endif

    role=0;
    invert=0;
    mode=0;
    if(server.hasArg("role")){
      role=StringToInt(server.arg("role"));
    }
    if(server.hasArg("mode")){
      mode=StringToInt(server.arg("mode"));
    }
    if(server.hasArg("invert_")){
      invert=StringToInt(server.arg("invert_"));
    }

    for ( uint8_t i = 0; i < server.args(); i++ ) {
      if(server.argName ( i )=="role[]"){
        role=role+StringToInt(server.arg ( i ));
      }
      if(server.argName ( i )=="invert_[]"){
        invert=invert+StringToInt(server.arg ( i ));
      }
      if(server.argName ( i )=="mode[]"){
        mode=mode+StringToInt(server.arg ( i ));
      }
    }
  }
  
  JsonArray& data = root.createNestedArray("role");
  JsonArray& data_v = root.createNestedArray("val");
  word val=1;
  for (int j=0;j<16;j++){
    if(val & role){
      data.add(val);
    }
    if(val & last_satate){
      data_v.add(val);
    }
    val=val*2;
  }
  
  JsonArray& data2 = root.createNestedArray("invert_");
  val=1;
  for (int j=0;j<16;j++){
    if(val & invert){
      data2.add(val);
    }
    val=val*2;
  }

  JsonArray& data3 = root.createNestedArray("mode");
  val=1;
  for (int j=0;j<16;j++){
    if(val & mode){
      data3.add(val);
    }
    val=val*2;
  }

  #ifdef MQTT_CLIENT
    root["mqtt"]=mqtt;
  #endif

  root["id"]="mcp";
  root["local_name"]=url;

  if (server.hasArg("id")){
    save();
    root["msg"]="Data updated.";
  }

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void MCP23017Model::loop(){
  word val=1;

  if(mode>0){ 
    word t=mode & (65535^role);
    for (int j=0;j<16;j++){
      if(val & t){
        timer[j]++;
        if(timer[j]>=pulse_perion){
          timer[j]=0;
          mcp.digitalWrite(j, LOW);
          local_pub(url+"."+String(j),0);
          if(j>0){
            last_satate=last_satate&(65535-(1<<j));
          }else{
            last_satate=last_satate&(65534);   
          };
        }
      }
      val=val*2;
    }
  }
  
  if(role==0)return;
  uint8_t buf=mcp.readGPIOAB();
  uint8_t t_buf;
  buf= role & buf;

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
    t_buf=255^buf;
    buf = (last_satate & buf) | (t_buf & t_buf_n);
  #endif

  t_buf=buf ^ last_satate;
  if(t_buf==0)return;
  last_satate=buf;
  buf = buf ^ invert;

  
  val=1;
  byte out;
  for (int j=0;j<16;j++){
    if(val & t_buf & role){
      out = (val & last_satate)?255:0;
      #ifdef MQTT_CLIENT
        mqtt_pub(mqtt+"/"+String(j), String(out));
      #endif

      local_pub(url+"."+String(j),out);
    }
    val=val*2;
  }
}

void MCP23017Model::updateOutPin(byte j,String val_s,byte inv){
  word role_t = role;
  if(j>0){
    role_t=role_t>>j;
  }
  if(role_t&1)return;
  byte val=(val_s=="0"?0:1);
  if(j>0){
    last_satate=last_satate&(65535-(1<<j));
    if(val==1){
      last_satate=last_satate+(1<<j); 
    }
  }else{
    last_satate=last_satate&(65534);   
    if(val==1){
       last_satate=last_satate+1;     
    }
  };
  
  val=val^inv;

  //Serial.print(val);
  //Serial.print(" ");
  //Serial.println(inv);
  
  local_pub(url+"."+String(j),(val&1)==0?0:255);
  

  val=((val&1)==0?LOW:HIGH);
  //Serial.println(val);
  //Serial.println(" ");
  mcp.digitalWrite(j, val);
  

  if(val){
    timer[j]=0;
    //mcp_status=mcp_status|(1<<j);
  }else{
    //mcp_status=(mcp_status|(1<<j))^(1<<j);
  }
}

#ifdef MQTT_CLIENT
  void MCP23017Model::mqttIn(String mqtt_full,String mqtt08,byte j,String val_s){
    if(mqtt08!=mqtt)return;

    word inv = invert;
    if(j>0){
        inv=inv>>j;
    }
    inv = inv & 1;
    updateOutPin(j,val_s,(inv==1?1:0));
  }
#endif

void MCP23017Model::addrIn(String addr,String val,String addr08,byte j){
    if(addr08!=url)return;
    updateOutPin(j,val,0);
}

void MCP23017Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void MCP23017Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray& array2=data.createNestedArray("data");

  word val=1;
  for (int j=0;j<16;j++){
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+"."+String(j);
    if(val & role){
      data["type"]="in.didgi";
    }else{
      data["type"]="out.didgi";
    }
    if(val & last_satate){
      data["val"]=255;
    }else{
      data["val"]=0; 
    }
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt+"/"+String(j);
    #endif

    val=val*2;
  }
}

void MCP23017Model_init()  {
    constexpr uint8_t ADDR[] = MCP23017;
    #ifdef MCP23017_NAME
      const String NAME_[] = MCP23017_NAME;
    #endif

    int cnt=COUNT(ADDR);
    for(int i=0;i<cnt;i++){
      #ifdef MCP23017_NAME
        addModel(new MCP23017Model(ADDR[i],NAME_[i]));
      #else
        addModel(new MCP23017Model(ADDR[i]));
      #endif
    }
  }