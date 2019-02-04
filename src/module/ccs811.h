#include "Adafruit_CCS811.h"

class CCS811Model : public BaseModule { 
  public:  
    CCS811Model(uint8_t addr_,String name_="CCS811");  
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
    void init();

    void testInData(String,String);

    uint8_t addr;

    String name;
    String url;

    float eco2=0;
    float tvoc=0;

    Adafruit_CCS811 ccs;

    #ifdef MQTT_CLIENT
        String mqtt_eco2;
        String mqtt_tvoc;
    #endif

    uint8_t humidity=30;
    double temperature = 26;

    String addr_hum = "lSI7021.hum";
    String addr_temp = "lSI7021.temp";

    boolean active;
    int intrval;
};

void CCS811Model::configJson(){
  File configFile = SPIFFS.open("/pages_base/ccs811.json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open json ccs811 file");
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
    removeItemByName(JSON["data"],"mqtt_tvoc");
    removeItemByName(JSON["data"],"mqtt_eco2");
  #endif

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing ccs811");
    return;
  }
  JSON.printTo(configFile);
  return;
}

void CCS811Model::init(){
  url="ccs811-"+PrintBytes(addr);

  configJson();
  if(!ccs.begin(addr)){
    to_debug(3,"Could not find a valid CCS811("+PrintBytes(addr)+") sensor, check wiring! ");
    active = false;
  }
  delay(150);
  
  //while(!ccs.available());
  //float temp = ccs.calculatetvocerature();
  //ccs.settvocOffset( temp-25.0);

  intrval=3;
  #ifdef MQTT_CLIENT
    mqtt_eco2 = "/home/"+url+"/eco2";
    mqtt_tvoc = "/home/"+url+"/tvoc";
  #endif

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open CCS811 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"CCS811 read cofig","parseObject() failed");
  }else{
    #ifdef MQTT_CLIENT
      mqtt_tvoc = root["mqtt_tvoc"].as<String>();
      mqtt_eco2 = root["mqtt_eco2"].as<String>();
    #endif
    addr_hum = root["addr_hum"].as<String>();
    addr_temp = root["addr_temp"].as<String>();
    intrval=StringToInt(root["intrval"].as<String>());
    if(intrval<3)intrval=3;
    active = true;

    mqtt_add_out_mode(addr_hum);
    mqtt_add_out_mode(addr_temp);
  }


  to_debug(2,"CCS811("+PrintBytes(addr)+") init",String(name));
}

CCS811Model::CCS811Model(uint8_t addr_,String name_){
  name=name_;
  addr=addr_;
  init();
}

bool CCS811Model::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("intrval")){
    #ifdef MQTT_CLIENT
      mqtt_tvoc = server.arg("mqtt_tvoc");
      mqtt_eco2 = server.arg("mqtt_eco2");
    #endif
    addr_hum = server.arg("addr_hum_type")+server.arg("addr_hum");
    addr_temp = server.arg("addr_temp_type")+server.arg("addr_temp");
    intrval = StringToInt(server.arg("intrval"));
    if(intrval<3)intrval=3;
    active = true;
    mqtt_add_out_mode(addr_hum);
    mqtt_add_out_mode(addr_temp);
  }

  #ifdef MQTT_CLIENT
    root["mqtt_eco2"] = mqtt_eco2;
    root["mqtt_tvoc"] = mqtt_tvoc;
  #endif
  root["addr_hum"] = addr_hum;
  root["addr_temp"] = addr_temp;
  root["intrval"]=intrval;

  if (server.hasArg("intrval")){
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

  root["val_tvoc"]=tvoc;
  root["val_eco2"]=eco2;

  root["addr_hum"] = addr_hum.substring(1);
  root["addr_hum_type"] = addr_hum.substring(0,1);
  root["addr_temp"] = addr_temp.substring(1);
  root["addr_temp_type"] = addr_temp.substring(0,1);

    root["local_name_eco2"] = url+".eco";
    root["local_name_tvoc"] = url+".tvoc";

  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void CCS811Model::loop(){
  byte temp_period=(t_sec % (intrval*T_PERIOD));
  if(temp_period!=0) return;

  ccs.calculateTemperature();
  if(ccs.available()){
    if(!ccs.readData()){
      eco2 = ccs.geteCO2();
      tvoc = ccs.getTVOC();
    }
    else{
        ccs.begin(addr);
        /*if(reset_pin!=-1){
            ccs.begin()
        }*/
      to_debug(3,"CCS811: ","ERROR!");
      return;
    }

    if(active){
      #ifdef MQTT_CLIENT
        mqtt_pub(mqtt_eco2,String(eco2));
        mqtt_pub(mqtt_tvoc,String(tvoc));
      #endif
    }

    local_pub(url+".eco2",eco2);
    local_pub(url+".tvoc",tvoc);
  }
}

void CCS811Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void CCS811Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray& array2=data.createNestedArray("data");

  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".eco2";
    data["type"]="in.analog";
    data["val"]=eco2;   
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_eco2;
    #endif
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".tvoc";
    data["type"]="in.analog";
    data["val"]=tvoc;
    #ifdef MQTT_CLIENT
      data["mqtt"]=mqtt_tvoc;
    #endif
  }
}

#ifdef MQTT_CLIENT
  void CCS811Model::mqttIn(String mqtt_full,String mqtt08,byte j,String val_s){
      testInData("m"+mqtt_full,val_s);
  }
#endif

void CCS811Model::addrIn(String addr,String val,String addr08,byte j){
    testInData("l"+addr,val);
}

void CCS811Model::testInData(String addr,String val){
    boolean nead_update = false;
    if(addr==addr_hum){
        humidity = StringToInt(val);
        nead_update = true;
    }else if(addr==addr_temp){
        temperature = StringToFloat(val);
        nead_update = true;
    }
    
    if(nead_update){
        ccs.setEnvironmentalData(humidity,temperature);
    }
    
}

void CCS811Model_init(){
  constexpr uint8_t CCS811_ADDR[] = CCS811;
  #ifdef CCS811_NAME
    const StringCCS811_NAME_[] = CCS811_NAME;
  #endif

  int cnt=COUNT(CCS811_ADDR);
  for(int i=0;i<cnt;i++){
    #ifdef CCS811_280_NAME
        addModel(new CCS811Model(CCS811_ADDR[i],CCS811_280_NAME_[i]));
    #else
        addModel(new CCS811Model(CCS811_ADDR[i]));
    #endif
  }
}