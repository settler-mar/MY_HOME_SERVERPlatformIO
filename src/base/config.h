#define VERSION "3.10.3-4"
#define FR_NAME "MHOME"

//период кратности для опроса датчиков (раз в секунду)
#ifndef T_PERIOD
#define T_PERIOD 10
#endif

//Скорость uart
#ifndef UART_SPEAD
#define UART_SPEAD 115200
#endif

#ifndef CONFIG_FILE
#define CONFIG_FILE "base"
#endif

#ifndef CONF_H
#define CONF_H

#ifdef MQTT_CLIENT
#include "signal_address.h"
#endif

// Network priority enumeration
enum NetworkPriority {
  NETWORK_PRIORITY_ALL = 0,      // WiFi and Ethernet together
  NETWORK_PRIORITY_WIFI = 1,     // Priority WiFi, fallback to Ethernet
  NETWORK_PRIORITY_ETH = 2,      // Priority Ethernet, fallback to WiFi
  NETWORK_PRIORITY_WIFI_ONLY = 3, // WiFi only, Ethernet disabled
  NETWORK_PRIORITY_ETH_ONLY = 4   // Ethernet only, WiFi disabled
};

// Network main state enumeration (for priority modes WIFI/ETH)
enum NetworkMainState {
  NETWORK_MAIN_NONE = 0,      // No network is active
  NETWORK_MAIN_WIFI = 1,      // WiFi is the main active network
  NETWORK_MAIN_ETH = 2        // Ethernet is the main active network
};

// Conversion functions for network priority (String <-> enum)
NetworkPriority stringToNetworkPriority(const String& s);
String networkPriorityToString(NetworkPriority p);

struct Config_srtuct {
  String mac;
  String my_ip;
  String ssid;
  String rssi;
  String hostname;

  int temp_interval;
  // Network priority (default: NETWORK_PRIORITY_ALL)
  NetworkPriority network_priority;
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // Main network state (for NETWORK_PRIORITY_WIFI and NETWORK_PRIORITY_ETH modes)
  // Indicates which network is currently active as primary
  NetworkMainState net_main_state;
#endif
#endif
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  // Ethernet timeout delays (in seconds)
  int eth_timeout_no_cable;  // Timeout when no cable detected (link down)
  int eth_timeout_no_ip;     // Timeout when cable connected but no IP (link up but no connection)
  // Ethernet IP configuration
  bool eth_use_dhcp;         // Use DHCP (true) or static IP (false)
  IPAddress eth_ip;          // Static IP address (0.0.0.0 means use DHCP)
  IPAddress eth_gateway;     // Gateway IP
  IPAddress eth_subnet;      // Subnet mask
  IPAddress eth_dns;         // DNS server IP
#endif
#endif

#ifdef MQTT_CLIENT
  bool mqtt_enabled = true;
  uint32_t mqtt_revision = 0;
  String mqtt_server;
  String mqtt_user;
  String mqtt_pass;
  SignalAddress mqtt_topic_on_connect;
#endif
  String name;
  String update_dir;
  String update_file;

#ifdef ESP_auth_def
  char* www_login;
  char* www_password;
#endif
} config;

#ifdef ESP_auth_def
String auth_ip = "";
#endif

void main_config();

#endif

#ifndef PRESSURE_TYPE
#define PRESSURE_TYPE 2
#endif

#ifndef PRESSURE_TXT_DEFINED
#define PRESSURE_TXT_DEFINED
const String PRESSURE_TXT = (PRESSURE_TYPE == 2 ? "mm.rt.st." : "Pa");
#endif

#ifdef ESP32

#else
#ifndef PIN_WIRE_SDA
#define PIN_WIRE_SDA (4)
#define PIN_WIRE_SCL (5)
#endif

#ifndef LED_BUILTIN
#define LED_BUILTIN 16
#endif
#endif
