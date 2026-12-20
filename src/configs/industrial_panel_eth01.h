#define CONFIG_FILE "industrial_panel_eth01"

// Wireless-Tag WT32-ETH01 / LAN8720 RMII. Ethernet only, DHCP by default.
#define NETWORK_ETHERNET_ONLY
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 1
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER 16
#define ETH_PHY_ENABLE_PIN 16
#define ETH_CLK_MODE ETH_CLOCK_GPIO17_OUT
#define ETH_BEGIN_POWER -1
#define ETH_BEGIN_CLK_MODE ETH_CLOCK_GPIO17_OUT
#define NETWORK_PRIORITY_DEFAULT NETWORK_PRIORITY_ETH_ONLY

// Diagnostic one-shot: toggles GPIO16 visibly and samples GPIO0 for RMII
// REF_CLK activity before ETH.begin(). Enable while chasing a dead PHY.
// 2026-11-13 probe on this board: GPIO0 ones=993/1000, 8 transitions ->
// no 50 MHz REF_CLK; LAN8720 or its 25 MHz crystal is dead, needs rework.
// #define ETH_PHY_PROBE

#define WEB_VALUES_PAGE_CAPACITY 4096

// Shared automatic-direction RS485 bus.
#define RS485_SHARED_BUS
#define TAC11xx_SERIAL Serial2
#define TAC11xx_MAX_CNT 15
#define TAC11xx_BAUDRATE 9600
#define TAC11xx_RX_PIN 5
#define TAC11xx_TX_PIN 4
#define TAC11xx_READ_PERIOD 100
#define TAC11xx_SMART_KWS_SCAN
#define TAC11xx_SMART_TAC_SCAN
#define TAC11xx_REQUIRE_TOTAL_ACTIVE_ENERGY
#define TAC11xx_SMART_IDLE_ENERGY_PERIOD_MS 60000UL
#define TAC11xx_SMART_IDLE_POWER_RAW 0
#define TAC11xx_SHARED_PARAM_MASK ((1UL << 0) | (1UL << 5) | (1UL << 20))
#define TAC11xx_DEFAULT_SHARED_GROUPS {1, 1, 1, 0}
#define TAC11xx_SLOW_PARAM_MASK ((1UL << 0) | (1UL << 5))
#define TAC11xx_SLOW_PARAM_CYCLES 20UL
#define TAC11xx_AUX_PARAM_MASK ((1UL << 20) | (1UL << 21) | (1UL << 22))
#define TAC11xx_AUX_PARAM_CYCLES 60UL
#define TAC11xx_DEFAULT_ADDRS {001, 002, 003, 000}
#define TAC11xx_DEFAULT_TYPES {TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC}
// Bits: 0=V, 1=I, 2=P_active, 3=P_reactive, 14=Total_active_energy, 18=Relay.
// Addr 001 — generator output. Addr 002 — inverter output. Both TAC (no relay).
// Relay bit (18) is effective only when the address is configured as KWS-303L.
#define TAC11xx_DEFAULT_PARAM_MASKS {16399UL, 16399UL, 16389UL, 16384UL}
#define TAC11xx_DEFAULT_OUT_ADDR "mmy_home/panel/power/meters"

#define KWS306L_SERIAL Serial2
#define KWS306L_MAX_CNT 1
#define KWS306L_BAUDRATE 9600
#define KWS306L_RX_PIN 5
#define KWS306L_TX_PIN 4
#define KWS306L_READ_PERIOD 100
// #define KWS306L_SMART_SCAN  // disabled: skipped reads leave HA entities "unknown" when load is 0
#define KWS306L_REQUIRE_TOTAL_ACTIVE_ENERGY
#define KWS306L_IDLE_ENERGY_PERIOD_MS 60000UL
#define KWS306L_IDLE_POWER_RAW 0
#define KWS306L_SLOW_PARAM_MASK ((1ULL << 0) | (1ULL << 1) | (1ULL << 2) | (1ULL << 22))
#define KWS306L_SLOW_PARAM_CYCLES 20UL
#define KWS306L_AUX_PARAM_MASK ((1ULL << 27) | (1ULL << 28) | (1ULL << 29))
#define KWS306L_AUX_PARAM_CYCLES 60UL
#define KWS306L_DEFAULT_ADDRS {004}
// Bits per KWS306L_data_params[] — per-phase + totals + relay:
//   0..2  V A/B/C          3..5  I A/B/C
//   6 P_act_total          7..9  P_act A/B/C
//   10 P_react_total       11..13 P_react A/B/C
//   23 E_total             24..26 E A/B/C
//   30 Relay_status
#define KWS306L_DEFAULT_PARAM_MASKS {1199587327ULL}
#define KWS306L_DEFAULT_OUT_ADDR "mmy_home/panel/power/kws306l"

// ADS1115 and pressure conversion through ReSender.
#define I2C_SDA_PIN 33
#define I2C_SCL_PIN 32
#define ADS1115_ADDR {0x48}
#define ADS1115_NAME {"Pressure 4-20 mA"}
#define ADS1115_MODE {1}
#define ADS1115_SPIKE_CHANNEL 2
#define ADS1115_SPIKE_THRESHOLD_MV 250
#define RESENDER {"Panel recalc"}
#define RESENDER_DEFAULT_CONFIG R"json([{"type":3,"addr":"lads1115-48.3","param":{"addr_out":"lpanel.pressure","in_min":0.5,"in_max":4.5,"out_min":0,"out_max":12.2366,"publish_value":1,"unit":"atm"}},{"type":14,"addr":"lpanel.geiger.rate_sample","param":{"addr_out":"lpanel.geiger.radiation","depth":12,"trim_lo":4,"trim_hi":4,"publish_value":1,"unit":"µSv/h"}}])json"
// AIN2: 100 psi = 6.8046 atm; входные напряжения калибруются в Panel recalc.
#define RESENDER_DEFAULT_EXTRA_RULE R"json({"type":3,"addr":"lads1115-48.2","param":{"addr_out":"lpanel.pressure_ch2","in_min":0.5,"in_max":4.5,"out_min":0,"out_max":6.8046,"publish_value":1,"unit":"atm"}})json"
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
#define COUNTER_MIN_PULSE_INTERVAL_US {0UL, 0UL, 500UL}
#define COUNTER_NAME {"House water input", "Hygienic shower", "Geiger"}
#define COUNTER_INTERVAL {10, 10, 5}
// House water input: 1235 pulses = 6 L, therefore 205.83333 pulses/L.
#define COUNTER_DIVISION {205.83333f, 1.0f, 1.0f}
#define COUNTER_RATE_DIVISION {205.83333f, 1.0f, 175.0f}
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
