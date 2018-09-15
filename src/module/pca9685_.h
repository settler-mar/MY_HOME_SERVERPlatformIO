#define PCA9685_MAX_VALUE       0xFFF
#define PCA9685_FULL_ON         0xFFF
#define PCA9685_FULL_OFF        0x0

class PCA9685Model : public BaseModule { 
  public:  
    PCA9685Model(uint8_t addr_,String name_="PCA9685");
    PCA9685Model(String name_="PCA9685");   
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    #ifdef MQTT_CLIENT
        void mqttIn(String,String,byte,String);
    #endif
    void addrIn(String,String,String,byte);
    void loop();
  private:
    PCA9685 PCA;

    void configJson();
    void init();
    void load();
    void updateOutPin(byte,String);
    void updateOutPin(byte);
    void updateOutSt(byte,String);

    //	установка	параметров для сервопривода					
    //(№ выхода от 0 до 15,
    //максимальный угол поворота от 1° до 360°, 
    //коэффициент заполнения от 0 до 4095 для угла 0°,
    //коэффициент заполнения от 0 до 4095 для максимального угла поворота)
    void servoSet(byte, word, word, word, byte);
    void servoSet(byte, byte);		

    String baseJson="/pages_base/pca9685.json";
    uint8_t addr;
    String name;
    String url;
    word level[16];
    byte type[16];
    word state=0;
    word mode=0;
    word timer[16];

    word	PCA_uint_ANGLE[16];	//	максимальный угол поворота
    word	PCA_uint_ANGLE_MIN[16];	//	коэффициент заполнения для угла 0°
    word	PCA_uint_ANGLE_MAX[16];	//	коэффициент заполнения для максимального угла
    byte	PCA_uint_ANGLE_OFF[16];	//	коэффициент заполнения для максимального угла

    #ifdef MQTT_CLIENT
      String mqtt_analog;
      String mqtt_d;
    #endif
};

PCA9685Model::PCA9685Model(uint8_t addr_,String name_){
  name=name_;
  addr=addr_;
  init();
}

PCA9685Model::PCA9685Model(String name_){
  name=name_;
  addr=0x40;
  init();
}

void PCA9685Model::init(){
  url="pca9685-"+PrintBytes(addr);

  PCA.resetDevices();
  PCA.init(addr);        // Address pins A5-A0 set to B010101
  PCA.setPWMFrequency(50); // Default is 200Hz, supports 24Hz to 1526Hz


  #ifdef MQTT_CLIENT
    mqtt_analog = "/home/"+url+"/analog";
    mqtt_d = "/home/"+url+"/d";
  #endif

  for (byte i = 0;i<16;i++){
    level[i]=0;
    type[i]=0;
  }
  configJson();

  load();

  #ifdef MQTT_CLIENT
    mqtt_add_out(mqtt_analog+"/#");
    mqtt_add_out(mqtt_d+"/#");
  #endif

  for (byte i = 0;i<16;i++){
    servoSet(i,type[i]);
    PCA.setChannelPWM(i,PCA_uint_ANGLE_OFF[i]);
  };

  to_debug(2,"PCA9685("+PrintBytes(addr)+") init",String(name));
}

void PCA9685Model::configJson(){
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
    removeItemByName(JSON["data"],"mqtt_analog");
    removeItemByName(JSON["data"],"mqtt_d");
  #endif

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

void PCA9685Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void PCA9685Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray& array2=data.createNestedArray("data");

  word val=1;
  for (int j=0;j<16;j++){
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".d."+String(j);
    data["type"]="out.didgi";

    if(val & state){
      data["val"]=255;
    }else{
      data["val"]=0; 
    }
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_d+"/"+String(j);
    #endif
    val=val*2;
  }

  val=1;
  for (int j=0;j<16;j++){
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".analog."+String(j);
    data["type"]="out.analog";

    if(val & state){
      data["val"]=level[j];
    }else{
      data["val"]=0; 
    }

    data["min"]=0;
    data["max"]=PCA_uint_ANGLE[j];

    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_analog+"/"+String(j);
    #endif
    val=val*2;
  }
}

