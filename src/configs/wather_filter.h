#define CONFIG_FILE  "wather_filter"

// Use the same HardwareSerial and Wire layouts as the Arduino core under LTO.
#define USE_SDK_HAL_LOCKS
// Use OTA by IP to fit the installed 1.25 MiB slot.
#include <sdkconfig.h>
#undef CONFIG_MDNS_MAX_INTERFACES
#define DISABLE_SSDP

#define UN_drebizg 4

#define TIME_C 0

#define WIFI_STATUS_LED 5
 
// Планировщик
#define CRONE_NAME "CRONE"

#define MQTT_CLIENT
// HA Discovery payloads run 300–800 bytes; the default 128-byte MQTT buffer
// drops them silently and HA never sees the entities. 1024 covers the biggest
// osmos payload with headroom.
#define MQTT_BUFFER_SIZE 1024
#define MQTT_SERVER_DEFAULT "192.168.1.199"
#define HA_DISCOVERY
#define NTC_INVALID_TEMPERATURE 19.0f
#undef SYSTEM_SUPERVISOR_DISABLED

// Аналоговые входы
#define ANALOG_PINS  { A6, A5, A7}
#define ANALOG_NAME {"T", "TDS in", "TDS out"}

// Дискретные входы
#define DIDGI_PINS  { 4, 16} // 4 16

// счетчик импульсов
#define COUNTER_PINS {23,18} //5 18
#define COUNTER_MODE {CHANGE, CHANGE}
#define COUNTER_NAME {"in", "out"}
#define COUNTER_INTERVAL {10, 10}
#define COUNTER_DIVISION {1.0f, 1.0f}
#define COUNTER_RATE_DIVISION {1.0f, 1.0f}
#define COUNTER_MIN_PULSE_INTERVAL_US {100000UL, 100000UL}
#define COUNTER_ADDR_COUNTER {"mmy_home/osmosis/water/in_pulses", "mmy_home/osmosis/water/out_pulses"}
#define COUNTER_ADDR_RECALC {"mmy_home/osmosis/water/in_total", "mmy_home/osmosis/water/out_total"}
#define COUNTER_ADDR_RATE {"mmy_home/osmosis/water/in_flow", "mmy_home/osmosis/water/out_flow"}
#define COUNTER_ADDR_RATE_RAW {"mmy_home/osmosis/water/in_pulses_per_min", "mmy_home/osmosis/water/out_pulses_per_min"}
#define COUNTER_TOTAL_UNIT {"L", "L"}
#define COUNTER_RATE_UNIT {"L/min", "L/min"}
#define COUNTER_RATE_RAW_UNIT {"pulses/min", "pulses/min"}
#define COUNTER_HA_DEVICE_CLASS {"water", "water"}

//Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия + логика
#define RESENDER {"Resender"}
#define RESENDER_DEFAULT_CONFIG R"json([{"type":11,"addr":"lanalog-34","param":{"vcc":3.3,"val_a":2.108508173,"val_b":0.7979204727,"val_c":6.535076315,"r_bals":4300,"connect":1,"addr_out":""}},{"type":12,"addr":"lanalog-33","param":{"temp_addr":"lrewriter-0-11:id=0","addr_out":"ltds_in"}},{"type":14,"addr":"ltds_in","param":{"addr_out":"ltds_in_filtered","depth":10,"trim_lo":2,"trim_hi":4}},{"type":12,"addr":"lanalog-35","param":{"temp_addr":"lrewriter-0-11:id=0","addr_out":"ltds_out"}},{"type":14,"addr":"ltds_out","param":{"addr_out":"ltds_out_filtered","depth":10,"trim_lo":2,"trim_hi":4}},{"type":10,"addr":"lcounter-18.reacalc_dif","param":{"mode":1,"mode_v1":1,"mode_v2":2,"input2":"lcounter-23.reacalc_dif","out_left":"","out_right":"l","addr_out":"lcounter"}},{"type":9,"addr":"lcounter-18.reacalc","param":{"interval":100,"interval_type":0,"mehod":0,"mehod_fix_value":"255","mode":0,"values":["lcounter","lcounter-23.reacalc","lcounter-18.reacalc","lrewriter-0-10:id=3.right","ltds_in_filtered","ltds_out_filtered","lrewriter-0-11:id=0","lcounter-23.reacalc","lcounter-18.reacalc"],"values_out":["lcounter_k","lcounter_in","lcounter_out_dark","lcounter_out_clean","ltds__in","ltds__out","ltemp_in","lcounter-23.reacalc_dif","lcounter-18.reacalc_dif"],"values_method":[1,1,1,1,1,1,1,2,2],"values_method_fix_value":[0,0,0,0,0,0,0,0,0],"values_mode":[0,0,0,0,0,0,0,0,0],"addr_out":"l"}},{"type":1,"addr":"lrewriter-0-11:id=0","param":{"addr_out":"mmy_home/osmosis/temperature"}},{"type":1,"addr":"ltds_in_filtered","param":{"addr_out":"mmy_home/osmosis/tds/in"}},{"type":1,"addr":"ltds_out_filtered","param":{"addr_out":"mmy_home/osmosis/tds/out"}}])json"
#define RESENDER_OUTPUTS { \
  {"temperature", "my_home/osmosis/temperature", "Osmosis water temperature", "°C", "temperature", "osmosis", "Osmosis"}, \
  {"tds_in",      "my_home/osmosis/tds/in",      "Osmosis TDS input",         "ppm", "",            "osmosis", "Osmosis"}, \
  {"tds_out",     "my_home/osmosis/tds/out",     "Osmosis TDS output",        "ppm", "",            "osmosis", "Osmosis"}  \
}
