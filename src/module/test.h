class EncoderMY : public BaseModule { 
  public:  
    EncoderMY();  
    void loop();
    void loopFast();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void addrIn(String,String,String,byte);
    #ifdef MQTT_CLIENT
      void mqttIn(String,String,byte,String);
    #endif

  private:
    String url
};

EncoderMY::EncoderMY(){

}

void EncoderMY::loopFast(){

}

void EncoderMY::menuItem(JsonVariant root){
    
}

bool EncoderMY::config_http(String url_){
  if(url_!="/"+url) return false;
  return false;
}

void EncoderMY::val(JsonVariant root){
}

void EncoderMY::addrIn(String a,String b,String c,byte d){
    
}

#ifdef MQTT_CLIENT
    void EncoderMY::mqttIn(String a,String b,byte c ,String d){

    }
#endif

void EncoderMY_Model_init()  {
  addModel(new EncoderMY());
}