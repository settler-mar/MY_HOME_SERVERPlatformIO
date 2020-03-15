#include <TM1637Display.h>


class TM1637 : public BaseModule { 
  public:  
    TM1637(uint8_t pinClk, uint8_t pinDIO, String name_="tm1637");  
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void dataIn(String,String,String,byte);

  private:

    TM1637Display tm1637=TM1637Display();

    void load();
    void init();
    void configJson();
    String url;
    String name;

    String addr;
    byte br;
    float level;
};

void TM1637::configJson(){
  File configFile = SPIFFS.open("/pages_base/tm1637.json", "r");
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
}

void TM1637::load(){
  br = 0x2F;
  addr = 'ltest';
  level = 0;

  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    File configFile = SPIFFS.open("/analog.json", "r");
    if (!configFile) {
      to_debug(3,"Failed to open ANALOG config file for reding");
      return;
    }
  }
  
  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
  to_debug(3,"Analog read cofig","parseObject() failed");
  }else{
    addr = root["addr"].as<String>();
    br=StringToInt(root["br"].as<String>());
  }
}

void TM1637::init(){
  subscribe_value(addr);
  tm1637.setBrightness(br);
  tm1637.showNumberDec(level,false);
}

TM1637::TM1637(uint8_t pinClk, uint8_t pinDIO, String name_){
  tm1637.begin(pinClk, pinDIO);
  name=name_;
  url="tm1637-"+String(pinClk);

  configJson();
  load();
  init();
}

void TM1637::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url; 
}

bool TM1637::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("addr")){
    addr = server.arg("addr");
    br = StringToInt(server.arg("br"));
  }

  root["addr"] = addr;
  root["br"]=br;

  if (server.hasArg("addr")){
    File configFile = SPIFFS.open("/config/"+url+".json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing");
      root["err"]="Data updated error.";   
    }else{
      root.printTo(configFile);
      configFile.close();
      root["msg"]="Data updated.";      
    }
    init();
  }

  root["val"]=level;
  root["local_name"] = url;
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void TM1637::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url;
  data["type"]="out.analog";
  data["val"]=level;
  data["mqtt"]=addr;
}

void TM1637::dataIn(String addr_,String val,String addr08,byte j){
  if(addr_!=addr && addr_!="l"+url)return;
  float val_ = StringToFloat(val);
  tm1637.showNumberDec(val_,false);
  ModelSetLocalStart(url,val); 
}

void TM1637_Model_init()  {
  constexpr uint8_t  PINS_[][2] = TM1637_PINS;
  #ifdef TM1637_NAME
    const String NAME_[] = TM1637_NAME;
  #endif

  int cnt=COUNT(PINS_);
  for(int i=0;i<cnt;i++){
    #ifdef TM1637_NAME
      addModel(new TM1637(PINS_[i][0],PINS_[i][1],NAME_[i]));
    #else
      addModel(new TM1637(PINS_[i][0],PINS_[i][1]));
    #endif
  }
}