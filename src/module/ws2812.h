#include <Adafruit_NeoPixel.h>

#define color_cnt 5
#define BASE_COLORS_CNT 10
const uint8_t BASE_COLORS[]= { 0xFF0000,0x00FF00,0x0000FF,0xFFFFFF,0xFFFF00,0x00FFFF,0xFF00FF,0x400080,0xFF3000,0x800000};
#define BLACK   0x000000
#define WHITE   0xFFFFFF

class WS2812Model : public BaseModule { 
  public:  
    WS2812Model(uint8_t p,String name_="WS2812");  
    void loopFast();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void addrIn(String,String,String,byte);
    #ifdef MQTT_CLIENT
      void mqttIn(String,String,byte,String);
    #endif

  private:
    Adafruit_NeoPixel pixels = Adafruit_NeoPixel(100, 0, NEO_GRB + NEO_KHZ800);

    void configJson();
    void init();
    void load();
    bool save();

    uint32_t color_wheel_br(int,byte);
    uint32_t color_wheel(int);
    uint32_t wave_color(byte);
    void ADDCounter();
    void setPixelColor(int,uint32_t);
    void setAllColor(uint32_t);
    void on();
    void off();
    void testInData(String,String);

    void ws_efect(boolean),
         ws_efect_candy(boolean),
         ws_efect_run(boolean),
         ws_efect_add(boolean),
         ws_efect_raduga(),
         ws_efect_flash_raduga(boolean),
         ws_efect_rnd(),
         ws_efect_wave(boolean);

    
    String baseJson="/pages_base/ws2812.json";
    uint8_t pin;
    String name;
    String url;

    float DK;

    int ws_step=0; //для большого шага расчетная велчина от времени
    int ws_micro_step=0;
    int ws_step_cnt=0;//счетчик большого шага
    int ws_micro_step_cnt=0;//счетчик мелкого шага (примерно 0.5 от большого)
    int ws_sel_color=0;
    int ws_sel_color_cnt=0;
    int ws_effect_cnt=0; //счетчик внутри эффекта
    int ws_effect_cnt2=0; //счетчик внутри эффекта
    int counter;
    int cnt; //количество пикселей с учетом сегментации
    byte state; //вкл/выкл ленты
    byte dim_step=20;//для плавного наращивания яркости
    int run_counter = 0;//Счетчик проходов

    //настройки
    String mqtt_control = "m/koreidor/control";
    String mqtt_in_line = "m/koreidor/move_down";
    String mqtt_in_revers = "m/koreidor/move_up";
    String mqtt_out = "m/koreidor/analog";
    String mqtt_br  = "m/koreidor/br";

    int led_cnt=10;
    int led_z=1;
    int led_d=1;
    int micro_step_d=100;
    int step_d=120;
    int br=200;
    int effect=0; //эффект
    int color = 4; //цвет
    int dir = 0; //направление
    int run_cnt = 0; //Количество проходов до выключения

    /*#ifdef MQTT_CLIENT
      String mqtt;
    #endif*/
};

#include "module/ws_efect.h"

WS2812Model::WS2812Model(uint8_t p,String name_){
  name=name_;
  pin=p;
  url="ws2812-"+String(pin);

  //#ifdef MQTT_CLIENT
    
  //#endif

  configJson();
  load();

  //pixels = Adafruit_NeoPixel(led_cnt, pin, NEO_GRB + NEO_KHZ800);
  pixels.setPin(pin);
  //pixels.begin();
  init();
}  

uint32_t WS2812Model::color_wheel_br(int pos,byte br) {
  byte r = 0;
  byte g = 0;
  byte b = 0;
  if(pos==256){
    r=255;
    g=255;
    b=255;
  }else{
    pos=pos % 255;
    pos = pos * 3;
    if (pos<=255){
      b=pos;
      r=255-pos;
    }else if(pos<510){
      pos=pos-255;
      g=pos;
      b=255-pos;
    }else{
      pos=pos-510;
      r=pos;
      g=255-pos;
    }
  }
  if(br<255){
    r=br*r/255;
    g=br*g/255;
    b=br*b/255;
  }
  return pixels.Color(r,g,b);
}

uint32_t WS2812Model::color_wheel(int pos) {
 return color_wheel_br(pos,255);
}

uint32_t  WS2812Model::wave_color(byte i){
  int r,g,b;
  if(ws_sel_color>4){
      ws_sel_color=ws_sel_color % 4;
  }
  switch (ws_sel_color) {
    case 0://сине-березовый
      r=0;
      g=random(0,80);
      b=random(100,255);
      break;    
    case 1://сине-фиолетовый
      r=random(0,80);
      g=0;
      b=random(100,255);
      break;
    case 2://зеленый-белый
      r=random(0,50);
      g=random(180,255);
      b=r;
      break;
    case 3://красно-оранжевый
      r=random(100,255);
      g=random(0,150);
      b=0;
      break;
    case 4://сине-белый
      r=random(0,100);
      g=r;
      b=random(150,255);;
      break;
  }
  if(i>dim_step){
    return pixels.Color(lowByte(r),lowByte(g),lowByte(b));
  }else{
    r=r*i/dim_step;
    g=g*i/dim_step;
    b=b*i/dim_step;
    return pixels.Color(lowByte(r),lowByte(g),lowByte(b));
  }
}

