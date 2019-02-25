#define TYPE_PCF8574 1
#define TYPE_MCP23017 2
#define TYPE_PCA9555 3

struct GPIO_EXP_STRUCT {
  uint8_t   addr;
  byte      type;
  String    name;
};

class GPIO_EXP_Model : public BaseModule { 
  public:  
    GPIO_EXP_Model(GPIO_EXP_STRUCT);  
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
    void update_role();
    void updateOutPin(byte,String,byte,byte);
    byte type;
    
    uint16_t readGPIO();
    void writeByte(byte, byte);	
	void writeWord(byte, uint16_t);
    void writeWordA(byte, uint16_t);
    void write(uint16_t);

    String baseJson;
    uint8_t addr;
    String name;
    String url;

    byte pin_cnt;
    word role=255;
    word invert=0;
    word mode=0;
    word timer[16];

    word last_satate=0;

    #ifdef UN_drebizg
      word last_satate_dreb[UN_drebizg];
      byte last_satate_dreb_cnt=0;
    #endif

    #ifdef MQTT_CLIENT
      String mqtt;
    #endif
};

void GPIO_EXP_Model::configJson(){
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

void GPIO_EXP_Model::init(){

  #ifdef MQTT_CLIENT
    if((~role)!=0){
      mqtt_add_out(mqtt+"/#");
    }
  #endif

  update_role();
}

void GPIO_EXP_Model::update_role(){
  if(type == TYPE_MCP23017){
    writeWordA(0x00, role);
  }  

  if(type == TYPE_PCA9555){
    writeWordA(0x06,role); //role
    writeWordA(0x04,0); //invert
  }

  /*write(0);delay(200);
  write(0xffff);delay(200);
  write(0);delay(200);
  write(0xffff);delay(200);
  write(0);*/
}

void GPIO_EXP_Model::save(){
  File configFile = SPIFFS.open("/config/gpio"+PrintBytes(addr)+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open GPIO_EXP_ config file for writing");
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

GPIO_EXP_Model::GPIO_EXP_Model(GPIO_EXP_STRUCT data){
  url="gpio-"+PrintBytes(data.addr);

  #ifdef MQTT_CLIENT
    mqtt = "/didgital/"+url;
  #endif

  addr = data.addr;
  name = data.name;
  type = data.type;

  Wire.begin();
  pin_cnt=16;

  if (type == TYPE_PCF8574){
    pin_cnt=8;
  }

  // TYPE_MCP23017 - 16
  // TYPE_PCA9555  - 16

  baseJson = "/pages_base/gpio"+String(pin_cnt)+".json";

  if (data.type == TYPE_PCA9555){
    writeWord(0x02,0); // clear bits
  }

  role=0;
  word val=1;
  for (int j = 0;j<pin_cnt/2;j++){
    role += val;
    val = val*2;
  }
  
  configJson();
  load();
  init();

  //last_satate=mcp.readGPIOAB();
}

void GPIO_EXP_Model::load(){
  DynamicJsonBuffer jsonBuffer;
  
  File configFile = SPIFFS.open("/config/gpio"+PrintBytes(addr)+".json", "r");
  if (!configFile) {
    Serial.println("Failed to open gpio config file for reding");
    return;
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

bool GPIO_EXP_Model::config_http(String url_){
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
  for (int j=0;j<pin_cnt;j++){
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
  for (int j=0;j<pin_cnt;j++){
    if(val & invert){
      data2.add(val);
    }
    val=val*2;
  }

  JsonArray& data3 = root.createNestedArray("mode");
  val=1;
  for (int j=0;j<pin_cnt;j++){
    if(val & mode){
      data3.add(val);
    }
    val=val*2;
  }

  #ifdef MQTT_CLIENT
    root["mqtt"]=mqtt;
  #endif

  root["id"]="gpio";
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

void GPIO_EXP_Model::loop(){
  word val=1;

  //update_role();
  
  if(mode>0){ 
    word t = mode & (65535^role);
    for (int j=0;j<pin_cnt;j++){
      if(val & t){
        timer[j]++;
        if(timer[j]>=pulse_perion){
          timer[j]=0;
          //mcp.digitalWrite(j, LOW);
          write(last_satate^invert);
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

  uint16_t buf = readGPIO();
  uint16_t t_buf;
  //to_debug(3,"buf",buf);
  buf = role & buf;
  //to_debug(3,"buf+role",buf);
  
  #ifdef UN_drebizg
    t_buf=buf;
    uint16_t t_buf_n=buf;
    for (int j=0;j<UN_drebizg;j++){
      t_buf=t_buf & last_satate_dreb[j];
      t_buf_n=t_buf_n | last_satate_dreb[j];
    }
    last_satate_dreb[last_satate_dreb_cnt]=buf;
    last_satate_dreb_cnt++;
    if(last_satate_dreb_cnt>=UN_drebizg)last_satate_dreb_cnt=0;
    
    buf=t_buf^t_buf_n;
    //t_buf=255^buf;
    t_buf=0xFFFF;
    buf = (last_satate & buf) | (t_buf & t_buf_n);
  #endif

  t_buf=buf ^ (last_satate & role);
  if(t_buf==0)return;

  last_satate=(role & buf) | ((0xFFFF ^ role) & last_satate);
  //to_debug(3,"last_satate",last_satate);
  //last_satate = buf;

  val=1;
  byte out;
  for (int j=0;j<pin_cnt;j++){
    if(role & val ){
        if(val & t_buf){
        out = (val & last_satate)?255:0;
        #ifdef MQTT_CLIENT
            mqtt_pub(mqtt+"/"+String(j), String(out));
        #endif

        local_pub(url+"."+String(j),out);
        }
    }
    val=val*2;
  }
}

void GPIO_EXP_Model::updateOutPin(byte j,String val_s,byte inv,byte is_local){
  word role_t = role;
  if(j>0){
    role_t=role_t>>j;
  }
  if(role_t&1)return;

  byte val=StringToInt(val_s);
  val=val?1:0;
  if(j>0){
    last_satate=last_satate&(65535-(1<<j));
    if(val==1){
      last_satate=last_satate+(1<<j); 
    }
  }else{
    last_satate=last_satate&65534;
    if(val==1){
      last_satate=last_satate+1;     
    }
  };

  val=val^inv;
  write(last_satate^invert); 
  if(!is_local){
    local_pub(url+"."+String(j),(val&1)==0?0:255);
  }

  val=((val&1)==0?LOW:HIGH);
  //Serial.println(val);
  //Serial.println(" ");
  //mcp.digitalWrite(j, val);
  

  if(val){
    timer[j]=0;
    //mcp_status=mcp_status|(1<<j);
  }else{
    //mcp_status=(mcp_status|(1<<j))^(1<<j);
  }
}

#ifdef MQTT_CLIENT
  void GPIO_EXP_Model::mqttIn(String mqtt_full,String mqtt08,byte j,String val_s){
    if(mqtt08!=mqtt)return;

    word inv = invert;
    if(j>0){
        inv=inv>>j;
    }
    inv = inv & 1;
    updateOutPin(j,val_s,(inv==1?1:0),0);
  }
#endif

void GPIO_EXP_Model::addrIn(String addr,String val,String addr08,byte j){
    if(addr08!=url)return;
    updateOutPin(j,val,0,1);
}

void GPIO_EXP_Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void GPIO_EXP_Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray& array2=data.createNestedArray("data");

  word val=1;
  for (int j=0;j<pin_cnt;j++){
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

void GPIO_EXP_Model::write(uint16_t data){
    //data = data & (0xffff ^ role);

    //to_debug(3,"set to mcp",data);
    //to_debug(3,"type ",type);
    //to_debug(3,"addr ",addr);

    Wire.beginTransmission(addr);

    //if(pin_cnt==16){
        if(type == TYPE_PCA9555){
            Wire.write(0x02);
            Wire.write(data & 0xFF);
            data = data >> 8;
        }

        if(type == TYPE_MCP23017){
            Wire.write(0x12);
            Wire.write(data & 0xFF);
            data = data >> 8;
            //Wire.write(data >> 8);
        }
    //}

    Wire.write(data & 0xFF);
    Wire.endTransmission();
}

void GPIO_EXP_Model::writeByte(byte _addr, byte data){
    Wire.beginTransmission(addr);
    Wire.write(_addr);//witch register?
    Wire.write(data);
    Wire.endTransmission();
}

void GPIO_EXP_Model::writeWord(byte _addr, uint16_t data){
    Wire.beginTransmission(addr);
    Wire.write(_addr);
    Wire.write(data >> 8);
    Wire.write(data & 0xFF);
    Wire.endTransmission();
}

void GPIO_EXP_Model::writeWordA(byte _addr, uint16_t data){
    Wire.beginTransmission(addr);
    Wire.write(_addr);
    Wire.write(data & 0xFF);
    Wire.write(data >> 8);
    Wire.endTransmission();
}

uint16_t GPIO_EXP_Model::readGPIO() {
    uint16_t d;
    
    if(type == TYPE_MCP23017){
	  Wire.beginTransmission(addr);
      Wire.write(0x12);
      Wire.endTransmission();
    }
    
    if(type == TYPE_PCA9555){
	  Wire.beginTransmission(addr);
      Wire.write(0x0);
      Wire.endTransmission();
    }

    if(pin_cnt==16){ //тут было 8???!!!
      Wire.requestFrom(addr,2);
      byte low_byte = 0;
	  byte high_byte = 0;

      if(type == TYPE_PCA9555){
        low_byte = Wire.read();

        /*Wire.beginTransmission(addr);
        Wire.write(0x01);
        Wire.endTransmission();
        Wire.requestFrom(addr,1);*/

        high_byte = Wire.read();
        //low_byte = Wire.read();
        //write(last_satate & (role ^ 0xffff));
      }

      if(type == TYPE_MCP23017){
        low_byte = Wire.read();
        high_byte = Wire.read();
      }

      d = byte2word(high_byte,low_byte);
    }else{
      Wire.requestFrom(addr,(uint8_t)2);
      d = Wire.read();
    }

    //d = d & role;
    d = d ^ invert;

    if(pin_cnt==8){
      d = d & 255;
    }
    //to_debug(3,"GPIO-"+String(pin_cnt),String(d));
    return d;
}

void GPIO_EXP_Model_init()  {
    GPIO_EXP_STRUCT data[] = GPIO_EXP;

    int cnt=COUNT(data);
    for(int i=0;i<cnt;i++){
        addModel(new GPIO_EXP_Model(data[i]));
      //  addModel(new GPIO_EXP_Model(ADDR[i],NAME_[i]));
      //#ifdef GPIO_EXP_NAME
      //  addModel(new GPIO_EXP_Model(ADDR[i],NAME_[i]));
      //#else
      //  addModel(new GPIO_EXP_Model(ADDR[i]));
      //#endif
    }
}