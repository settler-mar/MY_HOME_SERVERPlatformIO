#define VERSION "3.4.6"
#define FR_NAME "MHOME"

 //период кратности для опроса датчиков (раз в секунду)
#ifndef T_PERIOD
    #define T_PERIOD 10
#endif

//Скорость uart
#ifndef UART_SPEAD
    #define UART_SPEAD 115200
#endif

#ifndef WIFI_MAX_TRY
  #define WIFI_MAX_TRY 60
#endif

#ifndef CONFIG_FILE
  #define CONFIG_FILE "base"
#endif

#ifndef CONF_H
#define CONF_H

struct Config_srtuct {
  String mac;
  String my_ip;
  String ssid;
  String rssi;
  String hostname;
  
  int temp_interval;
  #ifdef MQTT_CLIENT
    String mqtt_server;
    String mqtt_user;
    String mqtt_pass;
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
  String auth_ip ="";
#endif

struct Config_wifi {
  String ssid;
  String password;
} wifi_cfg[10];
byte wifi_cnt;

void main_config();

#endif

#ifndef PRESSURE_TYPE
  #define PRESSURE_TYPE 2
#endif

const String PRESSURE_TXT=(PRESSURE_TYPE==2?"mm.rt.st.":"Pa");

#ifdef ESP32

#else
  #ifndef PIN_WIRE_SDA
    #define PIN_WIRE_SDA (4)
    #define PIN_WIRE_SCL (5)
  #endif

  #ifndef LED_BUILTIN
    #define LED_BUILTIN 16
  #endif

  /*#ifndef D0
    #define D0    16
    #define D1    5
    #define D2    4
    #define D3    0
    #define D4    2
    #define D5    14
    #define D6    12
    #define D7    13
    #define D8    15
    #define D9    3
    #define D10   1
  #endif*/
#endif