void WS2812Model::ADDCounter(){
  //to_debug(3,"ADDCounter",run_counter);
  if(run_cnt==0){
    return;
  }
  run_counter++;
  if(run_counter>=run_cnt){
    run_counter=0;
    off();
    //mqtt_pub(ws2812_mqtt_out,"end");
    return;
  }
}

void WS2812Model::setAllColor(uint32_t color){
  for(int j=0;j<led_cnt;j++){
    pixels.setPixelColor(j, color);
  }
}

void WS2812Model::setPixelColor(int i,uint32_t color){
  if(dir){
    i=cnt-i-1;
  }
  i=i%cnt;
  i=(led_d + i*led_z) % led_cnt;
  pixels.setPixelColor(i % led_cnt , color);
  if(led_z>1){
    for(int j=1;j<led_z;j++){
      i++;
      pixels.setPixelColor(i % led_cnt, color);
    }
  }
}

void WS2812Model::init(){
  if(led_z<1) led_z=1;
  if(led_z>led_cnt) led_z=led_cnt;

  cnt = led_cnt/led_z;
  DK = 255/cnt;
  led_d = led_d % cnt;

  mqtt_add_out_mode(mqtt_control);
  mqtt_add_out_mode(mqtt_in_line);
  mqtt_add_out_mode(mqtt_in_revers);
  mqtt_add_out_mode(mqtt_out);
  mqtt_add_out_mode(mqtt_br);

  pixels.updateLength(led_cnt);
  //pixels.updateType(NEO_GRB + NEO_KHZ800);
  //pixels.setPin(pin);
  pixels.begin();

  pixels.setBrightness(5);
  if(run_cnt>0){
    off();
  }
}

void WS2812Model::load(){
  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open WS RUN "+String(pin)+" config file for reding");
    return;
  }
  String line = configFile.readStringUntil('\n');
    //Serial.println(line);
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
   Serial.println("parseObject() failed");
   to_debug(3,"parseObject() failed WS RUN "+String(pin));
  }else{

    mqtt_control = root["mqtt_control"].as<String>();
    mqtt_in_line = root["mqtt_in_line"].as<String>();
    mqtt_in_revers = root["mqtt_in_revers"].as<String>();
    mqtt_out = root["mqtt_out"].as<String>();
    mqtt_br = root["mqtt_br"].as<String>();

    led_cnt=StringToInt(root["led_cnt"].as<String>());
    led_z=StringToInt(root["led_z"].as<String>());
    led_d=StringToInt(root["led_d"].as<String>());
    micro_step_d=StringToInt(root["micro_step_d"].as<String>());
    step_d=StringToInt(root["step_d"].as<String>());
    br=StringToInt(root["br"].as<String>());
    effect=StringToInt(root["effect"].as<String>());
    color = StringToInt(root["color"].as<String>());
    dir = StringToInt(root["dir"].as<String>());
    run_cnt = StringToInt(root["run_cnt"].as<String>());
  }
}

void WS2812Model::configJson(){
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
    removeItemByValue(JSON["types"]["resurce"]["variant"],"mqtt");
  #endif

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

bool WS2812Model::save(){
  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  root["mqtt_control"] = mqtt_control;
  root["mqtt_in_line"] = mqtt_in_line;
  root["mqtt_in_revers"] = mqtt_in_revers;
  root["mqtt_out"] = mqtt_out;
  root["mqtt_br"] = mqtt_br;

  root["led_cnt"] =  led_cnt;
  root["led_z"] =  led_z;
  root["led_d"] =  led_d;
  root["micro_step_d"] =  micro_step_d;
  root["step_d"] =  step_d;
  root["br"] =  br;
  root["effect"] =  effect;
  root["color"] =  color;
  root["dir"] =  dir;
  root["run_cnt"] =  run_cnt;

  File configFile = SPIFFS.open("/config/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open config file for writing"); 
    return false;
  }else{
    root.printTo(configFile);
    configFile.close();
  }

  return true;
}

void WS2812Model::off(){
  //pixels.clear();
  //pixels.show();
  state=0;
}

void WS2812Model::on(){
  if(state!=1){
    state=1;
    ws_step=0;
    ws_step_cnt=0;
    ws_micro_step_cnt=0;
    ws_sel_color=0;
    ws_sel_color_cnt=0;
    ws_effect_cnt=0; //счетчик внутри эффекта
    ws_effect_cnt2=0; //счетчик внутри
  } 
  run_counter=0;
}

