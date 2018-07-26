#include <Arduino.h>
#include <FS.h>


#include <ArduinoJson.h>          //https://github.com/bblanchon/ArduinoJson
#include <SPI.h>
#include <Wire.h> //для сканера

#include <ESP8266WiFi.h>
#include <WiFiClient.h>
#include <ESP8266mDNS.h>
#include <ESP8266HTTPClient.h>
#include <WebSocketsServer.h>


//#include <ESP8266WebServerSecure.h>
//#include <SoftwareSerial.h>
//#include <Wire.h>

#include "../config.h"

#include "base/base_module_pre.h"
#include "base/global.h"
#include "base/convert.h"
#include "base/config.h"
#include "base/helpers.h"
#include "base/debuger.h"

#ifdef MQTT_CLIENT
  #include <MQTTClient.h>
  #include "base/mqtt_client.h"
#endif

#ifdef ESP_auth_def
  #include "base/auth_pre.h"
#endif

void handle_wifi_scan();
#include "base/web_server.h"
#include "base/net_helper.h"

#ifdef ESP_auth_def
  #include "base/auth.h"
#endif

#include "base/config_f.h"
#include "base/local_tasks.h"

#include "base/base_module.h"
//#include "module/test.h"

#ifdef ANALOG
    #include "module/analog.h"
#endif

#ifdef BME_280
  #include <Adafruit_BME280.h>
  #include "module/bme280.h"
#endif

#ifdef BMP_180
  #include "Adafruit_BMP085.h"
  #include "module/bmp180.h"
#endif

#ifdef DHT_PIN
  #include <DHT.h>
  #include <DHT_U.h>
  #include "module/dht.h"
#endif

#ifdef ONE_WIRE_PORT
  #include <OneWire.h>
  #include "base/ow_module_pre.h"

  #include "module/one-wire/ds18b20.h"
  #include "module/one-wire/ds2408.h"
  #include "module/one-wire/ds2450.h"
  
  #include "module/one-wire.h"
  #include "base/ow_module.h"
#endif

#ifdef MCP23017
  #include "Adafruit_MCP23017.h"
  #include "module/mcp23017.h"
#endif 

