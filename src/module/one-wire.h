class oneWireModel : public BaseModule { 
  public:  
    oneWireModel(uint8_t pin_,String name_="1-WIRE");
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void addrIn(String,String,String,byte);
    void mqttIn(String,String,byte,String);

  private:
    void loop(OWModule*);
    void val(JsonVariant,OWModule*);
    void addrIn(OWModule*,String,String,String,byte);
    void mqttIn(OWModule*,String,String,byte,String);

    bool deviceTest(byte*);
    void configJson(String,String);
    void configJson(String);
    void init();
    void addOW_device(OWModule*);
    void addOW(byte* addr,JsonVariant config);
    void addOW(byte* addr);
    void saveParams(OWModule*,File);

    void calculate_temp();

    void config_http_main();
    void dsItem(byte* ,JsonVariant);
    OneWire  ds;

    String baseJson="/pages_base/";
    uint8_t pin;
    String name;
    String url;
    String ow_id;

    OWModule*  _firstOWModel=nullptr;
    OWModule*  _lastOWModel=nullptr;
    OWModule* find(byte*,OWModule*);

    String mqtt;
};

OWModule* oneWireModel::find(byte* addr,OWModule* ow){
    if(!ow)return ow;
    if(ow->is_this(addr))return ow;
    find(addr,ow->next());
}

void oneWireModel::saveParams(OWModule* ow,File f){
    if(!ow)return;
    ow->saveParams(f);
    saveParams(ow->next(),f);
}

void oneWireModel::addOW_device(OWModule* model){
    if (!_lastOWModel) {
      _firstOWModel = model;
      _lastOWModel = model;
    }
    else {
      _lastOWModel->next(model);
      _lastOWModel = model;
    }
}

bool oneWireModel::deviceTest(byte* addr_){
  byte addr[8];
  ds.reset_search();
  delay(100);
  bool f = false;

  while (ds.search(addr)) {
    bool f_t = true;
    for(byte i=0;i<7;i++){
      if(addr[i]!=addr_[i])f_t=false;
    }
    delay(100);
    f= f||f_t;
  }
  ds.reset_search();
  return f;
}

void oneWireModel::addOW(byte* addr,JsonVariant config_){
    if(!deviceTest(addr))return;

    switch (addr[0]) {
        case 0x01://"DS1990";

            break;
        case 0x10:
        case 0x28:
        case 0x22://"DS18b20";
            addOW_device(new ds18b20(ds,addr,config_));
            return;
            break;
        case 0x85: //ds2413
        case 0x29: //DS2408";
        case 0x12: //DS24(06/07)
            addOW_device(new ds2408(ds,addr,config_));
            break;
        case 0x26://ds2438

            break;
        case 0x20://ds2450
            addOW_device(new ds2450(ds,addr,config_));
        break;
    }
}

void oneWireModel::addOW(byte* addr){
    DynamicJsonBuffer jsonBuffer;
    JsonObject& config = jsonBuffer.createObject();
    return addOW(addr,config);
}

void oneWireModel::configJson(String file,String url){
  File configFile = SPIFFS.open(baseJson+file+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open json file");
    return;
  }

  //String url=file+"-"+String(pin);
  //String url;

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonBuffer jsonBuffer;
  JsonObject& JSON = jsonBuffer.parseObject(buf.get());

  JSON["title"]=name;
  JSON["url"]="/"+url;

  #ifndef MQTT_CLIENT
    removeItemByName(JSON["data"],"mqtt");
    removeItemByName(JSON["data"],"mqtt_temp");
    removeItemByName(JSON["data"],"mqtt_hum");
  #endif

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}
void oneWireModel::configJson(String file){
  configJson(file,file);
}

void oneWireModel::init(){
  configJson("one-wire","one-wire-"+String(pin));
  configJson("ds1820");
  configJson("ds2406");
  configJson("ds2408");
  configJson("ds2413");
  configJson("ds2438");
  configJson("ds2450");   

  DynamicJsonBuffer jsonBuffer;
  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
      File configFile = SPIFFS.open("/ds.json", "r");
      if (!configFile) {
          to_debug(3,"Failed to open ds file for reading");
          return;
      }
  }

  while(configFile.available()) {
      String line = configFile.readStringUntil('\n');
      JsonObject& root = jsonBuffer.parseObject(line);
      if (!root.success()) {
          to_debug(3,"parseObject() failed",line);
          continue;
      }
      byte new_addr[8];
      for(int j=0;j<8;j++){
        new_addr[j]=root["addr"][j];
      }
      addOW(new_addr,root);
  }
}

oneWireModel::oneWireModel(uint8_t pin_,String name_):
ds(pin_)
{
  name=name_;
  pin=pin_;
  url="one-wire-"+String(pin);
  ow_id="&pin="+String(pin);
  init();
}