bool WS2812Model::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("mqtt_control")){
    mqtt_control = server.arg("mqtt_control_type")+server.arg("mqtt_control");
    mqtt_in_line = server.arg("mqtt_in_line_type")+server.arg("mqtt_in_line");
    mqtt_in_revers = server.arg("mqtt_in_revers_type")+server.arg("mqtt_in_revers");
    mqtt_out = server.arg("mqtt_out_type")+server.arg("mqtt_out");
    mqtt_br = server.arg("mqtt_br_type")+server.arg("mqtt_br");

    led_cnt=StringToInt(server.arg("led_cnt"));
    led_z=StringToInt(server.arg("led_z"));
    led_d=StringToInt(server.arg("led_d"));
    micro_step_d=StringToInt(server.arg("micro_step_d"));
    step_d=StringToInt(server.arg("step_d"));
    br=StringToInt(server.arg("br"));
    effect=StringToInt(server.arg("effect"));
    color = StringToInt(server.arg("color"));
    dir = StringToInt(server.arg("dir"));
    run_cnt = StringToInt(server.arg("run_cnt"));

    if(save()){
      root["msg"]="Data updated."; 
    }else{
      root["err"]="Data updated error.";
    }
    init();
    on();
  }

  root["mqtt_control"]=mqtt_control.substring(1);
  root["mqtt_control_type"]=mqtt_control.substring(0,1);
  root["mqtt_in_line"]=mqtt_in_line.substring(1);
  root["mqtt_in_line_type"]=mqtt_in_line.substring(0,1);
  root["mqtt_in_revers"]=mqtt_in_revers.substring(1);
  root["mqtt_in_revers_type"]=mqtt_in_revers.substring(0,1);
  root["mqtt_out"]=mqtt_out.substring(1);
  root["mqtt_out_type"]=mqtt_out.substring(0,1);
  root["mqtt_br"]=mqtt_br.substring(1);
  root["mqtt_br_type"]=mqtt_br.substring(0,1);

  root["led_cnt"] =  led_cnt;
  root["led_z"] =  led_z;
  root["led_d"] =  led_d;
  root["micro_step_d"] =  micro_step_d;
  root["step_d"] =  step_d;
  root["br"] =  br;
  root["effect"] =  effect;
  root["color"] =  color;
  root["dir"] =  dir;
  root["run_cnt"] =  run_cnt;

  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void WS2812Model::loopFast(){
  //if(!ws2812_state)return;

  if(state==0)return;
  int t_sec = millis() % 32000 ;
  int t;
  t=t_sec/micro_step_d;
  if(t==ws_micro_step)return;
  ws_micro_step=t;
  
  //to_debug(3,"ws",effect);

  ws_micro_step_cnt++;
  if(ws_micro_step_cnt>=step_d){
    //отрисовка большого шага если надо
    ws_step_cnt++;
    ws_micro_step_cnt=0;
    ws_efect(true);
  }else{
    //отрисовка микро шага если надо и если не отрисовывали основной
    ws_micro_step_cnt++;
    ws_efect(false); 
  }
/*
  t=t/step_d;
  if(ws_step>=t){
    //ws_step!=t;
    //отрисовка большого шага если надо
    ws_step_cnt++;
    ws_micro_step_cnt=0;
    ws_efect(true);
  }else{
    //отрисовка микро шага если надо и если не отрисовывали основной
    ws_micro_step_cnt++;
    ws_efect(false); 
  }*/
}

void WS2812Model::ws_efect(boolean is_big){
  if(effect==0){
    ws_efect_run(is_big);
    return;    
  }
  if(effect==1){
    //if(is_big){
      ws_efect_add(is_big);
    //}
    return;    
  }
  if(effect==2){
    ws_efect_raduga();
    return;    
  }
  if(effect==3){
     ws_efect_flash_raduga(is_big);
    return;    
  }
  if(effect==4){
    ws_efect_rnd();
    return;    
  }
  if(effect==5){
    ws_efect_candy(is_big);
    return;
  }
  if(effect==6){
    ws_efect_wave(is_big);
    return;
  }
  /*else if(effect==6){
    if(is_big){
      uint32_t color;
      color=color_wheel(ws_sel_color);
      for(byte i=0;i<ws_led_count;i++){
        WSsetPixelColor(i, color); 
      }
      WSADDCounter();
      pixels.show();
      return;   
    } 
  }*/
}


#ifdef MQTT_CLIENT
  void WS2812Model::mqttIn(String mqtt_full,String mqtt08,byte j,String val_s){
      testInData("m"+mqtt_full,val_s);
  }
#endif

void WS2812Model::addrIn(String addr,String val,String addr08,byte j){
    testInData("l"+addr,val);
}

void WS2812Model::testInData(String addr,String val){
    //дописать обработчик входящих данных
}

void WS2812Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void WS2812Model::val(JsonVariant root){
  /*JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url;
  data["val"]=value;
  if(role==0){
    data["type"]="in.didgi";
  }else{
    data["type"]="out.didgi";
  };
  
  #ifdef MQTT_CLIENT
    data["mqtt"]=mqtt;
  #endif*/
}

void WS2812Model_init(){
    constexpr uint8_t  WS2812_[] = WS2812_PINS;
    #ifdef WS2812_NAME
      const String NAME_[] = WS2812_NAME;
    #endif

    int cnt=COUNT(WS2812_);
    for(int i=0;i<cnt;i++){
      #ifdef WS2812_NAME
        addModel(new WS2812Model(WS2812_[i],NAME_[i]));
      #else
        addModel(new WS2812Model(WS2812_[i]));
      #endif
    }
}