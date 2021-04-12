#include <U8g2lib.h>

//SCREEN_TYPE u8g2(SCREEN_ROTATE, /* clock=*/ SCL, /* data=*/ SDA, /* reset=*/ U8X8_PIN_NONE);
// https://p3dt.net/post/2019/09/17/simple-ui-elements.html
// https://p3dt.net/u8g2sim/
class SCREEN : public BaseModule { 
  public:  
    SCREEN(String _name = "Screen");  
    void loop();
    void menuItem(JsonDocument& root);
    bool config_http(String url);
    void val(JsonDocument& root);
    void dataIn(String,String,String,byte);
    void initAddrArhive();
    String get_name(){return url;};

  private:
    SCREEN_TYPE u8g2 = SCREEN_DISPLAY;
    
    void configJson();
    void load();
    void init();
    boolean save();
  
    void loadScreen(String name = "index");
    void renderJson(JsonVariant&);
    void drowWIFI(int x, int y);
    void drowMenu(JsonVariant& root,bool isMenu = true);
    void addAddr(String);
    void setFont(int size = 5);
    void setFont(String);
    void runCMD(String);


    int rotX(int cx, int r, int degrees);
    int rotY(int cy, int r, int degrees);
    void gauge(uint8_t x, uint8_t y, uint8_t r, uint8_t percent);
    void gauge(uint8_t x, uint8_t y, uint8_t r, float minVal,float maxVal,float value);

    void button(int x, int y, int w, String str);
    void switch_(int x, int y, int w, int h, boolean val);

    void progressbar(int x, int y, int w, int h, float value);
    void progressbar(int x, int y, int w, int h, float minVal,float maxVal,float value);
    
    
    String url="screen";
    String name;

    int Height = 0;
    int Width = 0;
    int titleH = 16;

    String lastScreen = "";
    String standby_screen = "index";
    int standby_time = 0;
    int standby_timer = 0;

    String btn[5];
    String cmd[5];
    int pageI = 0;
    int pageI_last = 0;

    byte neadRedraw = 0;

    String screen_addr[30];
    byte addr_count = 0;

    int cmdHere = -1;
    float min = 0;
    float max = 100;
    float step =  10;
    String cmdStr = "";
    String cmdVal = "";
    //DynamicJsonDocument addrInScreen(1024);
};

SCREEN::SCREEN(String _name){
  name = _name;

  configJson();
  load();
  u8g2.begin();
  u8g2.clearBuffer();

  u8g2.setFont(u8g2_font_6x12_tr);
  u8g2.setDrawColor(1);
  u8g2.drawUTF8(2,10,"Loading...");
  u8g2.sendBuffer();

  Width = u8g2.getDisplayWidth();
  Height = u8g2.getDisplayHeight();

  init();
}

void SCREEN::addAddr(String addr){
  if(addr.length()<5)return;
  for (int i = 0; i < addr_count; i++){
    if(screen_addr[i]==addr){
      return;
    }
  }
  screen_addr[addr_count]=addr;
  addr_count++;
  return;
}

void SCREEN::configJson(){
  File configFile = FileFS.open("/pages_base/screen.json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(3069);
  deserializeJson(JSON, buf.get());

  JSON["title"]=name;
  JSON["url"]="/"+url;

  addProtocolList(JSON);
  JsonObject variant = JSON.createNestedObject("variant_list");
  {
    JsonObject var = variant.createNestedObject("screens");
    #ifdef ESP32
      File dir = FileFS.open("/screen");
    #else
      Dir dir = FileFS.openDir("/screen");
    #endif
    while_dir() {
      #ifdef ESP32
        String name = (String)file.name();
      #else
        String name = dir.fileName();
      #endif
      name.replace("/screen/","");
      name.replace(".json","");
      var[name] = name;
      #ifdef ESP32
        file = dir.openNextFile();
      #endif
    }
  }

  configFile = FileFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  
  serializeJson(JSON, configFile);
  configFile.close();
  return;
}

void SCREEN::load(){
  for(byte i = 0; i<5; i++){
    btn[i] = "lbtn."+String(i);
  }

  File configFile = FileFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open SCREEN config file for reding");
    return;
  }
  
  DynamicJsonDocument root(1024);

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
    to_debug(3,"WS didgi read cofig","parseObject() failed");
    return;
  }

  for(byte i = 0; i<5; i++){
    btn[i] = root["btn_"+String(i)].as<String>();
  }
  standby_screen = root["standby_screen"].as<String>();
  standby_time = StringToInt(root["standby_time"].as<String>());

}

