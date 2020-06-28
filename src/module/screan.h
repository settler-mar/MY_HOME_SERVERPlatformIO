#include <U8g2lib.h>

//SCREAN_TYPE u8g2(SCREAN_ROTATE, /* clock=*/ SCL, /* data=*/ SDA, /* reset=*/ U8X8_PIN_NONE);
// https://p3dt.net/post/2019/09/17/simple-ui-elements.html
// https://p3dt.net/u8g2sim/
class SCREAN : public BaseModule { 
  public:  
    SCREAN(String _name = "ws didgi");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void dataIn(String,String,String,byte);
    void initAddrArhive();

  private:
    SCREAN_TYPE u8g2 = SCREAN_TYPE(SCREAN_ROTATE, /* clock=*/ SCL, /* data=*/ SDA, /* reset=*/ U8X8_PIN_NONE);
    
    void configJson();
    void load();
    void init();
    boolean save();
  
    void loadScreen(String name = "index");
    void drowWIFI(int x, int y, int value);
    void drowMenu(JsonVariant root);

    String url="ws-didgi";
    String name;

    byte color = 0;
    String value = "0000";
    byte dot = 0;

    String addr_val = "m/ws_didgi/val";
    String addr_color = "m/ws_didgi/color";

    int Height = 0;
    int Width = 0;
    int titleH = 16;

    String lastScrean = "index";

    byte neadRedraw = 0;

    //DynamicJsonDocument addrInScreen(1024);
};

SCREAN::SCREAN(String _name){
  name = _name;

  //configJson();
  //load();
  u8g2.begin();

  Width = u8g2.getDisplayWidth();
  Height = u8g2.getDisplayHeight();

  init();
}

void SCREAN::configJson(){
  File configFile = SPIFFS.open("/pages_base/ws_didgi.json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON;
  deserializeJson(JSON, buf.get());


  JSON["title"]=name;
  JSON["url"]="/"+url;

  addProtocolList(JSON);

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

void SCREAN::load(){
  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open WS-DIDGI config file for reding");
    return;
  }
  
  DynamicJsonDocument root;

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
    to_debug(3,"WS didgi read cofig","parseObject() failed");
    return;
  }

}

bool SCREAN::save(){
  DynamicJsonDocument doc;
  JsonObject root = doc.createObject();

  //генерируем массив
  File configFile = SPIFFS.open("/config/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing"); 
    return false;
  }else{
    serializeJson(root, configFile);
    configFile.close();
  }

  return true;
}

void SCREAN::loadScreen(String name){
  lastScrean = name;
  //StaticJsonDocument<200> doc;
  //addrInScreen = doc.createNestedArray();

  File configFile = SPIFFS.open("/screan/"+name+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open screen json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON;
  deserializeJson(JSON, buf.get());

  
  u8g2.clearBuffer();

  if(JSON["type"]=="menu"){
    drowMenu(JSON["menu"]);
  }

  drowWIFI(Width-titleH,-2,-30);
  u8g2.drawHLine(0,9,Width);
  
  /*
  u8g2.setClipWindow(10, 10, 85, 30);

  u8g2.setFont(u8g2_font_6x12_tr);
  u8g2.setDrawColor(1);
  u8g2.drawHLine(0, 1, 128);
*/
  u8g2.sendBuffer();
}

void SCREAN::drowWIFI(int x, int y, int value){
  value += 82;
  if(value < 0) value=0;
  if(value > 48) value = 39;
  value = value/13 + 1;
  y += 8;

  for (byte i = 0; i < value; i++) {
    u8g2.drawCircle(x,y,i*3, U8G2_DRAW_UPPER_RIGHT);
  }
}

void SCREAN::drowMenu(JsonVariant root){
  u8g2.setFont(u8g2_font_5x8_t_cyrillic);
  byte lineH = 8;
  //u8g2.setFont(u8g2_font_unifont_t_symbols);
  //u8g2.drawUTF8(5, 16, "Snowman:");	
  //u8g2.drawUTF8(5, 24, "Snowman:");	
  //u8g2.drawUTF8(5, 32, "Snowman:");

  JsonObject menu = root;
  JsonArray array = root["items"];
  int arraySize =  array.size();
  arraySize = 3;
  for (int i = 0; i< arraySize; i++){
    JsonObject item = array[i];
    serializeJsonPretty(item,Serial);
    u8g2.drawUTF8(5, titleH+i*lineH, item["title"]);
    if(item.containsKey("addr")){
      String txt = getAddrArhive(item["addr"]);
      char* text = StringToCharH(txt);
      int x = Width - u8g2.getUTF8Width(text);
      u8g2.drawUTF8(x, titleH+i*lineH, text);
    }
  }

}

void SCREAN::initAddrArhive(){
  Dir dir = SPIFFS.openDir("/screan/");
  while (dir.next()) {
    String data;

    File f = SPIFFS.open(dir.fileName(), "r");
    while (f.available()){
      data += char(f.read());
    }
    f.close();

    int addrPos = data.indexOf("\"addr\"");
    while(addrPos >= 0){
      addrPos = data.indexOf("\"",addrPos+7);
      int endAddrPos  = data.indexOf("\"",addrPos+1);
      String addr = data.substring(addrPos+1,endAddrPos);
      
      addAddrArhive(addr);
      addrPos = data.indexOf("\"addr\"",endAddrPos+1);
    }
  }
}

void SCREAN::init(){
  neadRedraw = 2;
}

void SCREAN::loop(){
  if(neadRedraw > 0){
    neadRedraw--;
    if(neadRedraw==0){
      loadScreen();
    }
  }
}


void SCREAN::menuItem(JsonVariant root){
  JsonArray array = root;
  JsonObject data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool SCREAN::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonDocument doc;
  JsonObject root = doc.createObject();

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
  serializeJson(root, out);
  server.send ( 200, "text/html", out );
  return true;
}

void SCREAN::val(JsonVariant root){
  /*JsonArray array = root;
  JsonObject data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".color";
  data["type"]="out.color";
  data["val"]=15;*/
  //data["mqtt"]=addr;
}

void SCREAN::dataIn(String addr,String val,String addr08,byte j){
  
}

void SCREAN_Model_init() {
  #ifdef SCREAN_NAME
    addModel(new SCREAN(SCREAN_NAME));
  #else
    addModel(new SCREAN());
  #endif
}