void oneWireModel::dsItem(byte* addr,JsonVariant item_){
  JsonObject& itemJson = item_;
  String code=PrintBytes(addr, 8);
  String href;
  itemJson["code"]=code;
  itemJson["code_sm"]=PrintBytes(addr, 6,8);;
  switch (addr[0]) {
  case 0x01:
    itemJson["href"]=false;
    itemJson["type"]="DS1990";
    return;
  case 0x10:
    href="#ds1820:code=";
    href+=code+ow_id;
    itemJson["href"]=href;
    itemJson["type"]="DS18S20";
    return;
  case 0x12:
    href="#ds2406:code=";
    href+=code+ow_id;
    itemJson["href"]=href;
    itemJson["type"]="DS2406";
    return;
  case 0x28:
    href="#ds1820:code=";
    href+=code+ow_id;
    itemJson["href"]=href;
    itemJson["type"]="DS18B20";
    return;
  case 0x22:
    href="#ds1820:code=";
    href+=code+ow_id;
    itemJson["href"]=href;
    itemJson["type"]="DS1822";
    return;
  case 0x29:
    href="#ds2408:code=";
    href+=code+ow_id;
    itemJson["href"]=href;
    itemJson["type"]="DS2408";
    return;
  case 0x85:
    href="#ds2413:code=";
    href+=code+ow_id;
    itemJson["href"]=href;
    itemJson["type"]="DS2413";
    return;
  case 0x26:
    href="#ds2438:code=";
    href+=code+ow_id;
    itemJson["href"]=href;
    itemJson["type"]="DS2438";
    return;       
  case 0x20:
    href="#ds2450:code=";
    href+=code+ow_id;
    itemJson["href"]=href;
    itemJson["type"]="DS2450";
    return;     
  default:
    itemJson["href"]=false;
    itemJson["type"]="DS****";
  }
  return;
}

void oneWireModel::config_http_main(){
  byte addr[8];
  String href;

  DynamicJsonBuffer jsonBuffer;
  JsonArray& outArray = jsonBuffer.createArray();
  
  ds.reset_search();
  while (ds.search(addr)) {
    if (OneWire::crc8(addr, 7) != addr[7]) {
      //Serial.print("CRC is not valid!\n");
    }else{
      String t=String(PrintBytes(addr, 8));
      //to_debug(3,t);
      JsonObject& itemJson = outArray.createNestedObject();
      dsItem(addr,itemJson);
    }
  }
  String out;
  outArray.printTo(out);
  server.send ( 200, "text/html", out );
}

bool oneWireModel::config_http(String url_){
  if(url_=="/"+url) {
    config_http_main();
    return true;
  };

  //проверяем что б это был запрос к нашему порту
  if(!server.hasArg("code")||!server.hasArg("pin")||server.arg("pin")!=String(pin)){
    return false;
  }

  byte addr[8];
  String option=server.arg("code");
  string_to_addr(option, addr);

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  OWModule* el=find(addr,_firstOWModel);

  dsItem(addr,root);

  root["pin"]=pin;
  if(!el){
    root["id"]=0;
    if (server.hasArg("id")){
      addOW(addr);
      el=_lastOWModel;
      el->setParamsServer();
      el->configParams(root);
    }
  }else{
    root["id"]=1;
    if (server.hasArg("id")){
      el->setParamsServer();
    }
    //читаем параметры
    el->configParams(root);
  }

  if (server.hasArg("id")){
    File configFile = SPIFFS.open("/config/"+url+".json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing");
    }else{
      saveParams(_firstOWModel,configFile);
      configFile.close();
    }
  }

  String out;
  //params.printTo(out);
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void oneWireModel::addrIn(String addr,String val,String addr08,byte j){
  addrIn(_firstOWModel, addr,val, addr08, j);
}

void oneWireModel::addrIn(OWModule* ow,String addr,String val,String addr08,byte j){
  if(!ow)return;
  ow->addrIn(addr,val, addr08, j);

  addrIn(ow->next(), addr,val, addr08, j);
}

void oneWireModel::mqttIn(String mqtt_full,String mqtt08,byte j,String val_s){
  mqttIn(_firstOWModel, mqtt_full, mqtt08, j, val_s);
}
void oneWireModel::mqttIn(OWModule* ow,String mqtt_full,String mqtt08,byte j,String val_s){
  if(!ow)return;
  ow->mqttIn(mqtt_full, mqtt08, j, val_s);

  mqttIn(ow->next(), mqtt_full, mqtt08, j, val_s);
}

void oneWireModel::calculate_temp(){ 
    ds.reset();
    ds.write(0xCC);   //обращаюсь ко всем
    ds.write(0x44);   // start conversion, with parasite power on at the end
    delay(200);
}

void oneWireModel::loop(OWModule* ow){
    if(!ow)return;
    ow->loop();
    loop(ow->next());
}

void oneWireModel::loop(){
  byte temp_period=(t_sec % (3*T_PERIOD));
  if(temp_period==0) calculate_temp();
  loop(_firstOWModel);
}

void oneWireModel::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void oneWireModel::val(JsonVariant root,OWModule* ow){
  if(!ow)return;
  
  DynamicJsonBuffer jsonBuffer;
  
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  dsItem(ow->getAddr(),data);

  data["title"]=data["type"].as<String>()+" ("+data["code_sm"].as<String>()+")";
  data.remove("code");
  data.remove("type");
  data.remove("code_sm");
  ow->val(data);
  val(root,ow->next());
}

void oneWireModel::val(JsonVariant root){
  val(root,_firstOWModel);
}


void oneWireModel_init()  {
    constexpr uint8_t OW_PINS[] = ONE_WIRE_PORT;
    #ifdef ONE_WIRE_NAME
      const String NAME_[] = ONE_WIRE_NAME;
    #endif

    int cnt=COUNT(OW_PINS);
    for(int i=0;i<cnt;i++){
      #ifdef ONE_WIRE_NAME
        addModel(new oneWireModel(OW_PINS[i],NAME_[i]));
      #else
        addModel(new oneWireModel(OW_PINS[i]));
      #endif
    }
  }