bool SCREEN::save(){
  DynamicJsonDocument root(1024);

  for(byte i = 0; i<5; i++){
    root["btn_"+String(i)] = btn[i];
  }
  root["standby_screen"] = standby_screen;
  root["standby_time"] = standby_time;

  File configFile = FileFS.open("/config/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing"); 
    return false;
  }else{
    serializeJson(root, configFile);
    configFile.close();
  }

  return true;
}

void SCREEN::runCMD(String cmd){
  if(cmd == "down"){
    pageI++;
    neadRedraw = 2;
    return;
  }
  if(cmd == "up"){
    pageI--;
    neadRedraw = 2;
    return;
  }

  Serial.print(cmd+" "+String(cmdHere)+"  ");
  if(cmd == "inc" and cmdHere == 1){
    float val = getAddrArhiveF(cmdStr);
    val += step;
    if(val>max)val=max;
    Serial.println(cmdStr+" "+String(val));
    pub_value(cmdStr,String(val));
    return;
  }
  if(cmd == "dec" and cmdHere == 1){
    float val = getAddrArhiveF(cmdStr);
    val -= step;
    if(val<min)val=min;
    Serial.println(cmdStr+" "+String(val));
    pub_value(cmdStr,String(val));
    return;
  }
  if(cmd == "enter"){
    if(cmdHere == 2){
      Serial.println(cmdStr+" "+cmdVal);
      pub_value(cmdStr,cmdVal);
    }
    if(cmdHere == 3){
      Serial.println(cmdStr);
      loadScreen(cmdStr);
    }
    if(cmdHere == 4){
      float val = getAddrArhiveF(cmdStr);
      Serial.println(cmdStr+" "+String(val));
      pub_value(cmdStr,val==0?"255":"0");
    }
    return;
  }

  Serial.println(" none");
}

