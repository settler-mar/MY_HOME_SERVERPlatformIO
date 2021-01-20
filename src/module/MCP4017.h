class MCP4017 : public BaseModule { 
  public:  
    MCP4017(String _name = "MCP4017");  
    void menuItem(JsonDocument& root);
    bool config_http(String url);
    void val(JsonDocument& root);
    void dataIn(String,String,String,byte);
    String get_name(){return url;};

  private:
    void configJson();
    void load();
    boolean save();
    void setValue();
  
    String url="mcp4017";
    String name;

    double value = 10.0;

    String addr_val = "m/mcp4017/val";
    double minV = 0.0;
    double maxV = 100.0;

    const byte ADDRESS = 0b0101111;
    const byte FULL_SCALE = 0x7F;
};

MCP4017::MCP4017(String _name){
  name = _name;

  configJson();
  load();
  setValue();
}

void MCP4017::configJson(){
  File configFile = FileFS.open("/pages_base/mcp4017.json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(1024);
  deserializeJson(JSON, buf.get());

  JSON["title"]=name;
  JSON["url"]="/"+url;

  addProtocolList(JSON);

  configFile = FileFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

void MCP4017::load(){
  File configFile = FileFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open WS-DIDGI config file for reding");
    return;
  }
  
  DynamicJsonDocument root(1024);

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
    to_debug(3,"WS didgi read cofig","parseObject() failed");
    return;
  }

  addr_val = root["addr_in"].as<String>();
  minV = StringToFloat(root["min"].as<String>());
  maxV = StringToFloat(root["max"].as<String>());
}

bool MCP4017::save(){
  DynamicJsonDocument root(1024);

  root["addr_in"] = addr_val;
  root["min"] = minV;
  root["max"] = maxV;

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

void MCP4017::menuItem(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool MCP4017::config_http(String url_){
  if(url_!="/"+url) return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("addr")){
    root["addr"] = server.arg("addr");
    root["min"] = StringToFloat(server.arg("min"));
    root["max"] = StringToFloat(server.arg("max"));
  }

  root["addr"] = addr_val;
  root["min"] = minV;
  root["max"] = maxV;
  root["val"] = value;
  //задаем параметры с хначениями в массив

  if (server.hasArg("addr")){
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

void MCP4017::val(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"]  = "/#"+url;
  data["code"]  = url;
  data["type"]  = "out.analog";
  data["min"]   = minV;
  data["max"]   = maxV;
  data["val"]   = value;
  data["mqtt"]  = addr_val;
}

void MCP4017::setValue(){
  if(value<minV)value=minV;
  if(value>maxV)value=maxV;
  byte v = FULL_SCALE*(value-minV)/(maxV-minV);

  Wire.beginTransmission(ADDRESS);
  Wire.write(v % FULL_SCALE);
  Wire.endTransmission();
}

void MCP4017::dataIn(String addr,String val,String addr08,byte j){
  if(addr == "l" + url or addr == addr_val){
    value  = StringToFloat(val);
    setValue();
    return;
  }    
}

void MCP4017_init() {
  #ifdef MCP4017_NAME
    addModel(new MCP4017(MCP4017_NAME));
  #else
    addModel(new MCP4017());
  #endif
}