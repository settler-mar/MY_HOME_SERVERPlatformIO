#ifdef ESP32
#ifdef ETH_PHY_TYPE
#include <ETH.h>
// Forward declaration
extern bool ethIsConnected;

// Universal client: use Ethernet if connected, otherwise WiFi
// Note: In ESP32, WiFiClient can work with both WiFi and Ethernet
WiFiClient& getNetworkClient() {
  static WiFiClient networkClient;
  return networkClient;
}
WiFiClient espClient_base;
#define espClient getNetworkClient()
#else
WiFiClient espClient;
#endif
#else
WiFiClient espClient;
#endif

int debug_lavel = 0;
int subsribe = 0;
boolean debug_mode = false;

#ifdef MQTT_CLIENT
//mqtt output
String mqtt_output[30];
byte mqtt_count = 0;
#endif

byte start_init = 3 * T_PERIOD; //Что б первые 3 секунды после запуска не отправлять в MQTT данных

void init_main_json() {
  File configFile = FileFS.open("/pages_base/main.json", "r");
  if (!configFile) {
    //Serial.println("err 1");
    return;
  }

  DynamicJsonDocument JSON(1024);
  DeserializationError error = deserializeJson(JSON, configFile);
  if (error) {
    to_debug(3, "Failed to parse main page", error.c_str());
    return;
  }

#ifndef MQTT_CLIENT
  removeItemByName(JSON["data"], "mqtt");
#endif

  configFile = FileFS.open("/pages/main.json", "w");
  if (!configFile) {
    //Serial.println("err w");
    return;
  }serializeJson(JSON, configFile);
}
void init_config_json() {
  File configFile = FileFS.open("/pages_base/config.json", "r");
  if (!configFile) {
    //Serial.println("err 1");
    return;
  }

  DynamicJsonDocument JSON(1024);
  DeserializationError error = deserializeJson(JSON, configFile);
  if (error) {
    to_debug(3, "Failed to parse config page", error.c_str());
    return;
  }

#ifndef NARODMON_CLIENT
  removeItemByName(JSON["data"], "nm_name");
#endif

  configFile = FileFS.open("/pages/config.json", "w");
  if (!configFile) {
    //Serial.println("err w");
    return;
  }serializeJson(JSON, configFile);
}

void init_global() {
  init_config_json();
  init_main_json();
}
