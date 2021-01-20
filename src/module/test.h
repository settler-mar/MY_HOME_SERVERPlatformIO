class BUTTON_Model : public BaseModule { 
  public:  
    BUTTON_Model(String _name = "button");  
    void loop();
    void menuItem(JsonDocument& root);
    bool config_http(String url);
    void val(JsonDocument& root);
    void dataIn(String,String,String,byte);
    String get_name(){return url;};

  private:
    boolean configJson();
    boolean load();
    void init();
    boolean save();

    String baseJson="/pages_base/buttons.json";
  
    String url="ws-didgi";
    String name;

    byte color = 0;
    String value = "0000";
    byte dot = 0;

    String addr_val = "m/BUTTON_Model/val";
    String addr_color = "m/BUTTON_Model/color";
};

BUTTON_Model::BUTTON_Model(String _name){
  name = _name;

  configJson();
  load();
  init();
}

boolean BUTTON_Model::configJson(){
  tryLoad("BUTTON page",baseJson, JSON, 2024);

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

boolean BUTTON_Model::load(){
  tryLoad("ANALOG load config","/config/"+url+".json", root, 1024);

  loadStr(addr_val,"mqtt",root);
  loadInt(dot,"dot",root);
}

bool BUTTON_Model::save(){
  DynamicJsonDocument root(1024);

  varToDict(addr_val,"mqtt",root);
  varToDict(dot,"interval",root);

  trySave("ANALOG save config","/config/"+url+".json", root);
  return true;
}

void BUTTON_Model::init(){
}

void BUTTON_Model::loop(){

}

menuItemAdd(BUTTON_Model)

bool BUTTON_Model::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("dot")){
    addr_val = server.arg("addr_val");
    dot = StringToInt(server.arg("dot"));
  }

  root["dot"] = dot;
  root["addr_val"]=addr_val;

  if (server.hasArg("dot")){    
    if (!save()) {
      to_debug(3,"Failed to open config file for writing");
      root["err"]="Data updated error.";   
    }else{
      root["msg"]="Data updated.";      
    }
  }

  root["val"]=1;
  root["local_name"] = url;
  
  String out;
  serializeJson(root, out);
  server.send ( 200, "text/html", out );
  return true;
}

void BUTTON_Model::val(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".color";
  data["type"]="out.color";
  data["val"]=15;
  //data["mqtt"]=addr;
}

void BUTTON_Model::dataIn(String addr,String val,String addr08,byte j){
  
}

void BUTTON_Model_init() {
  const String NAME_[] = BUTTON_CTRL;
  int cnt=COUNT(NAME_);
  for(int i=0;i<cnt;i++){
    addModel(new BUTTON_Model(NAME_[i]));
  }
}