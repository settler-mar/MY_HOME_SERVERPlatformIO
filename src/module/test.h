class MCP23017Model : public BaseModule { 
  public:  
    MCP23017Model(uint8_t,String name_="MCP23017Model");  
    void loop();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);

  private:
    void configJson();
    String baseJson="/pages_base/mcp23017.json";
    uint8_t addr;
    String name;
    String url;

    #ifdef MQTT_CLIENT
      String mqtt;
    #endif
};

void MCP23017Model::configJson(){

}

MCP23017Model::MCP23017Model(uint8_t addr,String name_){

}

bool MCP23017Model::config_http(String url_){
  if(url_!="/"+url) return false;


  return true;
}

void MCP23017Model::loop(){

}

void MCP23017Model::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

void MCP23017Model::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
  data["code"]=url;
  data["type"]="in.analog";
  data["val"]=0;
}