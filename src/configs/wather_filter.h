#define CONFIG_FILE  "wather_filter"

// Use the same HardwareSerial and Wire layouts as the Arduino core under LTO.
#define USE_SDK_HAL_LOCKS
// Use OTA by IP to fit the installed 1.25 MiB slot.
#include <sdkconfig.h>
#undef CONFIG_MDNS_MAX_INTERFACES
#define DISABLE_SSDP

#define UN_drebizg 4

#undef MQTT_CLIENT
#undef HA_DISCOVERY
#undef TIME_C
#undef CRONE_NAME
#undef LOGS

#define WIFI_STATUS_LED 5
#define NTC_INVALID_TEMPERATURE 19.0f
#undef SYSTEM_SUPERVISOR_DISABLED

// Аналоговые входы
#define ANALOG_PINS  { A6, A5, A7}
#define ANALOG_NAME {"T", "TDS in", "TDS out"}

// Four additional ADC inputs. Keep the existing analog inputs.
#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 22
#define ADS1115_ADDR {0x48}
#define ADS1115_NAME {"ADC"}
#define ADS1115_MODE {1}
#define ADS1115_DEFAULT_ADDRESS ""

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
#ifndef WATHER_FILTER_FULL_RESENDER
#define RESENDER_DISABLE_SWITCH_RULES
#define RESENDER_DISABLE_CALC_RULES
#define RESENDER_DISABLE_ADVANCED_RULES
#endif
#define WATHER_FILTER_SIGNAL_MIGRATION
#define RESENDER_DEFAULT_CONFIG R"json([{"type":11,"addr":[-701,470319106],"param":{"vcc":3.3,"val_a":2.108508173,"val_b":0.7979204727,"val_c":6.535076315,"r_bals":4300,"connect":1,"addr_out":""}},{"type":12,"addr":[-701,470302722],"param":{"temp_addr":[-701,2415922001],"addr_out":[-701,2415938641]}},{"type":14,"addr":[-701,2415938641],"param":{"addr_out":[-701,2415955537],"depth":10,"trim_lo":2,"trim_hi":4}},{"type":12,"addr":[-701,470335490],"param":{"temp_addr":[-701,2415922001],"addr_out":[-701,2415971409]}},{"type":14,"addr":[-701,2415971409],"param":{"addr_out":[-701,2415988305],"depth":10,"trim_lo":2,"trim_hi":4}},{"type":10,"addr":[-701,2416019468],"param":{"mode":1,"mode_v1":1,"mode_v2":2,"input2":[-701,2416019212],"out_left":"","out_right":"","addr_out":[-701,2416006481]}},{"type":9,"addr":[-701,604274770],"param":{"interval":100,"interval_type":0,"mehod":0,"mehod_fix_value":"255","mode":0,"values":[[-701,2416006481],[-701,604356690],[-701,604274770],[-701,2416006225],[-701,2415955537],[-701,2415988305],[-701,2415922001],[-701,604356690],[-701,604274770]],"values_out":[[-701,2416017420],[-701,2416017676],[-701,2416017932],[-701,2416018188],[-701,2416018444],[-701,2416018700],[-701,2416018956],[-701,2416019212],[-701,2416019468]],"values_method":[1,1,1,1,1,1,1,2,2],"values_method_fix_value":[0,0,0,0,0,0,0,0,0],"values_mode":[0,0,0,0,0,0,0,0,0],"addr_out":""}},{"type":1,"addr":[-701,2415922001],"param":{"addr_out":[-702,24,2198601756,281249681,2385585062,1155942532,17895216,1259410707]}},{"type":1,"addr":[-701,2415955537],"param":{"addr_out":[-702,21,2198601751,281249681,2385585062,887507076,13772360,5]}},{"type":1,"addr":[-701,2415988305],"param":{"addr_out":[-702,21,2198601752,281249681,2385585062,887507076,1296279112,189]}}])json"
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
#define RESENDER_OUTPUTS { \
  {"temperature", "my_home/osmosis/temperature", "Osmosis water temperature", "°C", "temperature", "osmosis", "Osmosis"}, \
  {"tds_in",      "my_home/osmosis/tds/in",      "Osmosis TDS input",         "ppm", "",            "osmosis", "Osmosis"}, \
  {"tds_out",     "my_home/osmosis/tds/out",     "Osmosis TDS output",        "ppm", "",            "osmosis", "Osmosis"}  \
}
#endif
