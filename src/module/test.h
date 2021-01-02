//#include <Adafruit_NeoPixel.h>

class ROLLER_BLINDS_MODUL : public BaseModule { 
  public:  
    ROLLER_BLINDS_MODUL(String _name = "ws didgi");  
    void loop();
    void menuItem(JsonDocument& root);
    bool config_http(String url);
    void val(JsonDocument& root);
    void dataIn(String,String,String,byte);

  private:
    boolean configJson();
    boolean load();
    void init();
    boolean save();
  
    String url="ws-didgi";
    String name;

    byte color = 0;
    String value = "0000";
    byte dot = 0;

    String addr_val = "m/ROLLER_BLINDS_MODUL/val";
    String addr_color = "m/ROLLER_BLINDS_MODUL/color";
};

ROLLER_BLINDS_MODUL::ROLLER_BLINDS_MODUL(String _name){
  name = _name;

  configJson();
  load();
  init();
}

boolean ROLLER_BLINDS_MODUL::configJson(){
  tryLoad("ANALOG page",baseJson, JSON, 2024);

  JSON["title"]=name;
  JSON["url"]="/"+url;
  addProtocolList(JSON);

  configFile = FileFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

boolean ROLLER_BLINDS_MODUL::load(){
  tryLoad("ANALOG load config","/config/"+url+".json", root, 1024);

  loadStr(mqtt,"mqtt",root);
  loadInt(interval,"interval",root);

  if(interval<3)interval=3;
  active = true;

  if(mode){
    if(mode==1){
      loadInt(r_nom,"r_nom",root);
      loadInt(r_bals,"r_bals",root);
    }
    loadFloat(a, "a", root);
    loadFloat(b, "b", root);
    loadFloat(c, "c", root);
  }
}

bool ROLLER_BLINDS_MODUL::save(){
  DynamicJsonDocument root(1024);

  arrToArr(mqtt,"mqtt",root);
  arrToArr(interval,"interval",root);

  if(mode){
    arrToArr(a, "a", root);
    arrToArr(b, "b", root);
    arrToArr(c, "c", root);
    if(mode==1){
      arrToArr(r_nom,"r_nom",root);
      arrToArr(r_bals,"r_bals",root);
    }
  }

  trySave("ANALOG save config","/config/"+url+".json", root);
  return true;
}

void ROLLER_BLINDS_MODUL::init(){
}

void ROLLER_BLINDS_MODUL::loop(){

}

menuItemAdd(ROLLER_BLINDS_MODUL)

bool ROLLER_BLINDS_MODUL::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval")){
    mqtt = server.arg("mqtt");
    interval = StringToInt(server.arg("interval"));
    if(interval<3)interval=3;
    active = true;
  }

  root["mqtt"] = mqtt;
  root["interval"]=interval;

  if (server.hasArg("interval")){    
    if (!save()) {
      to_debug(3,"Failed to open config file for writing");
      root["err"]="Data updated error.";   
    }else{
      root["msg"]="Data updated.";      
    }
  }

  root["val"]=level;
  root["local_name"] = url;
  
  String out;
  serializeJson(root, out);
  server.send ( 200, "text/html", out );
  return true;
}

void ROLLER_BLINDS_MODUL::val(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".color";
  data["type"]="out.color";
  data["val"]=15;
  //data["mqtt"]=addr;
}

void ROLLER_BLINDS_MODUL::dataIn(String addr,String val,String addr08,byte j){
  
}

void ROLLER_BLINDS_init() {
  #ifdef ROLLER_BLINDS_MODUL_NAME
    addModel(new ROLLER_BLINDS_MODUL(ROLLER_BLINDS_MODUL_NAME));
  #else
    addModel(new ROLLER_BLINDS_MODUL());
  #endif
}