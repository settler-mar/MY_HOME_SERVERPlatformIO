class BaseModule   // название класса
{
  public:
    virtual void loop(){}
    virtual void loopFast(){}
    virtual void menuItem(JsonVariant root);
    virtual bool config_http(String url);
    virtual void val(JsonVariant root);
    virtual void mqttIn(String,String,byte,String);

    virtual void dataIn(String,String){};
    virtual void dataIn(String ,String ,String ,byte){}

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

void DataSet(BaseModule* model,String addr,String val_s,String addr08,byte j){
    if(!model)return;
    model->dataIn(addr, val_s, addr08, j);
    model->dataIn(addr, val_s);
    DataSet(model->next(), addr, val_s, addr08, j);
}

void pub_value(String addr,byte j,String val){
  String type=addr.substring(0,1); 
  addr=addr.substring(1);
  if(addr=="")return;

  #ifdef MQTT_CLIENT
    if(type=="m"){
      addr=addr+"/"+String(j);
      mqtt_pub(addr,val);
      return;
    }
  #endif

  if(type=="l"){
    String str_p08 = addr+"."+String(j);
    ModelSetLocalStart(addr,val,str_p08, j);
    return;
  }
}

void pub_value(String addr,String val){
  //to_debug(3,"pub value:    "+addr,val);
  
  String type=addr.substring(0,1);    
  addr=addr.substring(1);
  if(addr=="")return;
  
  #ifdef MQTT_CLIENT
    if(type=="m"){
      mqtt_pub(addr,val);
      return;
    }
  #endif

  if(type=="l"){
    ModelSetLocalStart(addr,val);
    return;
  }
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