void initModel(){

  #ifdef ANALOG
  {
    //#error "SERVO_DEACTIVATION_DELAY is deprecated. Use SERVO_DELAY instead."
    constexpr uint8_t ANALOG_PINS[] = ANALOG;
    #ifdef ANALOG_NAME
      const String ANALOG_NAME_[] = ANALOG_NAME;
    #endif

    int cnt=COUNT(ANALOG_PINS);
    for(int i=0;i<cnt;i++){
      #ifdef ANALOG_NAME
        addModel(new AnalogModel(ANALOG_PINS[i],ANALOG_NAME_[i]));
      #else
        addModel(new AnalogModel(ANALOG_PINS[i]));
      #endif
    }
  }
  #endif

  #ifdef BME_280
  {
    constexpr uint8_t BME_ADDR[] = BME_280;
    #ifdef BME_280_NAME
      const String BME_280_NAME_[] = BME_280_NAME;
    #endif

    int cnt=COUNT(BME_ADDR);
    for(int i=0;i<cnt;i++){
      #ifdef BME_280_NAME
        if(BME_ADDR[i]==0){
          addModel(new Bme280Model(BME_280_NAME_[i]));
        }else{
          addModel(new Bme280Model(BME_ADDR[i],BME_280_NAME_[i]));
        }
      #else
        if(BME_ADDR[i]==0){
          addModel(new Bme280Model();
        }else{
          addModel(new Bme280Model(BME_ADDR[i]));
        }
      #endif
    }
  }
  #endif

  #ifdef BMP_180
  {
    constexpr uint8_t BME_ADDR[] = BMP_180;
    #ifdef BMP_180_NAME
      const String BMP_180_NAME_[] = BMP_180_NAME;
    #endif

    int cnt=COUNT(BME_ADDR);
    for(int i=0;i<cnt;i++){
      #ifdef BMP_180_NAME
        if(BME_ADDR[i]==0){
          addModel(new Bmp180Model(BMP_180_NAME_[i]));
        }else{
          addModel(new Bmp180Model(BME_ADDR[i],BMP_180_NAME_[i]));
        }
      #else
        if(BME_ADDR[i]==0){
          addModel(new Bmp180Model();
        }else{
          addModel(new Bmp180Model(BME_ADDR[i]));
        }
      #endif
    }
  }
  #endif

  #ifdef DHT_PIN
  {
    constexpr uint8_t DHT_PIN_[] = DHT_PIN;
    constexpr uint8_t DHT_TYPE_[] = DHT_TYPE;
    #ifdef DHT_NAME
      const String DHT_NAME_[] = DHT_NAME;
    #endif

    int cnt=COUNT(DHT_PIN_);
    for(int i=0;i<cnt;i++){
      #ifdef ANALOG_NAME
        addModel(new DHTModel(DHT_PIN_[i],DHT_TYPE_[i],DHT_NAME_[i]));
      #else
        addModel(new DHTModel(DHT_PIN_[i],DHT_TYPE_[i]));
      #endif
    }
  }
  #endif
  
  #ifdef ONE_WIRE_PORT
  {
    constexpr uint8_t OW_PINS[] = ONE_WIRE_PORT;
    #ifdef ONE_WIRE_NAME
      const String NAME_[] = ONE_WIRE_NAME;
    #endif

    int cnt=COUNT(OW_PINS);
    for(int i=0;i<cnt;i++){
      #ifdef ONE_WIRE_NAME
        addModel(new oneWireModel(OW_PINS[i],NAME_[i]));
      #else
        addModel(new oneWireModel(OW_PINS[i]));
      #endif
    }
  }
  #endif

  #ifdef MCP23017
  {
    constexpr uint8_t ADDR[] = MCP23017;
    #ifdef MCP23017_NAME
      const String NAME_[] = MCP23017_NAME;
    #endif

    int cnt=COUNT(ADDR);
    for(int i=0;i<cnt;i++){
      #ifdef MCP23017_NAME
        addModel(new MCP23017Model(ADDR[i],NAME_[i]));
      #else
        addModel(new MCP23017Model(ADDR[i]));
      #endif
    }
  }
  #endif 
    //addModel(new TestModel("1"));
  /*addModel(new TestModel("2"));
  addModel(new TestModel("3"));*/
  //addModel(new AnalogModel("1"));
}

void setup() {
  Serial.begin(UART_SPEAD);
  WiFi.mode(WIFI_OFF);
  delay(1000);

  to_debug();
  to_debug();

  to_debug(3,"firmware name", FR_NAME);
  to_debug(3,"firmware version", VERSION);
  to_debug(3,"Chip id", ESP.getChipId());
  to_debug(3,"Chip size" ,ESP.getFlashChipRealSize());
  to_debug(3,"Chip Speed", ESP.getFlashChipSpeed());

  to_debug();
  //listNetworks();

  to_debug(3,"Mounting FS...");
  if (!SPIFFS.begin()) {
    to_debug(3,"Failed to mount file system");
  }else{
    FSInfo fs_info;
    SPIFFS.info(fs_info);
    to_debug(3,"FS size total",formatBytes(fs_info.totalBytes));
    to_debug(3,"FS size used ",formatBytes(fs_info.usedBytes));
    to_debug(3,"FS max path length ",fs_info.maxPathLength);
  }

  if(!loadConfig()){
    defaultConfig();
    //saveConfig();
  };
  
  init_global();
  
  if(!debug_mode){
    initModel();
    #ifdef MQTT_CLIENT
        mqtt_init();
    #endif
  }
  
  server_init();

  if(debug_mode){

    return;
  }

  WiFi_STA_begin ( config.ssid, config.password);

  to_debug(3);
  to_debug(3,"webSocket init");
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);

  to_debug(3);
}


void loop() {
  //constexpr uint16_t servo_delay[] = SERVO_DELAY;
  if(!debug_mode){
    t_sec = millis() / (1000 / T_PERIOD);

    #ifdef MQTT_CLIENT
      mqtt.loop();
      mqtt_connect=mqtt.connected();

      if ((t_sec % T_PERIOD == 0) && !mqtt_connect) {
        mqtt_init();
      }else{
        if(mqtt_connect && subsribe==0){
          mqtt_subscribe();
        }
      }
    #endif

    if(t_sec!=last_sec){
      last_sec=t_sec;

      loopModel(_firstModel);

      if(start_init){
        start_init=start_init-1;
      }
    }

    webSocket.loop();
  }
  server.handleClient();
}