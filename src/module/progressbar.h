#include <Adafruit_NeoPixel.h>

class Progressbar : public BaseModule { 
  public:  
    Progressbar(uint8_t p,String name_="Progress bar");  
    void loop();
    //void loopFast();
    void menuItem(JsonVariant root);
    bool config_http(String url);
    void val(JsonVariant root);
    void addrIn(String,String,String,byte);
    #ifdef MQTT_CLIENT
      void mqttIn(String,String,byte,String);
    #endif

  private:
    void configJson();
    void load();
    void init();

    void dataIn(String,String);
    void renderMode();

    Adafruit_NeoPixel *pixels;

    String baseJson="/pages_base/progressbar.json";
    uint8_t pin;
    String name;
    String url;

    byte led_cnt = 8;

    String mqtt_status = "m/modes/status";

    byte mode_cnt=0;
    byte mode_active=0;

    byte mode[10];
    String addr[10];
    float val_min[10];
    float val_max[10];
    long color_min[10];
    long color_max[10];
    long color_val[10];
    float val_mode[10];
    byte br = 7;
};

Progressbar::Progressbar(uint8_t p,String name_){
  name=name_;
  pin=p;
  url="progressbar-"+String(pin);

  //#ifdef MQTT_CLIENT
    
  //#endif

  configJson();
  load();

  ///pixels.setPin(pin);
  //pixels.begin();
  init();
}

void Progressbar::configJson(){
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
};

void Progressbar::load(){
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

  mqtt_status = root["mqtt_status"].as<String>();
  br = StringToInt(root["br"].as<String>());


  mode_cnt = root["addr"].size();
  for ( byte i = 0; i < mode_cnt; i++ ) {
    mode[i]=StringToInt(root["mode"][i].as<String>());
    addr[i]=root["addr"][i].as<String>();
    val_max[i]=StringToFloat(root["mode_max"][i].as<String>());
    val_min[i]=StringToFloat(root["mode_min"][i].as<String>());
    color_min[i]=StringToInt(root["color_min"][i].as<String>());
    color_max[i]=StringToInt(root["color_max"][i].as<String>());
    color_val[i]=StringToInt(root["color_val"][i].as<String>());
  }
};

void Progressbar::loop(){

}

void Progressbar::init(){
  pixels = new Adafruit_NeoPixel(led_cnt, pin, NEO_GRB + NEO_KHZ800);
  //pixels.updateLength(led_cnt);
  //pixels.updateType(NEO_GRB + NEO_KHZ800);
  //pixels.setPin(pin);
  pixels->begin();

  pixels->setBrightness(br);
  for(int j=0;j<led_cnt;j++){
    pixels->setPixelColor(j, pixels->Color(200,150,0));
  }
  pixels->show();
};

void Progressbar::menuItem(JsonVariant root){
  JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["url"]="/#"+url;
}

bool Progressbar::config_http(String url_){
  uint8_t i;

  if(url_!="/"+url) return false;

  DynamicJsonBuffer jsonBuffer;
  JsonObject& root = jsonBuffer.createObject();

  if (server.hasArg("id")){
    mode_cnt=0;

    mqtt_status = (String)server.arg("mqtt_status_type")+(String)server.arg("mqtt_status");
    br = StringToInt((String)server.arg("br"));
    pixels->setBrightness(br);
    pixels->show();

    byte cnt_mode=0;
    byte cnt_a=0;
    byte cnt_b=0;
    byte cnt_c1=0;
    byte cnt_c2=0;
    byte cnt_c3=0;
    String value_t;
    String name_t;
    for ( i = 0; i < server.args(); i++ ) {
      value_t = server.arg ( i );
      name_t = server.argName ( i );
      //to_debug(3,name_t,value_t);
      if(name_t=="mode_type" || name_t=="mode_type[]"){
        addr[mode_cnt] = value_t;
        mode_cnt++;
      }

      if(name_t=="mode_mode" || name_t=="mode_mode[]"){
        mode[cnt_mode] = StringToInt(value_t);
        cnt_mode++;
      }

      if(name_t=="mode_min" || name_t=="mode_min[]"){
        if(value_t.length()==0){
          val_min[cnt_a]=0;
        }else{
          val_min[cnt_a]=StringToFloat(value_t);
        }
        cnt_a++;
      }

      if(name_t=="mode_max" || name_t=="mode_max[]"){
        if(value_t.length()==0){
          val_max[cnt_b]=100;
        }else{
          val_max[cnt_b]=StringToFloat(value_t);
        }
        cnt_b++;
      }

      if(name_t=="mode_cmin" || name_t=="mode_cmin[]"){
        if(value_t.length()==0){
          color_min[cnt_c1]=-1;
        }else{
          color_min[cnt_c1]=StringHEXToInt(value_t);
        }
        cnt_c1++;
      }

      if(name_t=="mode_cmax" || name_t=="mode_cmax[]"){
        if(value_t.length()==0){
          color_max[cnt_c2]=-1;
        }else{
          color_max[cnt_c2]=StringHEXToInt(value_t);
        }
        cnt_c2++;
      }

      if(name_t=="mode_cval" || name_t=="mode_cval[]"){
        if(value_t.length()==0){
          color_val[cnt_c3]=-1;
        }else{
          color_val[cnt_c3]=StringHEXToInt(value_t);
        }
        cnt_c3++;
      }
    }

    mode_cnt=0;
    for ( i = 0; i < server.args(); i++ ) {
      if(server.argName ( i )=="mode" || server.argName ( i )=="mode[]"){
        addr[mode_cnt] = addr[mode_cnt]+(String)server.arg ( i );
        mode_cnt++;
      }
    }
  }

  root["mqtt_status"]=mqtt_status;
  root["br"]=br;

  JsonArray& mode_min = root.createNestedArray("mode_min");
  JsonArray& mode_max = root.createNestedArray("mode_max");
  JsonArray& mode_s = root.createNestedArray("mode");
  JsonArray& mode_a = root.createNestedArray("addr");
  JsonArray& color1 = root.createNestedArray("color_min");
  JsonArray& color2 = root.createNestedArray("color_max");
  JsonArray& color3 = root.createNestedArray("color_val");
  for ( i = 0; i < mode_cnt; i++ ) {
    mode_min.add(val_min[i]);
    mode_max.add(val_max[i]);
    mode_s.add(mode[i]);
    mode_a.add(addr[i]);
    color1.add(color_min[i]);
    color2.add(color_max[i]);
    color3.add(color_val[i]);
  }
  
  if (server.hasArg("id")){
    File configFile = SPIFFS.open("/config/"+url+".json", "w");
    if (!configFile) {
      to_debug(3,"Failed to open config file for writing"); 
      return false;
    }else{
      root.printTo(configFile);
      configFile.close();
    }

    if(mode_active>=mode_cnt){
      mode_active=0;
      renderMode();
    }
  }

  JsonArray& data = root.createNestedArray("mode");
  JsonArray& data_t = root.createNestedArray("mode_type");
  JsonArray& data_m = root.createNestedArray("mode_mode");
  JsonArray& mode_color1 = root.createNestedArray("mode_cmin");
  JsonArray& mode_color2 = root.createNestedArray("mode_cmax");
  JsonArray& mode_color3 = root.createNestedArray("mode_cval");
  for (int j=0;j<mode_cnt;j++){
    data.add(addr[j].substring(1));
    data_t.add(addr[j].substring(0,1));
    data_m.add(mode[j]);
    mode_color1.add(longToColorString(color_min[j]));
    mode_color2.add(longToColorString(color_max[j]));
    mode_color3.add(longToColorString(color_val[j]));
  }
  root["mqtt_status_type"]=mqtt_status.substring(0,1);
  root["mqtt_status"]=mqtt_status.substring(1);

  root["id"]="progressbar";
  
  String out;
  root.printTo(out);
  server.send ( 200, "text/html", out );
  return true;
}

