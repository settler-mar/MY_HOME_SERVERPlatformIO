//#include <Adafruit_NeoPixel.h>

class WS_DIDGI : public BaseModule { 
  public:  
    WS_DIDGI(String _name = "ws didgi");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void dataIn(String,String,String,byte);

  private:
    void configJson();
    void load();
    void init();
    boolean save();
  
    String url="ws-didgi";
    String name;

    byte color = 0;
    String value = "0000";
    byte dot = 0;

    String addr_val = "m/ws_didgi/val";
    String addr_color = "m/ws_didgi/color";
};

WS_DIDGI::WS_DIDGI(String _name){
  name = _name;

  configJson();
  load();
  init();
}

void WS_DIDGI::configJson(){
  File configFile = SPIFFS.open("/pages_base/ws_didgi.json", "r");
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

void WS_DIDGI::load(){
  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open WS-DIDGI config file for reding");
    return;
  }
  
  DynamicJsonBuffer jsonBuffer;

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"WS didgi read cofig","parseObject() failed");
    return;
  }

}

bool WS_DIDGI::save(){
  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  //генерируем массив
  

  File configFile = SPIFFS.open("/config/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing"); 
    return false;
  }else{
    root.printTo(configFile);
    configFile.close();
  }

  init();
  return true;
}

void WS_DIDGI::init(){
}

void WS_DIDGI::loop(){

}


void WS_DIDGI::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool WS_DIDGI::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("temp_mqtt")){

  }

  //задаем параметры с хначениями в массив

  if (server.hasArg("temp_mqtt")){
    if(save()){
      root["msg"]="Data updated.";   
    }else{
      root["err"]="Data updated error.";
    }
  }

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void WS_DIDGI::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".color";
  data["type"]="out.color";
  data["val"]=15;
  //data["mqtt"]=addr;
}

void WS_DIDGI::dataIn(String addr,String val,String addr08,byte j){
  
}

void WS_DIDGI_Model_init() {
  #ifdef WS_DIDGI_NAME
    addModel(new WS_DIDGI(WS_DIDGI_NAME));
  #else
    addModel(new WS_DIDGI());
  #endif
}