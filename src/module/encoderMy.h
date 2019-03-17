#include <Rotary.h>

class EncoderMY : public BaseModule { 
  public:  
    EncoderMY(const uint8_t [2],String name = "encoder");  
    void loopFast();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);


  private:
    void configJson();
    void loadData();

    Rotary enc = Rotary();

    String baseJson="/pages_base/encoder.json";
    String name;
    String url;

    String mqtt_left = "m/encoder/left";
    String mqtt_right = "m/encoder/right";
};

void EncoderMY::configJson(){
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

  configFile = SPIFFS.open("/pages/"+url+".json", "w");
  if (!configFile) {
    to_debug(3,"Failed to open JSON file for writing");
    return;
  }
  JSON.printTo(configFile);
  return;
}

void EncoderMY::loadData(){
  DynamicJsonBuffer jsonBuffer;

  File configFile = SPIFFS.open("/config/"+url+".json", "r");
  if (!configFile) {
    to_debug(3,"Failed to open ENCODER config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  JsonObject& root = jsonBuffer.parseObject(line);
  if (!root.success()) {
    to_debug(3,"parseObject() failed");
    return;
  }

  mqtt_right = root["mqtt_right"].as<String>();;
  mqtt_left = root["mqtt_left"].as<String>();;
}

EncoderMY::EncoderMY(const uint8_t pins[3],String name_){
  url="encoder-"+String(pins[0]);
  name=name_;

  //enc =  Rotary(D4,D5);
  enc.init(pins[0],pins[1]);
  enc.begin();

  configJson();
  
  loadData();
}

void EncoderMY::loopFast(){
    unsigned char result = enc.process();
    if (result) {
        pub_value(result == DIR_CW?mqtt_right:mqtt_left,255);
        to_debug(2,url,result == DIR_CW ? "Right" : "Left");
        local_pub(url+(result == DIR_CW ? ".right" : ".left"),255);
    }
}

void EncoderMY::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool EncoderMY::config_http(String url_){
  uint8_t i;

  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){
    mqtt_right = (String)server.arg("mqtt_right_type")+(String)server.arg("mqtt_right");
    mqtt_left = (String)server.arg("mqtt_left_type")+(String)server.arg("mqtt_left");

    root["mqtt_left"]=mqtt_left;
    root["mqtt_right"]=mqtt_right;

    //тут делаем запись в фаил

    File configFile = SPIFFS.open("/config/"+url+".json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing"); 
      return false;
    }else{
      root.printTo(configFile);
      configFile.close();
    }
  } 

  root["mqtt_left_type"]=mqtt_left.substring(0,1);
  root["mqtt_left"]=mqtt_left.substring(1);
  root["mqtt_right_type"]=mqtt_right.substring(0,1);
  root["mqtt_right"]=mqtt_right.substring(1);
  root["id"]="encoder";
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void EncoderMY::val(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["href"]="/#"+url;
  data["title"]=name;
  JsonArray& array2=data.createNestedArray("data");

  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".left";
    data["type"]="out.flash";
    data["val"]=0; 
    data["mqtt"]=mqtt_left.substring(0,1)+': '+mqtt_left.substring(1);
  }
  {
    JsonObject& data = array2.createNestedObject();
    data["code"]=url+".right";
    data["type"]="out.flash";
    data["val"]=0; 
    data["mqtt"]=mqtt_right.substring(0,1)+': '+mqtt_right.substring(1);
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