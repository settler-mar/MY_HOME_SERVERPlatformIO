#if defined(NETWORK_ETHERNET_ONLY) && !defined(ETHERNET_ONLY)
#define ETHERNET_ONLY
#endif

#ifdef ESP32
#define ANALOG_RESOLUTION 12
#define ANALOG_MAX 4095

#ifndef USE_SDK_HAL_LOCKS
#define CONFIG_DISABLE_HAL_LOCKS 1
#endif
#define TWO_CORE
#ifndef ETHERNET_ONLY
#include <esp_wifi.h>
#endif
#include <WiFi.h>
#include <WiFiClient.h>
#include <HTTPClient.h>
#ifdef ETHERNET_ONLY
#include <ETH.h>
#include <esp_mac.h>  // IDF 5 (Core 3) moved esp_read_mac / ESP_MAC_ETH here.

String getEthernetMacAddress()
{
  uint8_t mac[6];
  char value[18];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(value, sizeof(value), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return String(value);
}
#endif
#include <Wire.h> //для сканера
#include <dummy.h>

#ifndef SDA
#define SDA 21
#define SCL 22
#endif

#ifndef ETHERNET_ONLY
#define WiFiMode WiFiMode_t
#endif

// #ifndef uint64
// #define uint64 uint64_t
// #endif

#ifndef ETHERNET_ONLY
#define set_wifi_power esp_wifi_set_max_tx_power
#endif

String getChipId() {
  uint32_t chipId = 0;
  for (int i = 0; i < 17; i = i + 8) {
    chipId |= ((ESP.getEfuseMac() >> (40 - i)) & 0xff) << i;
  }return (String)chipId;
}

#define getFlashSize() ESP.getFlashChipSize()
#define getChipRevision() ESP.getChipRevision()
#define getHeap (String) ESP.getFreeHeap() + "/" + (String)ESP.getHeapSize()
//#define ESP.getFlashChipRealSize() ESP.getFlashChipRealSize()

  // Use LittleFS
  // The library will be depreciated after being merged to future major Arduino esp32 core release 2.x
  // At that time, just remove this library inclusion
  // #include <LITTLEFS.h>              // https://github.com/lorol/LITTLEFS
  #include "FS.h"
  #include "LittleFS.h"  //https://randomnerdtutorials.com/esp8266-nodemcu-vs-code-platformio-littlefs/


  FS* filesystem =      &LittleFS;
  #define FileFS        LittleFS
  #define FS_Name       "LittleFS"

// #include <SPIFFS.h>
// FS* filesystem = &SPIFFS;
// #define FileFS SPIFFS
// #define FS_Name "SPIFFS"

#define while_dir_()         \
  file = dir.openNextFile(); \
  while (file)
#define while_dir() File while_dir_()
#define getEntry
#define entry file
#define isDir(entry) entry.isDirectory()
#define dir_name entry.name
#define dir_size entry.size()
#define dir_open_file File f = FileFS.open("/config" + (String)dir.name())

#ifndef ETHERNET_ONLY
#define ENC_TYPE_NONE WIFI_AUTH_OPEN
#define ENC_TYPE_WEP WIFI_AUTH_WEP
#define ENC_TYPE_TKIP (WIFI_AUTH_WPA_PSK or WIFI_AUTH_WPA_WPA2_PSK)
#define ENC_TYPE_CCMP (WIFI_AUTH_WPA2_PSK or WIFI_AUTH_WPA2_ENTERPRISE)
#endif

#define ISR_PREFIX ICACHE_RAM_ATTR

#define ETS_GPIO_INTR_DISABLE() \
  {                             \
  }
#define ETS_GPIO_INTR_ENABLE() \
  {                            \
  }

#ifdef ETHERNET_ONLY
#define set_host(host) ETH.setHostname(StringToChar(host))
#else
#define set_host(host) WiFi.setHostname(StringToChar(host))
#endif

#define wdtFeed() \
  {               \
  }
#else
#define ANALOG_RESOLUTION 10
#define ANALOG_MAX 1023
#include <ESP8266WiFi.h>
#include <Wire.h> //для сканера

//#include <WiFiClient.h>
#include <ESP8266mDNS.h>
#include <ESP8266HTTPClient.h>

String getChipId() {
  return (String)(ESP.getChipId());
}
#define getFlashSize() (String) ESP.getFlashChipRealSize()
#define getChipRevision() "ESP8266"
#define getHeap (String) ESP.getFreeHeap()
//#define ESP.getFlashChipRealSize() ESP.getFlashChipRealSize()

#define set_wifi_power system_phy_set_max_tpw

#include "LittleFS.h"
#define FS_Name "LittleFS"
#define FileFS LittleFS
//#define openDir(path) Dir dir = FileFS.openDir(path)
#define while_dir_() while (dir.next())
#define while_dir() while_dir_()
#define getEntry
#define entry dir
#define isDir(entry) entry.isDirectory()
#define dir_size entry.fileSize()
#define dir_name dir.fileName
#define dir_open_file File f = dir.openFile("r");

#define ISR_PREFIX ICACHE_RAM_ATTR

#define set_host WiFi.hostname

#define wdtFeed() ESP.wdtFeed();
#endif
