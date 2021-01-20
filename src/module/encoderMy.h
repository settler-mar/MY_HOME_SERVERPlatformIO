#include <Rotary.h>

class EncoderMY : public BaseModule { 
  public:  
    EncoderMY(const uint8_t [2],String name = "encoder");  
    void loopFast();
    void menuItem(JsonDocument& root);
    bool config_http(String url);
    void val(JsonDocument& root);
    String get_name(){return url;};

  private:
    void configJson();
    void loadData();

    Rotary enc = Rotary();

    String baseJson="/pages_base/encoder.json";
    String name;
    String url;

    String mqtt_left = "m/encoder/left";
    String mqtt_right = "m/encoder/right";

    byte prewVal = 255;
};

void EncoderMY::configJson(){
  File configFile = FileFS.open(baseJson, "r");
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

void EncoderMY::loadData(){
  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open ENCODER config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
    to_debug(3,"parseObject() failed");
    return;
  }

  mqtt_right = root["mqtt_right"].as<String>();
  mqtt_left = root["mqtt_left"].as<String>();
}

EncoderMY::EncoderMY(const uint8_t pins[3],String name_){
  url="encoder-"+String(pins[0]);
  name=name_;

  enc.init(pins[0],pins[1]);
  enc.begin();

  configJson();
  
  loadData();
}

void EncoderMY::loopFast(){
  unsigned char result = enc.process();
  if (result) {
    pub_value(result == DIR_CW?mqtt_right:mqtt_left,String(prewVal));
    //to_debug(2,url,result == DIR_CW ? "Right" : "Left");
    ModelSetLocalStart(url+(result == DIR_CW ? ".right" : ".left"),String(prewVal));
    prewVal--;
    if(prewVal<200)prewVal=255;
  }
}

void EncoderMY::menuItem(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool EncoderMY::config_http(String url_){
  uint8_t i;

  if(url_!="/"+url) return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id")){
    mqtt_right = (String)server.arg("mqtt_right");
    mqtt_left = (String)server.arg("mqtt_left");

    root["mqtt_left"]=mqtt_left;
    root["mqtt_right"]=mqtt_right;

    //тут делаем запись в фаил
    File configFile = FileFS.open("/config/"+url+".json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing"); 
      return false;
    }else{
      serializeJson(root, configFile);
      configFile.close();
    }
  } 

  root["mqtt_left"]=mqtt_left;
  root["mqtt_right"]=mqtt_right;
  root["id"]="encoder";
  
  String out;
  serializeJson(root, out);
  server.send ( 200, "text/html", out );
  return true;
}

void EncoderMY::val(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray array2=data.createNestedArray("data");

  {
    JsonObject data = array2.createNestedObject();
    data["code"]=url+".left";
    data["type"]="out.flash";
    data["val"]=0; 
    data["mqtt"]=mqtt_left.substring(1);
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"]=url+".right";
    data["type"]="out.flash";
    data["val"]=0; 
    data["mqtt"]=mqtt_right.substring(1);
  }
}

void EncoderMY_Model_init()  {
  //addModel(new EncoderMY());

  constexpr uint8_t  CODE_[][2] = ENCODER;
  #ifdef ENCODER_NAME
    const String NAME_[] = ENCODER_NAME;
  #endif

  int cnt=COUNT(CODE_);
  for(int i=0;i<cnt;i++){
    #ifdef ENCODER_NAME
      addModel(new EncoderMY(CODE_[i],NAME_[i]));
    #else
      addModel(new EncoderMY(CODE_[i]));
    #endif
  }
}