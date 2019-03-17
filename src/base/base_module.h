class BaseModule   // название класса
{
  public:
    virtual void loop(){}
    virtual void loopFast(){}
    virtual void menuItem(JsonVariant root);
    virtual bool config_http(String url);
    virtual void val(JsonVariant root);
    virtual void mqttIn(String,String,byte,String);
    virtual void addrIn(String,String,String,byte);

    BaseModule* next() { return _next;}
    void next(BaseModule* r) { _next = r; }
    
  private:
    BaseModule* _next = nullptr;
};

bool BaseModule::config_http(String url){
  return false;
}
void BaseModule::mqttIn(String mqtt,String mqtt08,byte index,String val){
    return;
}
void BaseModule::addrIn(String addr,String val,String addr08,byte j){
    return;
}
void BaseModule::val(JsonVariant root){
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

void navModel(BaseModule* model,JsonVariant root){
    if(!model)return;
    model->menuItem(root);
    navModel(model->next(),root);
}

bool httpModel(BaseModule* model,String url){
    if(!model)return false;

    if(model->config_http(url))return true;
    httpModel(model->next(),url);
}

void valModel(BaseModule* model,JsonVariant root){
    if(!model)return;

    model->val(root);
    valModel(model->next(),root);
}

void MQTTInModel(BaseModule* model,String mqtt,String mqtt08,byte index,String val_s){
    if(!model)return;

    model->mqttIn(mqtt,mqtt08,index,val_s);
    MQTTInModel(model->next(),mqtt,mqtt08,index,val_s);
}

void ModelSetLocal(BaseModule* model,String addr,String val_s,String addr08,byte j){
    if(!model)return;
    model->addrIn(addr,val_s,addr08,j);
    ModelSetLocal(model->next(),addr,val_s,addr08,j);
}

void pub_value(String addr,float val){
  //to_debug(3,"pub value:    "+addr,val);
  
  String type=addr.substring(0,1);    
  addr=addr.substring(1);
  if(addr=="")return;
  
  #ifdef MQTT_CLIENT
    if(type=="m"){
      mqtt_pub(addr,String(val));
      return;
    }
  #endif

  if(type=="l"){
    local_pub(addr,val); 
    return;
  }
}