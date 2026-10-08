#define CONFIG_FILE "industrial_panel_eth01"

// Wireless-Tag WT32-ETH01 / LAN8720 RMII. Ethernet only, DHCP by default.
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 1
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER 16
#define ETH_CLK_MODE ETH_CLOCK_GPIO0_IN
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH_ONLY

#define MQTT_CLIENT
#define MQTT_BUFFER_SIZE 1024
#define HA_DISCOVERY
#define HA_DISCOVERY_MAX_ENTITIES 224

// Shared automatic-direction RS485 bus.
#define RS485_SHARED_BUS
#define TAC11xx_SERIAL Serial2
#define TAC11xx_MAX_CNT 15
#define TAC11xx_BAUDRATE 9600
#define TAC11xx_RX_PIN 17
#define TAC11xx_TX_PIN 4
#define TAC11xx_READ_PERIOD 100
#define TAC11xx_SMART_KWS_SCAN
#define TAC11xx_SMART_TAC_SCAN
#define TAC11xx_REQUIRE_TOTAL_ACTIVE_ENERGY
#define TAC11xx_SMART_IDLE_ENERGY_PERIOD_MS 60000UL
#define TAC11xx_SMART_IDLE_POWER_RAW 0
#define TAC11xx_SHARED_PARAM_MASK ((1UL << 0) | (1UL << 5) | (1UL << 20))
#define TAC11xx_DEFAULT_SHARED_GROUPS {1, 1, 1, 1, 1}
#define TAC11xx_SLOW_PARAM_MASK ((1UL << 0) | (1UL << 5))
#define TAC11xx_SLOW_PARAM_CYCLES 20UL
#define TAC11xx_AUX_PARAM_MASK ((1UL << 20) | (1UL << 21) | (1UL << 22))
#define TAC11xx_AUX_PARAM_CYCLES 60UL
#define TAC11xx_DEFAULT_ADDRS {001, 002, 003, 004, 005}
#define TAC11xx_DEFAULT_TYPES {TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_KWS303L, TAC11XX_DEVICE_KWS303L}
#define TAC11xx_DEFAULT_PARAM_MASKS {16423UL, 16389UL, 16389UL, 278535UL, 278535UL}
#define TAC11xx_DEFAULT_OUT_ADDR "mmy_home/panel/power/meters"

#define KWS306L_SERIAL Serial2
#define KWS306L_MAX_CNT 1
#define KWS306L_BAUDRATE 9600
#define KWS306L_RX_PIN 17
#define KWS306L_TX_PIN 4
#define KWS306L_READ_PERIOD 100
#define KWS306L_SMART_SCAN
#define KWS306L_REQUIRE_TOTAL_ACTIVE_ENERGY
#define KWS306L_IDLE_ENERGY_PERIOD_MS 60000UL
#define KWS306L_IDLE_POWER_RAW 0
#define KWS306L_SLOW_PARAM_MASK ((1ULL << 0) | (1ULL << 1) | (1ULL << 2) | (1ULL << 22))
#define KWS306L_SLOW_PARAM_CYCLES 20UL
#define KWS306L_AUX_PARAM_MASK ((1ULL << 27) | (1ULL << 28) | (1ULL << 29))
#define KWS306L_AUX_PARAM_CYCLES 60UL
#define KWS306L_DEFAULT_ADDRS {99}
#define KWS306L_DEFAULT_PARAM_MASKS {8389504ULL}
#define KWS306L_DEFAULT_OUT_ADDR "mmy_home/panel/power/kws306l"