void PCA9685Model::servoSet(byte i, byte j){
  switch(j){
    // PCA_uint_ANGLE  PCA_uint_ANGLE_MIN  PCA_uint_ANGLE_MAX  MODE
    case 0:		servoSet(i, 4095, 0, 4095,0); break; //Обычный PWM
    case 1:		servoSet(i, 4095, 0, 4095,4095); break; //Инвертированный PWM
    case 2:		servoSet(i, 180, 127, 540,0); break; //SERVO SG90 0-180
    //case 2:		servoSet(i, 180, 150, 555,0); break; //SERVO MG90 0-180
    case 3:		servoSet(i, 180, 114, 510,0); break; //SERVO MG90S 0-180
    case 4:		servoSet(i, 180, 130, 515,0); break; //SERVO MG996R 0-180
    case 5:	  servoSet(i, 180, 140, 490,0); break; //SERVO FutabaS3003 0-180
    case 6:	  servoSet(i, 255, 0, 4095,0); break;  //N-type 0-255
    case 7:	  servoSet(i, 255, 4095,0,4095); break;  //P-type 0-255
  }
}

// установка параметров для сервопривода
void PCA9685Model::servoSet(byte i, word j, word a, word b,byte o){
  //uint8_t k=i; 
  //if(i>=16||j==0||j>360||a>4095||b>4095||b==0){return;} 	//	игнорируем команду
  byte n=i;
  //for(int n=k; n<=i; n++){
    PCA_uint_ANGLE[n]=j;
    PCA_uint_ANGLE_MIN[n]=a;
    PCA_uint_ANGLE_MAX[n]=b;
    PCA_uint_ANGLE_OFF[n]=o;
    level[n]=j/2;
  //}		
  // применяем значения максимального угла поворота и коэффициентов заполнения для крайних положений сервопривода
}

void PCA9685Model::updateOutPin(byte j,String val_s){
  word v = StringToWord(val_s);
  if(v<0)v=0;
  if(v>PCA_uint_ANGLE[j])v=PCA_uint_ANGLE[j];
  local_pub(url+".analog."+String(j),v);

  if(PCA_uint_ANGLE_OFF[j]&2){
    v=PCA_uint_ANGLE[j]-v;
  }
  //to_debug(3,"updateOutPin "+String(j));
  level[j] = v;
  //Serial.println(level[j]);
  updateOutPin(j);
}

void PCA9685Model::updateOutPin(byte j){
  //to_debug(3,"Set servo val_ "+String(j));
  word v = mapW( level[j], 0, PCA_uint_ANGLE[j], PCA_uint_ANGLE_MIN[j], PCA_uint_ANGLE_MAX[j]);
  //Serial.println(level[j]);
  //PCA.setup();
  //PCA.getPin(j).setValueAndWrite(level[j]);
  local_pub(url+".d."+String(j),255);
  local_pub(url+".analog."+String(j),level[j]);
    word s=1;
  if(j>0){
    s=s>>j;
  }
  state=state|s;

  PCA.setChannelPWM(j,v);
  timer[j]=0;
}

void PCA9685Model::updateOutSt(byte j,String val_s){
  word s=1;
  if(j>0){
    s=s>>j;
  }
  if(val_s=="0"){
    s=~s;
    state=state&s;
    s=PCA_uint_ANGLE_OFF[j]&1?PCA9685_MAX_VALUE:PCA9685_FULL_OFF;
    local_pub(url+".d."+String(j),0);
    local_pub(url+".analog."+String(j),0);
    //PCA.getPin(j).setValueAndWrite(s);
    PCA.setChannelPWM(j,s);
  }else{
    state=state|s;
    s=PCA_uint_ANGLE_OFF[j]&1?PCA9685_MAX_VALUE:PCA9685_FULL_OFF;
    if(s==level[j]){
      level[j]=(PCA_uint_ANGLE_MIN[j], PCA_uint_ANGLE_MAX[j])/2;
    }
    s=level[j];
    local_pub(url+".d."+String(j),255);
    local_pub(url+".analog."+String(j),level[j]);
    updateOutPin(j);
  }
}