void SCREEN::loadScreen(String name){
  if(name==""){
    name = standby_screen;
  }
  boolean inNewScreen = false;
  if(lastScreen != name){
    Serial.print("loadScreen  ");
    Serial.print(lastScreen);
    Serial.print(" -> ");
    Serial.println(name);
    pageI = 0;
    pageI_last = -1;
    cmdHere = -1;
    lastScreen = name;
    inNewScreen = true;
  }
  //StaticJsonBuffer<200> jsonBuffer;
  //addrInScreen = jsonBuffer.createNestedArray();

  File configFile = FileFS.open("/screen/"+name+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open screen json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(1024);
  deserializeJson(JSON, buf.get());

  u8g2.clearBuffer();
  addr_count = 0;

  if(inNewScreen){
    for(byte i = 0; i<5; i++){
      if(JSON.containsKey("cmd"+String(i))){
        cmd[i] = JSON["cmd"+String(i)].as<String>();
      }else{
        cmd[i] = "";
      }
    }
  }

  if(!JSON.containsKey("fullscreen") || !JSON["fullscreen"]){
    File configFile = FileFS.open("/screen/global.json", "r");
    if (configFile) {
      size_t size = configFile.size();
      std::unique_ptr<char[]> buf(new char[size]);
      configFile.readBytes(buf.get(), size);

      DynamicJsonDocument JSON(1024);
      deserializeJson(JSON, buf.get());

      if(inNewScreen){
        titleH = JSON.containsKey("titleH")?StringToInt(JSON["titleH"]):16;
      }

      JsonVariant data = JSON["data"];
      renderJson(data);
    }
  }else{
    titleH = 0;
  }

  if(JSON["type"]=="menu"){
    JsonVariant menu = JSON["menu"];
    drowMenu(menu);
  }
  if(JSON["type"]=="list"){
    JsonVariant menu = JSON["menu"];
    drowMenu(menu, false);
  }
  if(JSON["type"]=="custom"){
    JsonVariant data = JSON["data"];
    renderJson(data);
  }

  u8g2.sendBuffer();
}

void SCREEN::switch_(int x, int y, int w, int h, boolean val){
  int r = h/2;
  u8g2.drawRFrame(x,y,w,h,r);
  if(val){
    u8g2.drawDisc(x+w-r-1,y+r,r-2);
  }else{
    u8g2.drawDisc(x+r+1,y+r,r-2);
  }
}

void SCREEN::button(int x, int y, int w, String str) {
    u8g2.setFont(u8g2_font_5x8_tf);
    u8g2.drawRFrame(x, y, w, u8g2.getMaxCharHeight() + 6, 4);
    int centeredX = x + (w / 2) - ((str.length() * (u8g2.getMaxCharWidth())) / 2);
    int centeredY = y + u8g2.getMaxCharHeight() + 2;
    u8g2.drawStr(centeredX, centeredY, str.c_str());
}

void SCREEN::progressbar(int x, int y, int w, int h, float minVal,float maxVal,float value) {
  if (value > maxVal) value = maxVal;
  if (value < minVal) value = minVal;
  float persent = (value-minVal) / (maxVal-minVal);
  progressbar(x, y, w, h, persent);
}

void SCREEN::progressbar(int x, int y, int w, int h, float value) {
    u8g2.drawFrame(x, y, w,  h);
    u8g2.drawBox(x + 2, y + 2, (w - 4) * value,  h - 3);
}

void SCREEN::renderJson(JsonVariant& array){
  for (byte i = 0; i < array.size(); i++) {
    JsonVariant item = array[i];
    String value = "";
    if(item.containsKey("addr")){
      value = getAddrArhive(item["addr"]);
      addAddr(item["addr"]);

      if(item.containsKey("numAfterDecimal")){
        value = Sfloat(value,item["numAfterDecimal"]);
      }
    }else if(item.containsKey("value")){
      value = item["value"].as<String>();
    }

    if(item.containsKey("font-mode")){
      u8g2.setFontMode(item["font-mode"]);
    }else{
      u8g2.setFontMode(1);
    }

    if(item.containsKey("draw-color")){
      u8g2.setDrawColor(item["draw-color"]);
    }else{
      u8g2.setDrawColor(1);
    }

    if(item["type"]=="wifi"){
      int x = item.containsKey("x")?StringToInt(item["x"]):Width-14;
      int y = item.containsKey("y")?StringToInt(item["y"]):-2;
      drowWIFI(x,y);
      continue;
    }

    if(item["type"]=="HLine"){
      int x = item.containsKey("x")?StringToInt(item["x"]):0;
      int w = item.containsKey("w")?StringToInt(item["w"]):Width;
      int y = item.containsKey("y")?StringToInt(item["y"]):titleH-1;
      u8g2.drawHLine(x,y,w);
      continue;      
    }

    if(item["type"]=="VLine"){
      int x = item.containsKey("x")?StringToInt(item["x"]):0;
      int h = item.containsKey("h")?StringToInt(item["h"]):Height;
      int y = item.containsKey("y")?StringToInt(item["y"]):1;
      u8g2.drawVLine(x,y,h);
      continue;      
    }

    if(item["type"]=="box"){
      uint8_t x = item.containsKey("x")?StringToInt(item["x"]):0;
      uint8_t y = item.containsKey("y")?StringToInt(item["y"]):Height;
      uint8_t w = item.containsKey("w")?StringToInt(item["w"]):Width;
      uint8_t h = item.containsKey("h")?StringToInt(item["h"]):10;
      u8g2.drawBox(x,y,w,h);
      continue;
    }

    if(item["type"]=="frame"){
      uint8_t x = item.containsKey("x")?StringToInt(item["x"]):0;
      uint8_t y = item.containsKey("y")?StringToInt(item["y"]):Height;
      uint8_t w = item.containsKey("w")?StringToInt(item["w"]):Width;
      uint8_t h = item.containsKey("h")?StringToInt(item["h"]):10;
      u8g2.drawFrame(x,y,w,h);
      continue;
    }

    if(item["type"]=="rframe"){
      uint8_t x = item.containsKey("x")?StringToInt(item["x"]):0;
      uint8_t y = item.containsKey("y")?StringToInt(item["y"]):Height;
      uint8_t w = item.containsKey("w")?StringToInt(item["w"]):Width;
      uint8_t h = item.containsKey("h")?StringToInt(item["h"]):10;
      uint8_t r = item.containsKey("r")?StringToInt(item["r"]):4;
      u8g2.drawRFrame(x,y,w,h,r);
      continue;
    }

    if(item["type"]=="circle"){
      uint8_t x = item.containsKey("x")?StringToInt(item["x"]):0;
      uint8_t y = item.containsKey("y")?StringToInt(item["y"]):Height;
      uint8_t r = item.containsKey("r")?StringToInt(item["r"]):20;
      uint8_t mode = item.containsKey("mode")?StringToInt(item["mode"]):U8G2_DRAW_ALL;
      u8g2.drawCircle(x, y, r, mode);
      continue;
    }

    if(item["type"]=="disk"){
      uint8_t x = item.containsKey("x")?StringToInt(item["x"]):0;
      uint8_t y = item.containsKey("y")?StringToInt(item["y"]):Height;
      uint8_t r = item.containsKey("r")?StringToInt(item["r"]):20;
      uint8_t mode = item.containsKey("mode")?StringToInt(item["mode"]):U8G2_DRAW_ALL;
      u8g2.drawDisc(x, y, r, mode);
      continue;
    }

    if(item.containsKey("font-size")){
      setFont(StringToInt(item["font-size"]));
    }

    if(item.containsKey("substr")){
      if(item["substr"].is<int>()){
        value = value.substring(item["substr"]);
      }else if(item["substr"].size()==1){
        value = value.substring(item["substr"][0]);
      }else{
        value = value.substring(item["substr"][0],item["substr"][1]);
      }
    }

    if(item["type"]=="text"){
      //item.printTo(Serial);
      //Serial.println();
      int x = item.containsKey("x")?StringToInt(item["x"]):1;
      int y = item.containsKey("y")?StringToInt(item["y"]):titleH-2;
      if(item.containsKey("text")){
        value=value + item["text"].as<String>();
      }
      char* text = StringToCharH(value);
      u8g2.drawUTF8(x, y, text);
      continue;      
    }

    if(item["type"]=="switch"){
      uint8_t x = item.containsKey("x")?StringToInt(item["x"]):0;
      uint8_t y = item.containsKey("y")?StringToInt(item["y"]):Height;
      uint8_t w = item.containsKey("w")?StringToInt(item["w"]):Width;
      uint8_t h = item.containsKey("h")?StringToInt(item["h"]):10;
      boolean val = value!="0";
      int v=StringToInt(value);
      switch_(x,y,w,h,v);
    }

    if(item["type"]=="gauge"){
      uint8_t x = item.containsKey("x")?StringToInt(item["x"]):Width/2;
      uint8_t y = item.containsKey("y")?StringToInt(item["y"]):Height-1;
      uint8_t r = item.containsKey("r")?StringToInt(item["r"]):Height-2;
      float minVal = item.containsKey("min")?StringToFloat(item["min"]):0;
      float maxVal = item.containsKey("max")?StringToFloat(item["max"]):100;
      float v = StringToFloat(value);
      gauge(x, y, r, minVal, maxVal, v);
      continue;
    }

    if(item["type"]=="button"){
      int x = item.containsKey("x")?StringToInt(item["x"]):0;
      int w = item.containsKey("w")?StringToInt(item["w"]):Width;
      int y = item.containsKey("y")?StringToInt(item["y"]):0;
      button(x, y, w, value);
      continue;
    }

    if(item["type"]=="progressbar"){
      uint8_t x = item.containsKey("x")?StringToInt(item["x"]):0;
      uint8_t y = item.containsKey("y")?StringToInt(item["y"]):Height;
      uint8_t w = item.containsKey("w")?StringToInt(item["w"]):Width;
      uint8_t h = item.containsKey("h")?StringToInt(item["h"]):10;
      float minVal = item.containsKey("min")?StringToFloat(item["min"]):0;
      float maxVal = item.containsKey("max")?StringToFloat(item["max"]):100;
      float v = StringToFloat(value);
      progressbar(x, y, w, h,  minVal, maxVal,v);
      continue;
    }
  }
}

int SCREEN::rotX(int cx, int r, int degrees) {
    return cx + (r - 2) * cos(2*PI * (degrees / 360) - PI);
}
int SCREEN::rotY(int cy, int r, int degrees) {
    return cy + (r - 2) * sin(2*PI * (degrees / 360) - PI);
}

void SCREEN::gauge(uint8_t x, uint8_t y, uint8_t r, float minVal,float maxVal,float value) {
  if (value > maxVal) value = maxVal;
  if (value < minVal) value = minVal;
  uint8_t degrees = 180 * (value-minVal) / (maxVal-minVal);
  gauge(x, y,r,degrees);
}

void SCREEN::gauge(uint8_t x, uint8_t y, uint8_t r, uint8_t degrees) {
    uint8_t rx = x + r;
    uint8_t ry = y + r;
 
    // draw the outer circle segments
    u8g2.drawCircle(rx, ry, r, U8G2_DRAW_UPPER_LEFT);
    u8g2.drawCircle(rx, ry, r, U8G2_DRAW_UPPER_RIGHT);
    u8g2.drawCircle(rx, ry, r - (r/8), U8G2_DRAW_UPPER_LEFT);
    u8g2.drawCircle(rx, ry, r - (r/8), U8G2_DRAW_UPPER_RIGHT);
 
    // draw the inner disc segments
    u8g2.drawDisc(rx, ry, r/4, U8G2_DRAW_UPPER_RIGHT);
    u8g2.drawDisc(rx, ry, r/4, U8G2_DRAW_UPPER_LEFT);

    // the needle
    uint8_t px = rotX(rx, r - r/8, degrees);
    uint8_t py = rotY(ry, r - r/8, degrees);
    u8g2.drawLine(rx, ry, px, py);

   
    // long ticks
    for (int n = 0; n <= 180; n+=30) {
        int x1 = rotX(rx, r, n);
        int y1 = rotY(ry, r, n);
        int x2 = rotX(rx, r - (r/4), n);
        int y2 = rotY(ry, r - (r/4), n);

        u8g2.drawLine(x1, y1, x2, y2);
    }

    // short ticks
    for (int n = 0; n <= 180; n+=5) {
        int x1 = rotX(rx, r, n);
        int y1 = rotY(ry, r, n);
        int x2 = rotX(rx, r - (r/16), n);
        int y2 = rotY(ry, r - (r/16), n);

        u8g2.drawLine(x1, y1, x2, y2);
    }
}

void SCREEN::setFont(String name){

}

void SCREEN::setFont(int size){
  if(size == 5){
    u8g2.setFont(u8g2_font_5x8_t_cyrillic);
    return;
  }
  if(size == 6){
    u8g2.setFont(u8g2_font_6x12_t_cyrillic);
    return;
  }
  if(size == 7){
    u8g2.setFont(u8g2_font_7x13_t_cyrillic);
    return;
  }
  if(size == 8){
    u8g2.setFont(u8g2_font_8x13_t_cyrillic);
    return;
  }
  if(size == 9){
    u8g2.setFont(u8g2_font_9x15_t_cyrillic);
    return;
  }
  if(size == 10){
    u8g2.setFont(u8g2_font_10x20_t_cyrillic);
    return;
  }
  if(size = 24){
    u8g2.setFont(u8g2_font_inr24_t_cyrillic);
    return;
  }
  if(size = 27){
    u8g2.setFont(u8g2_font_inr27_t_cyrillic);
    return;
  }
  if(size = 30){
    u8g2.setFont(u8g2_font_inr30_t_cyrillic);
    return;
  }
  if(size = 33){
    u8g2.setFont(u8g2_font_inr33_t_cyrillic);
    return;
  }
  if(size = 38){
    u8g2.setFont(u8g2_font_inr38_t_cyrillic);
    return;
  }
}

void SCREEN::drowWIFI(int x, int y){
  if(!wifiIsConnected)return;
  u8g2.setDrawColor(1);
  String v = getAddrArhive("lrssi");
  int value = StringToInt(v);
  value += 82;
  if(value < 0) value=0;
  if(value > 48) value = 39;
  value = value/13 + 1;
  y += 6;

  for (byte i = 0; i < value; i++) {
    u8g2.drawCircle(x,y,i*3, U8G2_DRAW_UPPER_RIGHT);
  }
}

void SCREEN::drowMenu(JsonVariant& menu, bool isMenu){
  if(menu.containsKey("font-size")){
    setFont(StringToInt(menu["font-size"]));
  }else{
    u8g2.setFont(u8g2_font_5x8_t_cyrillic);
  }
  
  u8g2.setDrawColor(1);
  byte lineH = u8g2.getMaxCharHeight();
  byte maxLine = (Height-titleH)/lineH;
  byte maxW = Width;
  
  JsonVariant array = menu["items"];
  
  int arraySize =  array.size();
  if(pageI<0)pageI=0;
  if(pageI>=arraySize)pageI=arraySize-1;

  int firstItem = 0;

  if(arraySize>maxLine){
    maxW = maxW - 5;
    int sh = Height - titleH -1;
    int w = 3;
    //u8g2.drawFrame(maxW+2,titleH+1,w,sh);
    u8g2.drawHLine(maxW+2, titleH+1, w);
    u8g2.drawHLine(maxW+2, titleH+sh, w);
    u8g2.drawVLine(maxW+3, titleH+1, sh);
    
    if(isMenu){
      if (maxLine/2<pageI){
        firstItem = pageI - maxLine/2;
        if(firstItem+maxLine>arraySize){
          firstItem = arraySize - maxLine;
        } 
      }
    }else{
      if (pageI>=(arraySize-maxLine)){
        pageI=arraySize-maxLine;
      }
      firstItem = pageI;
    }

    int h = sh*maxLine/arraySize;
    if(h<4)h=4;

    sh -= h;
    sh = sh*firstItem/(arraySize - maxLine)+titleH+1;

    u8g2.drawBox(maxW+2,sh,w,h);

    arraySize = maxLine;
  };
  u8g2.setDrawColor(1);
  byte y = titleH + lineH;

  for (int j = 0; j< maxLine; j++){
    int i = firstItem + j;
    JsonObject item = array[i];
    if(item.isNull()) continue;
    //Serial.println("item:");
    //serializeJsonPretty(item,Serial);
    //Serial.println();

    u8g2.drawUTF8(isMenu?10:3, y, item["title"]);

    int selEl = 0;
    if(item.containsKey("addr")){
      
      byte dw = 0;
      byte h = lineH-1;
      if(item.containsKey("min") && item.containsKey("min")){
        dw = 10;
        int n = item.containsKey("numAfterDecimal")?item["numAfterDecimal"]:2;
        String s = Sfloat(item["max"].as<String>(),n);
        dw += u8g2.getUTF8Width(StringToChar(s));
        u8g2.drawRBox(maxW-h,y-h,h,h,2);
        u8g2.drawRBox(maxW-h-dw,y-h,h,h,2);
        u8g2.setDrawColor(0);
        u8g2.drawHLine(maxW-h+1,y-h/2-1 , h-2);
        u8g2.drawVLine(maxW-h/2-1,y-h+1 , h-2);

        u8g2.drawHLine(maxW-h-dw+1,y-h/2-1 , h-2);

        u8g2.setDrawColor(1);
        selEl = 1;
        dw = 10;  
      }     
      String txt = getAddrArhive(item["addr"]);
      if(item.containsKey("numAfterDecimal")){
        txt = Sfloat(txt,item["numAfterDecimal"]);
      }
      if(item.containsKey("type") && item["type"]=="switch"){
        int v=StringToInt(txt);
        switch_(maxW-lineH*2-3,y-h,lineH*2,h,v!=0);
        txt="";
        selEl=4;
      }
      addAddr(item["addr"]);
      char* text = StringToCharH(txt);
      int x = maxW - u8g2.getUTF8Width(text)-dw;
      u8g2.drawUTF8(x, y, text);
    }

    if(isMenu){
      if(item.containsKey("addres")){
        selEl = 2;
      }

      if(item.containsKey("screen")){
        selEl = 3;
      }

      if(pageI==i){
        u8g2.setFont(u8g2_font_unifont_t_symbols);
        if(selEl==0) u8g2.drawGlyph(0, y+3, 0x25b7);// стрелка
        if(selEl==1) u8g2.drawGlyph(0, y+3, 0x25b6);// стрелка заполненная
        if(selEl==2) u8g2.drawGlyph(0, y+6, 0x21b3);// выбор
        if(selEl==3) u8g2.drawGlyph(0, y+1, 0x260d);// ссылка
        if(selEl==4) u8g2.drawGlyph(0, y+1, 0x2194);// ссылка влево/вправо
        if(menu.containsKey("font-size")){
          setFont(StringToInt(menu["font-size"]));
        }else{
          u8g2.setFont(u8g2_font_5x8_t_cyrillic);
        }
      }
    }

    y+=lineH;
    
    if(isMenu and pageI==i and pageI != pageI_last){
      cmdHere = selEl;
      //item.printTo(Serial);
      //Serial.println("Set cmdHere "+String(cmdHere));
      if(selEl==0) continue;

      if(selEl==1){
        min = item.containsKey("min")?StringToFloat(item["min"]):0;
        max = item.containsKey("max")?StringToFloat(item["max"]):100;
        step = item.containsKey("step")?StringToFloat(item["step"]):10;
        cmdStr = item.containsKey("addr")?item["addr"].as<String>():"";        
      }
      if(selEl==2){
        cmdStr = item.containsKey("addres")?item["addres"].as<String>():"";
        cmdVal = item.containsKey("val")?item["val"].as<String>():"";  
      }
      if(selEl==3){
        cmdStr = item.containsKey("screen")?item["screen"].as<String>():"";
      }

      if(selEl==4){
        cmdStr = item.containsKey("addr")?item["addr"].as<String>():"";
      }
    }
  }
  pageI_last = pageI;
}


void SCREEN::initAddrArhive(){
  Serial.println("--Start init screan--");
  #ifdef ESP32
    File dir = FileFS.open("/screen");
  #else
    Dir dir = FileFS.openDir("/screen");
  #endif
  while_dir() {
    String data;

    #ifdef ESP32
      File f = FileFS.open(file.name(), "r");
    #else
      File f = FileFS.open(dir.fileName(), "r");
    #endif
    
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
    #ifdef ESP32
      file = dir.openNextFile();
    #endif
  }
}

void SCREEN::init(){
  neadRedraw = 5;
}

void SCREEN::loop(){
  if(neadRedraw > 0){
    neadRedraw--;
    if(neadRedraw==0){
      loadScreen(lastScreen);
    }
  }

  if(standby_time>0 and lastScreen != standby_screen){
    standby_timer--;
    if(standby_timer==0){
      Serial.println("load standby_screen");
      loadScreen(standby_screen);
    }
  }
}

void SCREEN::menuItem(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool SCREEN::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("standby_screen")){
    for(byte i = 0; i<5; i++){
      btn[i] = server.arg("btn_"+String(i));
    }
    lastScreen = server.arg("lastScreen");
    standby_screen = server.arg("standby_screen");
    standby_time = StringToInt(server.arg("standby_time"));
  }

  for(byte i = 0; i<5; i++){
    root["btn_"+String(i)] = btn[i];
  }
  root["lastScreen"] = lastScreen;
  root["standby_screen"] = standby_screen;
  root["standby_time"] = standby_time;

  //задаем параметры с хначениями в массив

  if (server.hasArg("standby_screen")){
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

void SCREEN::val(JsonDocument& root){
  /*JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".color";
  data["type"]="out.color";
  data["val"]=15;*/
  //data["mqtt"]=addr;
}

void SCREEN::dataIn(String addr,String val,String addr08,byte j){
  for(byte i = 0; i<5; i++){
    if(btn[i]==addr){
      int v = StringToInt(val);
      /*Serial.print(addr);
      Serial.print(" ");
      Serial.print(v!=0?"true":"false");
      Serial.print(" ");
      Serial.print(i);
      Serial.print(" ");
      Serial.println(cmd[i]);*/
      Serial.print("runCMD ");
      Serial.print(v);
      Serial.print(" ");
      Serial.println(cmd[i]);
      if(v!=0 and cmd[i]!=""){
        runCMD(cmd[i]);
      }
      standby_timer = standby_time*T_PERIOD;
      return;
    };
  }

  if(addr.length()<5)return;
  for (int i = 0; i < addr_count; i++){
    if(screen_addr[i]==addr){
      neadRedraw = 2;
      return;
    }
  }  
}

void SCREEN_Model_init() {
  #ifdef SCREEN_NAME
    addModel(new SCREEN(SCREEN_NAME));
  #else
    addModel(new SCREEN());
  #endif
}