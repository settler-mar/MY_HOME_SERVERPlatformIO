WiFiClient espClient;
ESP8266WiFiMulti wifiMulti;

int debug_lavel=0;
int subsribe=0;
boolean debug_mode = false;

byte last_sec, t_sec;

#ifdef MQTT_CLIENT
    //mqtt output
    String mqtt_output[30];
    byte mqtt_count = 0;
#endif

byte start_init=3*T_PERIOD; //Что б первые 3 секунды после запуска не отправлять в MQTT данных

void init_global(){
  File configFile = SPIFFS.open("/pages_base/main.json", "r");
  if (!configFile) {
      Serial.println("err 1");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonBuffer jsonBuffer;
  JsonObject& JSON = jsonBuffer.parseObject(buf.get());


  #ifndef MQTT_CLIENT
    removeItemByName(JSON["data"],"mqtt");
  #endif

  configFile = SPIFFS.open("/pages/main.json", "w");
  if (!configFile) {
      Serial.println("err w");
    return;
  }
  JSON.printTo(configFile);
}

void mqtt_add_out_mode(String txt){
    #ifdef MQTT_CLIENT
        if(txt.substring(0,1)=="m"){
            mqtt_add_out(txt.substring(1));
        }
    #endif
}