class EncoderMY : public BaseModule { 
  public:  
    EncoderMY();  
    void loop();
    void loopFast();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void dataIn(String,String,String,byte);

  private:

    void configJson();
    void load();
    void ini();
  
    String url;
    String name;
};

void EncoderMY::configJson(){
  File configFile = SPIFFS.open("/pages_base/ws2812.json", "r");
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

void EncoderMY::load(){
}

void EncoderMY::init(){
}

EncoderMY::EncoderMY(){
  configJson();
  load();
  init();
}

void EncoderMY::loopFast(){

}

void EncoderMY::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool EncoderMY::config_http(String url_){
  if(url_!="/"+url) return false;
  return false;
}

void EncoderMY::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url;
  data["type"]="out.analog";
  //data["val"]=level;
  data["mqtt"]=addr;
}

void EncoderMY::dataIn(String addr,String val,String addr08,byte j){
  
}


void EncoderMY_Model_init()  {
  addModel(new EncoderMY());
}