void Progressbar::val(JsonVariant root){
}

void Progressbar::renderMode(){
  int index = 0;
  byte q = led_cnt;
  if(color_val[mode_active]!=-1){
    q--;
  }

  if(val_mode[mode_active]>val_max[mode_active]){
    index = q; 
  }else if(val_mode[mode_active]<val_min[mode_active]){
    index = 0;
  }else{
    float d = val_max[mode_active]-val_min[mode_active];
    float d2 = val_mode[mode_active]-val_min[mode_active];    

    d=q*(d2/d);
    index = round(d);
    if(index>q){
      index=q;
    }else if(index<0){
      index=0;
    }
  }

  //color_min[10];
  //color_max[10];
  //color_val[10];
  int j=0;
  for(;j<index;j++){
    if(color_min[mode_active]!=-1){
      pixels->setPixelColor(j, color_min[mode_active]);
    }else{
      pixels->setPixelColor(j, 0);
    }
  }

  if(color_val[mode_active]!=-1){
    pixels->setPixelColor(j, color_val[mode_active]);
    j++;
  }


  for(;j<led_cnt;j++){
    if(color_max[mode_active]!=-1){
      pixels->setPixelColor(j, color_max[mode_active]);
    }else{
      pixels->setPixelColor(j, 0);
    }
  }
  pixels->show();

  to_debug(3,"progress",index);
}

void Progressbar::dataIn(String mqtt_str,String val_s){
  for (int j=0;j<mode_cnt;j++){
    if(addr[j]==mqtt_str){
      float v = StringToInt(val_s);
      if(val_mode[j]!=v){
        val_mode[j]=v;
        if(j==mode_active){
          renderMode();
        }
      }
      //local_pub(url+".val."+String(j),val_mode[j]); 
    }
  }

  if(mqtt_status==mqtt_str){
    int v = StringToInt(val_s);
    if(mode_active!=v){
      mode_active=v;
      if(mode_active>=mode_cnt){
        mode_active=0;
      }
      renderMode();
    }
  };
}

#ifdef MQTT_CLIENT
void Progressbar::mqttIn(String mqtt_str,String mqtt08,byte index,String val_s){
    mqtt_str="m"+mqtt_str;
    dataIn(mqtt_str,val_s);
}
#endif

void Progressbar::addrIn(String addr,String val,String addr08,byte j){
    addr="l"+addr;
    dataIn(addr,val);
}

void Progressbar_Model_init()  {
  constexpr uint8_t  PINS_[] = PROGRESS_BAR;
  #ifdef PROGRESS_BAR_NAME
    const String NAME_[] = PROGRESS_BAR_NAME;
  #endif

  int cnt=COUNT(PINS_);
  for(int i=0;i<cnt;i++){
    #ifdef PROGRESS_BAR_NAME
      addModel(new Progressbar(PINS_[i],NAME_[i]));
    #else
      addModel(new Progressbar(PINS_[i]));
    #endif
  }
}