class BaseModule   // название класса
{
  public:
    virtual void loop(){}
    virtual void loopFast(){}
    virtual void menuItem(JsonDocument& root);
    virtual bool config_http(String url);
    virtual void val(JsonDocument& root);
    virtual void mqttIn(String,String,byte,String);

    virtual void dataIn(String,String){};
    virtual void dataIn(String ,String ,String ,byte){}

    BaseModule* next() { return _next;}
    void next(BaseModule* r) { _next = r; }
    
    virtual void initAddrArhive(){};
  private:
    BaseModule* _next = nullptr;
};

bool BaseModule::config_http(String url){
  return false;
}
void BaseModule::mqttIn(String mqtt,String mqtt08,byte index,String val){
  return;
}
void BaseModule::val(JsonDocument& root){
  return ;
}

void addModel(BaseModule* model){
    Serial.println("add model");
    if (!_lastModel) {
      _firstModel = model;
      _lastModel = model;
    }
    else {
      _lastModel->next(model);
      _lastModel = model;
    }
    _lastModel->next(nullptr);
}

void loopModel(BaseModule* model){
    if(!model)return;
    model->loop();
    loopModel(model->next());
}

void loopModelFast(BaseModule* model){
    if(!model)return;
    model->loopFast();
    loopModelFast(model->next());
}

void navModel(BaseModule* model,JsonDocument& root){
    if(!model)return;
    model->menuItem(root);
    navModel(model->next(),root);
}

bool httpModel(BaseModule* model,String url){
    if(!model)return false;

    if(model->config_http(url))return true;
    httpModel(model->next(),url);
}

void valModel(BaseModule* model,JsonDocument& root){
    if(!model)return;

    model->val(root);
    valModel(model->next(),root);
}

void DataSet(BaseModule* model,String addr,String val_s,String addr08,byte j){
    if(!model)return;
    model->dataIn(addr, val_s, addr08, j);
    model->dataIn(addr, val_s);
    DataSet(model->next(), addr, val_s, addr08, j);
}

void DataSetStart(String addr,String val_s, String  addr_str08,byte j){
  if(SPIFFS.exists("/addr/"+addr)){
    File file = SPIFFS.open("/addr/"+addr, "w");
    file.print(val_s);
    file.close();
  }  

  DataSet(_firstModel,addr,val_s, addr_str08, j);
}

void pub_value(String addr,byte j,String val){
  String type=addr.substring(0,1); 
  addr=addr.substring(1);
  if(addr=="")return;
  String addrF = addr;
  if(j!=255){
    addrF=addrF+"/"+String(j);
  }

  #ifdef MQTT_CLIENT
    if(type=="m"){
      mqtt_pub(addrF,val);
      return;
    }
  #endif

  #ifdef NARODMON_CLIENT
    if(type=="n"){
      narodmon_pub(addrF,val);
      return;
    }
  #endif

  if(type=="l"){
    if(j!=255){
      String str_p08 = addr+"."+String(j);
      ModelSetLocalStart(addr,val,str_p08, j);
    }else{
      ModelSetLocalStart(addr,val);
    }
    return;
  }
}

void pub_value(String addr,unsigned int val){
  pub_value(addr,255,String(val));
}

void pub_value(String addr,String val){
  pub_value(addr,255,val);
}

void subscribe_value(String addr){   
  addr=addr.substring(1);
  if(addr=="")return;
  String type=addr.substring(0,1);  
    
  #ifdef MQTT_CLIENT
    if(type=="m"){
      mqtt_add_out(addr);
      return;
    }
  #endif

  if(type=="l"){
    return;
  }
}

void loopInitAddrArhive(BaseModule* model){
    if(!model)return;
    model->initAddrArhive();
    loopInitAddrArhive(model->next());
}

void startInitAddrArhive(){
  Dir dir = SPIFFS.openDir("/tmp/");
  while (dir.next()) {
    SPIFFS.remove(dir.fileName());
  }

  loopInitAddrArhive(_firstModel);

  dir = SPIFFS.openDir("/addr/");
  while (dir.next()) {
    SPIFFS.remove(dir.fileName());
  }

  Serial.println("Saved addr:");
  dir = SPIFFS.openDir("/tmp/");
  while (dir.next()) {
    String filename = dir.fileName();
    filename.replace("/tmp/","/addr/");
    SPIFFS.rename(dir.fileName(), filename);
    Serial.print("* ");
    Serial.println(filename);
  }
}

void addAddrArhive(String addr,bool onLoad, String value){
  String p = "/addr/";
  if(onLoad){
    if(SPIFFS.exists("/addr/"+addr)){
      SPIFFS.rename("/addr/"+addr, "/tmp/"+addr);
      return;
    }  
    p = "/tmp/";
  }
  if(!SPIFFS.exists(p+addr)){
    File file = SPIFFS.open(p+addr, "w");
    file.print(value);
    file.close();
  }
}

String getAddrArhive(String addr){
  if(!SPIFFS.exists("/addr/"+addr)){
    return "-";
  }
  String data="";
  File f = SPIFFS.open("/addr/"+addr, "r");
  while (f.available()){
    data += char(f.read());
  }
  f.close();
  return data;
}

float getAddrArhiveF(String addr){
  String v = getAddrArhive(addr);
  return StringToFloat(v);
}