// ADS1115 and pressure conversion through the existing ReSender formula module.
#define I2C_SDA_PIN 33
#define I2C_SCL_PIN 32
#define ADS1115_ADDR {0x48}
#define ADS1115_NAME {"Pressure 4-20 mA"}
#define ADS1115_MODE {1}
#define RESENDER {"Panel recalc"}
#define RESENDER_DEFAULT_CONFIG R"json([{"type":6,"addr":"lads1115-48.0","param":{"addr_out":"lpanel.pressure_before","mode":0,"var_a":0,"var_b":0,"var_c":2.5775,"var_d":-1.70115}},{"type":6,"addr":"lads1115-48.1","param":{"addr_out":"lpanel.pressure_after","mode":0,"var_a":0,"var_b":0,"var_c":2.5775,"var_d":-1.70115}},{"type":1,"addr":"lpanel.pressure_before","param":{"addr_out":"mmy_home/panel/pressure/before_filter"}},{"type":1,"addr":"lpanel.pressure_after","param":{"addr_out":"mmy_home/panel/pressure/after_filter"}},{"type":10,"addr":"lpanel.pressure_after","param":{"addr_out":"mmy_home/panel/pressure/delta","input2":"lpanel.pressure_before","mode":0,"mode_v1":1,"mode_v2":0}},{"type":14,"addr":"lpanel.geiger.rate_sample","param":{"addr_out":"mmy_home/panel/geiger/radiation","depth":12,"trim_lo":4,"trim_hi":4}}])json"
// Transport-neutral: {state_topic, name, unit, device_class}. Picked up by
// the EntityRegistry; HA Discovery (and any future bridge) publishes it.
#define RESENDER_OUTPUTS { \
  {"pressure_before_filter", "my_home/panel/pressure/before_filter", "Pressure before filter",       "atm",   "pressure", "industrial_panel", "Industrial panel"}, \
  {"pressure_after_filter",  "my_home/panel/pressure/after_filter",  "Pressure after filter",        "atm",   "pressure", "industrial_panel", "Industrial panel"}, \
  {"pressure_delta",         "my_home/panel/pressure/delta",         "Filter differential pressure", "atm",   "pressure", "industrial_panel", "Industrial panel"}, \
  {"geiger_radiation",       "my_home/panel/geiger/radiation",       "Geiger radiation",             "µSv/h", "",         "counter_39",       "Geiger"}           \
}

// Pulse inputs from the current schematic: two water meters and Geiger counter.
// GPIO35/36/39 are input-only; the board provides external input conditioning.
#define COUNTER_PINS {35, 36, 39}
#define COUNTER_MODE {FALLING, FALLING, FALLING}
#define COUNTER_INPUT_MODE {INPUT, INPUT, INPUT}
#define COUNTER_NAME {"House water input", "Hygienic shower", "Geiger"}
#define COUNTER_INTERVAL {10, 10, 5}
#define COUNTER_DIVISION {1.0f, 1.0f, 1.0f}
#define COUNTER_RATE_DIVISION {1.0f, 1.0f, 175.0f}
// Geiger: emit per-sample rate (no counter-side averaging). A ReSender
// trim_mean filter picks it up at lpanel.geiger.rate_sample, keeps a window
// of 12 samples, drops the 4 lowest and 4 highest outliers, and publishes the
// averaged middle (4 samples over a 60 s window) to MQTT.
#define COUNTER_AVERAGE_SAMPLES {1, 1, 1}
#define COUNTER_ADDR_COUNTER {"mmy_home/panel/water/in_pulses", "mmy_home/panel/water/hygienic_shower_pulses", "mmy_home/panel/geiger/pulses"}
#define COUNTER_ADDR_RECALC {"mmy_home/panel/water/in_total", "mmy_home/panel/water/hygienic_shower_total", "mmy_home/panel/geiger/total_pulses"}
// Geiger goes to a local address so the trim_mean ReSender can filter it
// before it hits MQTT. See RESENDER_DEFAULT_CONFIG above.
#define COUNTER_ADDR_RATE {"mmy_home/panel/water/in_flow", "mmy_home/panel/water/hygienic_shower_flow", "lpanel.geiger.rate_sample"}
#define COUNTER_ADDR_RATE_RAW {"lpanel.water.in_ppm", "lpanel.water.hygienic_shower_ppm", "mmy_home/panel/geiger/cpm"}
#define COUNTER_TOTAL_UNIT {"L", "L", "pulses"}
#define COUNTER_RATE_UNIT {"L/min", "L/min", "µSv/h"}
#define COUNTER_RATE_RAW_UNIT {"pulses/min", "pulses/min", "CPM"}
#define COUNTER_HA_DEVICE_CLASS {"water", "water", ""}