#ifdef MQTT_CLIENT
  void PCA9685Model::mqttIn(String mqtt_full,String mqtt08,byte j,String val_s){
    if(mqtt08!=mqtt_analog && mqtt08!=mqtt_d)return;
    to_debug(3,"Set servo val "+mqtt08,val_s);
    if(mqtt08==mqtt_analog){
      updateOutPin(j,val_s);
    }else{
      updateOutSt(j,val_s);
    }
  }
#endif


void PCA9685Model::addrIn(String addr,String val,String addr08,byte j){
  if(addr08==url+".analog")updateOutPin(j,val);
  if(addr08==url+".d")updateOutSt(j,val);
}

bool PCA9685Model::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){
    #ifdef MQTT_CLIENT
      mqtt_analog = server.arg("mqtt_analog");
      mqtt_d = server.arg("mqtt_d");

      mqtt_add_out(mqtt_analog+"/#");
      mqtt_add_out(mqtt_d+"/#");
    #endif

    byte temp_cnt=0;
    mode=0;
    if(server.hasArg("type_mode")){
      mode=StringToInt(server.arg("type_mode"));
    }

    for ( uint8_t i = 0; i < server.args(); i++ ) {
      if(server.argName ( i )=="type_type[]"){
        type[temp_cnt]=StringToInt(server.arg ( i ));
        temp_cnt++;
      }
      if(server.argName ( i )=="type_mode[]"){
        mode=mode+StringToInt(server.arg ( i ));
      }
    }
    root["mode"]=mode;
    //type[mode]=mode;
  }

  #ifdef MQTT_CLIENT
    root["mqtt_analog"] = mqtt_analog;
    root["mqtt_d"] = mqtt_d;
  #endif

  JsonArray& data_t = root.createNestedArray("type");
  word val=1;
  for (int j=0;j<16;j++){
    data_t.add(type[j]);
    servoSet(j,type[j]);
  }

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
 
  JsonArray& data_tp = root.createNestedArray("type_type");
  val=1;
  for (int j=0;j<16;j++){
    data_tp.add(type[j]);
  }

  root["addr_analog"] = url+".analog";
  root["addr_d"] = url+".d";
  root["id"] = addr;
  
  JsonArray& data3 = root.createNestedArray("type_mode");
  val=1;
  for (int j=0;j<16;j++){
    if(val & mode){
      data3.add(val);
    }
    val=val*2;
  }

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void PCA9685Model::load(){
  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open PCA9685 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"PCA9685 read cofig","parseObject() failed");
    return;
  }

  #ifdef MQTT_CLIENT
    mqtt_analog = root["mqtt_analog"].as<String>();
    mqtt_d = root["mqtt_d"].as<String>();
  #endif

  for(int j=0;j<16;j++){
    type[j]=StringToInt(root["type"][j]);
  }

  mode=StringToWord(root["mode"]);
}


void PCA9685Model::loop(){
    if(mode==0)return;
    word t=mode;
    word val=1;
    for (byte j=0;j<16;j++){
      if(val & t){
        timer[j]++;
        if(timer[j]>=pulse_perion){
          timer[j]=0;
          updateOutSt(j,"0");
        }
      }
      val=val*2;
    }
}

void PCA9685Model_init(){
    constexpr uint8_t  PCA9685_[] = PCA9685_ADDR;
    #ifdef PCA9685_NAME
      const String NAME_[] = PCA9685_NAME;
    #endif

    int cnt=COUNT(PCA9685_);
    for(int i=0;i<cnt;i++){
      #ifdef PCA9685_NAME
        addModel(new PCA9685Model(PCA9685_[i],NAME_[i]));
      #else
        addModel(new PCA9685Model(PCA9685_[i]));
      #endif
    }
}
