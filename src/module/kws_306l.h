
/**
 * kws_306l module.  KWS-306L AC multi-meter over RS485/Modbus.
 *
 * Dependencies: HA_DISCOVERY, KWS306L_BAUDRATE, KWS306L_DEFAULT_ADDRS, KWS306L_DEFAULT_OUT_ADDR, KWS306L_DEFAULT_PARAM_MASKS, KWS306L_READ_PERIOD, KWS306L_RX_PIN, KWS306L_TX_PIN, MQTT_CLIENT, RS485_SHARED_BUS
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "my_485/meter_form.h"
#ifdef LOCAL_ADDRESS_ID
#include "my_485/meter_slots.h"
#endif
#ifdef RS485_SHARED_BUS
#include "base/rs485_shared.h"
#endif
#ifdef ENABLE_ADAPTIVE_METER_POLL
#include "my_485/retry_settings.h"
#endif

#ifndef KWS306L_BAUDRATE
#define KWS306L_BAUDRATE 9600
#endif
#ifndef KWS306L_RX_PIN
#define KWS306L_RX_PIN 16
#endif
#ifndef KWS306L_TX_PIN
#define KWS306L_TX_PIN 17
#endif
#ifndef KWS306L_READ_PERIOD
#define KWS306L_READ_PERIOD 30
#endif

// KWS-306L 3-phase energy meter support (Modbus RTU)
// Register map based on official KWS-306L documentation

#define KWS306L_GET_INT 0x03
#define KWS306L_WRITE_SINGLE 0x06
#define KWS306L_WRITE_MULTIPLE 0x10

// Register addresses format: {start_hi, start_lo, count_hi, count_lo}
// count = number of 16-bit registers to read (1 or 2)
// For 2-register values: high word first, low word in next register

// Voltage (1 register, gain 100)
#define KWS306L_addr_voltage_A {0x00, 0x0E, 0x00, 0x01}  // 14
#define KWS306L_addr_voltage_B {0x00, 0x0F, 0x00, 0x01}  // 15
#define KWS306L_addr_voltage_C {0x00, 0x10, 0x00, 0x01}  // 16

// Current (2 registers, gain 1000)
#define KWS306L_addr_current_A {0x00, 0x11, 0x00, 0x02}  // 17-18
#define KWS306L_addr_current_B {0x00, 0x13, 0x00, 0x02}  // 19-20
#define KWS306L_addr_current_C {0x00, 0x15, 0x00, 0x02}  // 21-22

// Active Power (2 registers, gain 10)
#define KWS306L_addr_active_power_total {0x00, 0x17, 0x00, 0x02}  // 23-24
#define KWS306L_addr_active_power_A {0x00, 0x19, 0x00, 0x02}      // 25-26
#define KWS306L_addr_active_power_B {0x00, 0x1B, 0x00, 0x02}      // 27-28
#define KWS306L_addr_active_power_C {0x00, 0x1D, 0x00, 0x02}      // 29-30

// Reactive Power (2 registers, gain 10)
#define KWS306L_addr_reactive_power_total {0x00, 0x1F, 0x00, 0x02}  // 31-32
#define KWS306L_addr_reactive_power_A {0x00, 0x21, 0x00, 0x02}       // 33-34
#define KWS306L_addr_reactive_power_B {0x00, 0x23, 0x00, 0x02}       // 35-36
#define KWS306L_addr_reactive_power_C {0x00, 0x25, 0x00, 0x02}       // 37-38

// Apparent Power (2 registers, gain 10)
#define KWS306L_addr_apparent_power_total {0x00, 0x27, 0x00, 0x02}  // 39-40
#define KWS306L_addr_apparent_power_A {0x00, 0x29, 0x00, 0x02}      // 41-42
#define KWS306L_addr_apparent_power_B {0x00, 0x2B, 0x00, 0x02}      // 43-44
#define KWS306L_addr_apparent_power_C {0x00, 0x2D, 0x00, 0x02}      // 45-46

// Power Factor (1 register, gain 1000)
#define KWS306L_addr_power_factor_total {0x00, 0x2F, 0x00, 0x01}  // 47
#define KWS306L_addr_power_factor_A {0x00, 0x30, 0x00, 0x01}      // 48
#define KWS306L_addr_power_factor_B {0x00, 0x31, 0x00, 0x01}      // 49
#define KWS306L_addr_power_factor_C {0x00, 0x32, 0x00, 0x01}      // 50

// Frequency (1 register, gain 100)
#define KWS306L_addr_frequency {0x00, 0x33, 0x00, 0x01}  // 51

// Active Energy (2 registers, gain 100)
#define KWS306L_addr_energy_total {0x00, 0x34, 0x00, 0x02}  // 52-53
#define KWS306L_addr_energy_A {0x00, 0x36, 0x00, 0x02}      // 54-55
#define KWS306L_addr_energy_B {0x00, 0x38, 0x00, 0x02}       // 56-57
#define KWS306L_addr_energy_C {0x00, 0x3A, 0x00, 0x02}       // 58-59

// Temperature (1 register, gain 1)
#define KWS306L_addr_temperature {0x00, 0x3C, 0x00, 0x01}  // 60

// Runtime (1 register, gain 1, minutes)
#define KWS306L_addr_runtime {0x00, 0x3D, 0x00, 0x01}  // 61

// Alarm Status (1 register, gain 1, bit flags)
#define KWS306L_addr_alarm_status {0x00, 0x3E, 0x00, 0x01}  // 62

// Relay Status (1 register, gain 1, 0=OFF, 1=ON, RW)
#define KWS306L_addr_relay_status {0x00, 0x3F, 0x00, 0x01}  // 63

// RW - Configuration registers (Read/Write)
// Overvoltage (1 register, gain 10, max 290.0V, default 240.0V)
#define KWS306L_addr_overvoltage {0x00, 0x40, 0x00, 0x01}  // 64
// Undervoltage (1 register, gain 10, max 220.0V, default 120.0V)
#define KWS306L_addr_undervoltage {0x00, 0x41, 0x00, 0x01}  // 65
// Overcurrent (1 register, gain 100, max 99.00A, default 20.00A)
#define KWS306L_addr_overcurrent {0x00, 0x42, 0x00, 0x01}  // 66
// Overpower (1 register, gain 100, max 23.20kW, default 1.00kW)
#define KWS306L_addr_overpower {0x00, 0x43, 0x00, 0x01}  // 67
// Voltage imbalance (1 register, gain 10, max 290.0V, default 10.0V)
#define KWS306L_addr_voltage_imbalance {0x00, 0x44, 0x00, 0x01}  // 68
// Current imbalance (1 register, gain 10, max 99.0A, default 1.0A)
#define KWS306L_addr_current_imbalance {0x00, 0x45, 0x00, 0x01}  // 69
// Countdown (1 register, gain 1, minutes, max 59999)
#define KWS306L_addr_countdown {0x00, 0x46, 0x00, 0x01}  // 70
// Screensaver (1 register, gain 1, minutes, max 59)
#define KWS306L_addr_screensaver {0x00, 0x47, 0x00, 0x01}  // 71
// Over temperature (1 register, gain 1, °C, max 150)
#define KWS306L_addr_over_temperature {0x00, 0x48, 0x00, 0x01}  // 72
// Over electricity (2 registers, gain 1, kWh, max 9999999)
#define KWS306L_addr_over_electricity {0x00, 0x49, 0x00, 0x02}  // 73-74

// W - Write-only command registers
// Clear electricity usage (1 register, write 0x5AA5)
#define KWS306L_addr_clear_energy {0x00, 0x4B, 0x00, 0x01}  // 75
// Clear timer (1 register, write 0x5AA5)
#define KWS306L_addr_clear_timer {0x00, 0x4C, 0x00, 0x01}  // 76

// Parameter types
#define KWS306L_TYPE_R 0   // Read-only
#define KWS306L_TYPE_RW 1  // Read/Write
#define KWS306L_TYPE_W 2   // Write-only (command)

// Coefficients (koef) to convert raw Modbus value to engineering units
#define KWS306L_koef_voltage 0.01          // raw / 100
#define KWS306L_koef_current 0.001         // raw / 1000
#define KWS306L_koef_power 0.1              // raw / 10
#define KWS306L_koef_power_factor 0.001    // raw / 1000
#define KWS306L_koef_frequency 0.01         // raw / 100
#define KWS306L_koef_energy 0.01           // raw / 100
#define KWS306L_koef_temperature 1.0
#define KWS306L_koef_runtime 1.0
#define KWS306L_koef_alarm_status 1.0
#define KWS306L_koef_relay_status 1.0
#define KWS306L_koef_overvoltage 0.1      // raw / 10
#define KWS306L_koef_undervoltage 0.1      // raw / 10
#define KWS306L_koef_overcurrent 0.01      // raw / 100
#define KWS306L_koef_overpower 0.01       // raw / 100
#define KWS306L_koef_voltage_imbalance 0.1 // raw / 10
#define KWS306L_koef_current_imbalance 0.1 // raw / 10
#define KWS306L_koef_countdown 1.0
#define KWS306L_koef_screensaver 1.0
#define KWS306L_koef_over_temperature 1.0
#define KWS306L_koef_over_electricity 1.0

// Units
#define KWS306L_unit_voltage "V"
#define KWS306L_unit_current "A"
#define KWS306L_unit_power "W"
#define KWS306L_unit_power_factor ""
#define KWS306L_unit_frequency "Hz"
#define KWS306L_unit_energy "kWh"
#define KWS306L_unit_temperature "C"
#define KWS306L_unit_runtime "min"
#define KWS306L_unit_alarm_status ""
#define KWS306L_unit_relay_status ""
#define KWS306L_unit_overvoltage "V"
#define KWS306L_unit_undervoltage "V"
#define KWS306L_unit_overcurrent "A"
#define KWS306L_unit_overpower "kW"
#define KWS306L_unit_voltage_imbalance "V"
#define KWS306L_unit_current_imbalance "A"
#define KWS306L_unit_countdown "min"
#define KWS306L_unit_screensaver "min"
#define KWS306L_unit_over_temperature "C"
#define KWS306L_unit_over_electricity "kWh"

struct KWS306L_data_params_struct
{
  const char *name;
  byte addr[4];
  float koef;
  const char *unit;
  byte param_type;  // KWS306L_TYPE_R, KWS306L_TYPE_RW, or KWS306L_TYPE_W
};

// Parameter list: Total values first, then Phase A, B, C
KWS306L_data_params_struct KWS306L_data_params[] = {
    // Voltage (R)
    {"Voltage A", KWS306L_addr_voltage_A, KWS306L_koef_voltage, KWS306L_unit_voltage, KWS306L_TYPE_R},
    {"Voltage B", KWS306L_addr_voltage_B, KWS306L_koef_voltage, KWS306L_unit_voltage, KWS306L_TYPE_R},
    {"Voltage C", KWS306L_addr_voltage_C, KWS306L_koef_voltage, KWS306L_unit_voltage, KWS306L_TYPE_R},
    // Current (R)
    {"Current A", KWS306L_addr_current_A, KWS306L_koef_current, KWS306L_unit_current, KWS306L_TYPE_R},
    {"Current B", KWS306L_addr_current_B, KWS306L_koef_current, KWS306L_unit_current, KWS306L_TYPE_R},
    {"Current C", KWS306L_addr_current_C, KWS306L_koef_current, KWS306L_unit_current, KWS306L_TYPE_R},
    // Active Power (R)
    {"Active Power Total", KWS306L_addr_active_power_total, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Active Power A", KWS306L_addr_active_power_A, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Active Power B", KWS306L_addr_active_power_B, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Active Power C", KWS306L_addr_active_power_C, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    // Reactive Power (R)
    {"Reactive Power Total", KWS306L_addr_reactive_power_total, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Reactive Power A", KWS306L_addr_reactive_power_A, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Reactive Power B", KWS306L_addr_reactive_power_B, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Reactive Power C", KWS306L_addr_reactive_power_C, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    // Apparent Power (R)
    {"Apparent Power Total", KWS306L_addr_apparent_power_total, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Apparent Power A", KWS306L_addr_apparent_power_A, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Apparent Power B", KWS306L_addr_apparent_power_B, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    {"Apparent Power C", KWS306L_addr_apparent_power_C, KWS306L_koef_power, KWS306L_unit_power, KWS306L_TYPE_R},
    // Power Factor (R)
    {"Power Factor Total", KWS306L_addr_power_factor_total, KWS306L_koef_power_factor, KWS306L_unit_power_factor, KWS306L_TYPE_R},
    {"Power Factor A", KWS306L_addr_power_factor_A, KWS306L_koef_power_factor, KWS306L_unit_power_factor, KWS306L_TYPE_R},
    {"Power Factor B", KWS306L_addr_power_factor_B, KWS306L_koef_power_factor, KWS306L_unit_power_factor, KWS306L_TYPE_R},
    {"Power Factor C", KWS306L_addr_power_factor_C, KWS306L_koef_power_factor, KWS306L_unit_power_factor, KWS306L_TYPE_R},
    // Frequency (R)
    {"Frequency", KWS306L_addr_frequency, KWS306L_koef_frequency, KWS306L_unit_frequency, KWS306L_TYPE_R},
    // Energy (R)
    {"Energy Total", KWS306L_addr_energy_total, KWS306L_koef_energy, KWS306L_unit_energy, KWS306L_TYPE_R},
    {"Energy A", KWS306L_addr_energy_A, KWS306L_koef_energy, KWS306L_unit_energy, KWS306L_TYPE_R},
    {"Energy B", KWS306L_addr_energy_B, KWS306L_koef_energy, KWS306L_unit_energy, KWS306L_TYPE_R},
    {"Energy C", KWS306L_addr_energy_C, KWS306L_koef_energy, KWS306L_unit_energy, KWS306L_TYPE_R},
    // Temperature (R)
    {"Temperature", KWS306L_addr_temperature, KWS306L_koef_temperature, KWS306L_unit_temperature, KWS306L_TYPE_R},
    // Runtime (R)
    {"Runtime", KWS306L_addr_runtime, KWS306L_koef_runtime, KWS306L_unit_runtime, KWS306L_TYPE_R},
    // Alarm Status (R)
    {"Alarm Status", KWS306L_addr_alarm_status, KWS306L_koef_alarm_status, KWS306L_unit_alarm_status, KWS306L_TYPE_R},
    // Relay Status (RW)
    {"Relay Status", KWS306L_addr_relay_status, KWS306L_koef_relay_status, KWS306L_unit_relay_status, KWS306L_TYPE_RW},
    // RW - Configuration parameters
    {"Overvoltage Limit", KWS306L_addr_overvoltage, KWS306L_koef_overvoltage, KWS306L_unit_overvoltage, KWS306L_TYPE_RW},
    {"Undervoltage Limit", KWS306L_addr_undervoltage, KWS306L_koef_undervoltage, KWS306L_unit_undervoltage, KWS306L_TYPE_RW},
    {"Overcurrent Limit", KWS306L_addr_overcurrent, KWS306L_koef_overcurrent, KWS306L_unit_overcurrent, KWS306L_TYPE_RW},
    {"Overpower Limit", KWS306L_addr_overpower, KWS306L_koef_overpower, KWS306L_unit_overpower, KWS306L_TYPE_RW},
    {"Voltage Imbalance Limit", KWS306L_addr_voltage_imbalance, KWS306L_koef_voltage_imbalance, KWS306L_unit_voltage_imbalance, KWS306L_TYPE_RW},
    {"Current Imbalance Limit", KWS306L_addr_current_imbalance, KWS306L_koef_current_imbalance, KWS306L_unit_current_imbalance, KWS306L_TYPE_RW},
    {"Countdown", KWS306L_addr_countdown, KWS306L_koef_countdown, KWS306L_unit_countdown, KWS306L_TYPE_RW},
    {"Screensaver", KWS306L_addr_screensaver, KWS306L_koef_screensaver, KWS306L_unit_screensaver, KWS306L_TYPE_RW},
    {"Over Temperature Limit", KWS306L_addr_over_temperature, KWS306L_koef_over_temperature, KWS306L_unit_over_temperature, KWS306L_TYPE_RW},
    {"Over Electricity Limit", KWS306L_addr_over_electricity, KWS306L_koef_over_electricity, KWS306L_unit_over_electricity, KWS306L_TYPE_RW},
    // W - Write-only commands (buttons)
    {"Clear Energy", KWS306L_addr_clear_energy, 1.0, "", KWS306L_TYPE_W},
    {"Clear Timer", KWS306L_addr_clear_timer, 1.0, "", KWS306L_TYPE_W}};

#define KWS306L_PARAM_CNT (sizeof(KWS306L_data_params) / sizeof(KWS306L_data_params[0]))
// Must stay in sync with "Alarm Status" / "Relay Status" rows in KWS306L_data_params[]
#define KWS306L_IDX_ACTIVE_POWER_TOTAL 6U
#define KWS306L_IDX_FREQUENCY 22U
#define KWS306L_IDX_ENERGY_TOTAL 23U
#define KWS306L_IDX_TEMPERATURE 27U
#define KWS306L_IDX_RUNTIME 28U
#define KWS306L_IDX_ALARM_STATUS 29U
#define KWS306L_IDX_RELAY_STATUS 30U

#define KWS306L_PARAM_MODE_REALTIME 1
#define KWS306L_PARAM_MODE_LOCAL 2
#define KWS306L_PARAM_MODE_COMMAND 3
#define KWS306L_PARAM_MODE_20_CYCLES 4
#define KWS306L_PARAM_MODE_60_CYCLES 5

#ifndef KWS306L_SLOW_PARAM_CYCLES
#define KWS306L_SLOW_PARAM_CYCLES 1UL
#endif
#ifndef KWS306L_AUX_PARAM_CYCLES
#define KWS306L_AUX_PARAM_CYCLES 1UL
#endif

byte KWS306L_default_param_setting(bool enabled, byte param_index)
{
  if (!enabled)
    return 0;
#ifdef KWS306L_AUX_PARAM_MASK
  if ((KWS306L_AUX_PARAM_MASK & (1ULL << param_index)) != 0)
    return KWS306L_PARAM_MODE_60_CYCLES;
#endif
#ifdef KWS306L_SLOW_PARAM_MASK
  if ((KWS306L_SLOW_PARAM_MASK & (1ULL << param_index)) != 0)
    return KWS306L_PARAM_MODE_20_CYCLES;
#endif
  return KWS306L_PARAM_MODE_REALTIME;
}

#ifdef KWS306L_SMART_SCAN
#ifndef KWS306L_IDLE_ENERGY_PERIOD_MS
#define KWS306L_IDLE_ENERGY_PERIOD_MS 60000UL
#endif
#ifndef KWS306L_IDLE_POWER_RAW
#define KWS306L_IDLE_POWER_RAW 0
#endif
#endif

class KWS306LModel : public BaseModule
{

public:
  KWS306LModel();
  void loopFast();
  void loop();
  void haDiscovery(bool remove);
  bool config_http(String url_);
  const String *valueTableTitle() override { return &name; }
  bool socketValuesPage(JsonDocument &root, size_t page) override;
  void dataIn(const String &addr, const String &val);
  bool canGetLocalValue() { return true; };
  String getLocalValue(String addr);

private:
  String baseJson = "/pages_base/blank.json";

  bool configJson();
  bool save();
  bool load();
#ifdef LOCAL_ADDRESS_ID
  byte slot_owner[KWS306L_MAX_CNT] = {};
  bool slot_error = false;
#endif
  bool readSettings(JsonDocument &root);
  void writeSettings(JsonDocument &root);

  uint16_t calculateCRC(uint8_t *data, uint8_t length);
  bool check_crc(uint8_t *data, uint8_t length);
  void send_request(byte addr, byte func, byte *data, byte length);
  bool read_int(byte addr_index, byte param_index);
  bool read_write_echo(const byte *request);
  bool write_single_register(byte addr_index, byte param_index, uint16_t value);
  bool write_command(byte addr_index, byte param_index);
  void process_value(byte addr_index, byte param_index);
  bool periodic_param_due(byte addr_index, byte param_index);
#ifdef KWS306L_SMART_SCAN
  bool should_read_smart_param(byte addr_index, byte param_index);
  void update_smart_scan_state(byte addr_index, byte param_index, int previous_value);
  void set_smart_idle_values(byte addr_index);
  void mark_smart_energy_due(byte addr_index);
#endif

  void set_online(byte addr_index, bool online);
  void reset_meter(byte i);
  void test_has_addr_send();
  bool is_init = false;
  bool need_save = false;
  bool save_failed = false;
  uint32_t save_failed_ms = 0;

  uint32_t bus_revision = random(1, 0x7fffffff);
#ifdef RS485_SHARED_BUS
  bool ownsBusAddress(byte address) override {
    for (byte i = 0; i < addr_cnt; i++)
      if (addr_list[i] == address) return true;
    return false;
  }
#endif
  byte addr_list[KWS306L_MAX_CNT];
  byte addr_cnt = 0;
  uint16_t publishing_register = UINT16_MAX;
  byte params_settings[KWS306L_MAX_CNT][KWS306L_PARAM_CNT];
  int data[KWS306L_MAX_CNT][KWS306L_PARAM_CNT];
  int data_send_data[KWS306L_MAX_CNT][KWS306L_PARAM_CNT];
  int data_send_local_data[KWS306L_MAX_CNT][KWS306L_PARAM_CNT];
  bool is_online[KWS306L_MAX_CNT];
  int is_online_send[KWS306L_MAX_CNT];
  byte offline_counter[KWS306L_MAX_CNT];
#ifdef ENABLE_ADAPTIVE_METER_POLL
  MeterRetryList<KWS306L_MAX_CNT> offline_poll;
#endif
  uint16_t online_calc_state[KWS306L_MAX_CNT];
#ifdef KWS306L_SMART_SCAN
  bool smart_relay_known[KWS306L_MAX_CNT];
  bool smart_power_known[KWS306L_MAX_CNT];
  bool smart_energy_due[KWS306L_MAX_CNT][4];
  uint32_t smart_last_energy_read_ms[KWS306L_MAX_CNT][4];
#endif
  byte try_offline_check = 3;

  SignalAddress out_addr;

  int read_period = KWS306L_READ_PERIOD;
  byte chech_offline_by_param = 0;
  byte chech_offline_period = T_PERIOD / 2;

  byte read_cnt = 1;
  byte chech_offline_cnt = 1;

  bool has_addr_send = false;
  SignalAddress addr_send = "lkws306l.send";
  bool has_new_offline = false;
  uint32_t read_cycle_count = 0;

  // RW registers read period (60 seconds = 6 tacts at T_PERIOD=10)
  int rw_read_period = 6;
  int rw_read_cnt = 6;
  bool rw_init_read = false;

  enum PollPhase : byte {
    POLL_START, POLL_RW, POLL_R_START, POLL_R_METER, POLL_R_POWER,
    POLL_R_PARAMS, POLL_ONLINE_START, POLL_ONLINE, POLL_PROBE, POLL_PUBLISH
  };
  PollPhase poll_phase = POLL_START;
  byte poll_addr = 0;
  byte poll_param = 0;
  bool poll_ok = false;
  bool poll_fail = false;
  void reset_poll();
};

void KWS306LModel::reset_meter(byte i)
{
  is_online[i] = false;
  is_online_send[i] = 0;
  offline_counter[i] = 0;
  online_calc_state[i] = 0xFFFF;
#ifdef KWS306L_SMART_SCAN
  smart_relay_known[i] = false;
  smart_power_known[i] = false;
  for (byte j = 0; j < 4; j++)
  {
    smart_energy_due[i][j] = true;
    smart_last_energy_read_ms[i][j] = 0;
  }
#endif

  for (int j = 0; j < KWS306L_PARAM_CNT; j++)
  {
    data[i][j] = 0;
    // sentinel: force first publish even when sensor reads 0
    data_send_data[i][j] = INT32_MIN;
    data_send_local_data[i][j] = INT32_MIN;
  }
}

KWS306LModel::KWS306LModel()
{
  to_debug(2, "KWS-306L model created");
  name = "KWS-306L";
  url = "kws306l";
#ifdef KWS306L_DEFAULT_OUT_ADDR
  out_addr = KWS306L_DEFAULT_OUT_ADDR;
#endif
  read_cnt = 2;
  chech_offline_cnt = 2;
  rw_read_cnt = 6;  // Read RW registers at startup (60 seconds = 6 tacts)

  configJson();
  for (int i = 0; i < KWS306L_MAX_CNT; i++)
  {
    addr_list[i] = i;
    reset_meter(i);
    for (int j = 0; j < KWS306L_PARAM_CNT; j++)
      params_settings[i][j] = 1;
  }

#if defined(KWS306L_DEFAULT_ADDRS) && defined(KWS306L_DEFAULT_PARAM_MASKS)
  const byte defaultAddr[] = KWS306L_DEFAULT_ADDRS;
  const uint64_t defaultParamMask[] = KWS306L_DEFAULT_PARAM_MASKS;
  addr_cnt = min((size_t)KWS306L_MAX_CNT, sizeof(defaultAddr) / sizeof(defaultAddr[0]));
  for (byte i = 0; i < addr_cnt; i++)
  {
    addr_list[i] = defaultAddr[i];
    for (byte j = 0; j < KWS306L_PARAM_CNT; j++)
      params_settings[i][j] = KWS306L_default_param_setting((defaultParamMask[i] & (1ULL << j)) != 0, j);
  }
#endif

#ifdef RS485_SHARED_BUS
  rs485SharedBus.begin(KWS306L_SERIAL, KWS306L_BAUDRATE, KWS306L_RX_PIN, KWS306L_TX_PIN);
#else
  KWS306L_SERIAL.begin(KWS306L_BAUDRATE, SERIAL_8N1, KWS306L_RX_PIN, KWS306L_TX_PIN);
#endif
  if (!KWS306L_SERIAL)
  {
    to_debug(2, "Serial KWS-306L failed to start");
  }
  else
  {
    to_debug(2, "Serial KWS-306L started");
  }

#ifdef LOCAL_ADDRESS_ID
  if (!load())
  {
    const String path = "/config/" + url + ".json";
    if (FileFS.exists(path) || FileFS.exists(path + ".bak"))
    {
      addr_cnt = 0;
      slot_error = true;
    }
  }
#else
  load();
#endif
  for (byte i = 0; i < addr_cnt; i++)
    if (otherBusOwner(addr_list[i])) addr_list[i] = 0;
  test_has_addr_send();
}

void KWS306LModel::test_has_addr_send()
{
  for (byte i = 0; i < KWS306L_PARAM_CNT; i++)
  {
    for (byte j = 0; j < addr_cnt; j++)
    {
      if (params_settings[j][i] == 3)
      {
        has_addr_send = true;
        return;
      }
    }
  }
}

bool KWS306LModel::configJson()
{
  tryLoad("KWS-306L page", baseJson, JSON, 20480);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  JsonObject types = JSON.createNestedObject("types");
  {
    JsonArray item_type = types.createNestedArray("kws");
    {
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "addr";
        item["name"] = "addr";
        item["width"] = "60px";
      }
      for (byte i = 0; i < KWS306L_PARAM_CNT; i++)
      {
        JsonObject item = item_type.createNestedObject();
        // For W (write-only) parameters, use button type
        if (KWS306L_data_params[i].param_type == KWS306L_TYPE_W)
        {
          item["type"] = "button";
          item["title"] = KWS306L_data_params[i].name;
          item["name"] = "param_" + String(i);
        }
        else
        {
          item["type"] = "select";
          item["title"] = KWS306L_data_params[i].name;
          item["name"] = "param_" + String(i);
          JsonObject variant = item.createNestedObject("variant");
          variant["0"] = "OFF";
          variant["1"] = "Real time";
          variant["2"] = "Only local";
          variant["3"] = "by command";
          if (KWS306L_data_params[i].param_type == KWS306L_TYPE_R)
          {
            variant["4"] = "Real time / 20 cycles";
            variant["5"] = "Real time / 60 cycles";
          }
        }
      }
    }
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "hidden";
    data["title"] = "";
    data["name"] = "url";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "multiinput";
    data["title"] = "Channel params";
    data["name"] = "kws";
    data["class_name"] = "vertical";
    data["maxLine"] = KWS306L_MAX_CNT;
    data["minLine"] = 1;
    data["subtype"] = "kws";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["readonly"] = true;
    data["title"] = "Out addr";
    data["name"] = "out_addr";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["readonly"] = true;
    data["title"] = "Command get value (only by command)";
    data["name"] = "addr_send";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Read period (in tact)";
    data["name"] = "read_period";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "select";
    data["title"] = "Check offline by param";
    data["name"] = "chech_offline_by_param";
    JsonObject variant = data.createNestedObject("variant");
    variant["255"] = "OFF";
    for (byte i = 0; i < KWS306L_PARAM_CNT; i++)
    {
      variant[String(i)] = KWS306L_data_params[i].name;
    }
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Check offline period (in tact)";
    data["name"] = "chech_offline_period";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "try offline check count";
    data["name"] = "try_offline_check";
  }

#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485) && !defined(TAC11xx_SERIAL)
  addRetryFields(JSON["data"].as<JsonArray>());
#endif
#ifdef ENABLE_ADAPTIVE_METER_POLL
  addMeterStats(JSON["data"].as<JsonArray>());
  if (JSON.overflowed()) return false;
#endif
  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

bool KWS306LModel::load()
{
  tryLoad("KWS-306L load config", "/config/" + url + ".json", root, 5096);

  return readSettings(root);
}

bool KWS306LModel::readSettings(JsonDocument &root)
{
#ifdef LOCAL_ADDRESS_ID
  // Пустой объект сохраняет настройки профиля.
  if (!root.containsKey("kws")) return root.is<JsonObject>() && root.size() == 0;
#endif
  if (root.containsKey("kws"))
  {
    JsonArray kws_params = root["kws"];
    if (kws_params.isNull() || kws_params.size() > KWS306L_MAX_CNT) return false;
    byte occupied[31] = {};
    for (JsonObjectConst row : kws_params)
    {
      byte address;
      String value = row["addr"].as<String>();
      if (!parseByteField(value, 0, value.length(), 247, address)) return false;
      if (!address) continue;
      byte mask = 1U << (address & 7);
      if ((occupied[address >> 3] & mask) || otherBusOwner(address)) return false;
      occupied[address >> 3] |= mask;
    }
#ifdef LOCAL_ADDRESS_ID
    byte order[KWS306L_MAX_CNT];
    if (!loadMeterSlots(root, kws_params, slot_owner, order)) return false;
#endif
    addr_cnt = min((size_t)KWS306L_MAX_CNT, kws_params.size());
    bool migrate_poll_periods = (root["config_version"] | 0) < 5;
    for (byte i = 0; i < addr_cnt; i++)
    {
#ifdef LOCAL_ADDRESS_ID
      JsonObject item = kws_params[order[i]];
#else
      JsonObject item = kws_params[i];
#endif
      addr_list[i] = item["addr"];
      for (byte j = 0; j < KWS306L_PARAM_CNT; j++)
      {
        params_settings[i][j] = item["param_" + String(j)];
        if (migrate_poll_periods && params_settings[i][j] == KWS306L_PARAM_MODE_REALTIME &&
            KWS306L_data_params[j].param_type == KWS306L_TYPE_R)
        {
          byte migrated = KWS306L_default_param_setting(true, j);
          if (migrated != params_settings[i][j])
          {
            params_settings[i][j] = migrated;
            need_save = true;
          }
        }
      }
#ifdef KWS306L_REQUIRE_TOTAL_ACTIVE_ENERGY
      if (params_settings[i][KWS306L_IDX_ENERGY_TOTAL] == 0)
      {
        params_settings[i][KWS306L_IDX_ENERGY_TOTAL] = 1;
        need_save = true;
      }
#endif
    }
  }
  loadStr(out_addr, "out_addr", root);
  if (out_addr == "lkws306l_pub") out_addr.clear();
  loadStr(addr_send, "addr_send", root);
  if (addr_send == "lkws306l_send") addr_send = "lkws306l.send";
  loadIntMin(read_period, "read_period", root, T_PERIOD);
  loadIntMin(try_offline_check, "try_offline_check", root, 2);
  loadInt(chech_offline_by_param, "chech_offline_by_param", root);
#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485) && !defined(TAC11xx_SERIAL)
  loadRetrySettings(root);
#endif
  loadIntMin(chech_offline_period, "chech_offline_period", root, T_PERIOD / 2);
#ifdef ENABLE_ADAPTIVE_METER_POLL
  if (root["chech_offline_period"].is<int>() && root["chech_offline_period"].as<int>() == 0)
    chech_offline_period = 0;
#endif
  return true;
}

bool KWS306LModel::save()
{
  DynamicJsonDocument root(5096);
  writeSettings(root);
  trySave("KWS-306L save config", "/config/" + url + ".json", root);
  need_save = false;
  return true;
}

void KWS306LModel::writeSettings(JsonDocument &root)
{
#ifdef LOCAL_ADDRESS_ID
  root["slot_version"] = 1;
#endif
  JsonArray kws_params = root.createNestedArray("kws");
#ifndef LOCAL_ADDRESS_ID
  if (addr_cnt < 1)
    addr_cnt = 1;
  if (addr_cnt > KWS306L_MAX_CNT)
    addr_cnt = KWS306L_MAX_CNT;
#endif
  for (byte i = 0; i < addr_cnt; i++)
  {
    JsonObject item = kws_params.createNestedObject();
    item["addr"] = addr_list[i];
#ifdef LOCAL_ADDRESS_ID
    item["slot"] = i;
    item["slot_owner"] = addr_list[i] ? addr_list[i] : slot_owner[i];
#endif
    for (byte j = 0; j < KWS306L_PARAM_CNT; j++)
    {
      item["param_" + String(j)] = params_settings[i][j];
    }
  }
  root["out_addr"] = out_addr;
  root["addr_send"] = addr_send;
  root["read_period"] = read_period;
  root["try_offline_check"] = try_offline_check;
  root["chech_offline_by_param"] = chech_offline_by_param;
#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485) && !defined(TAC11xx_SERIAL)
  saveRetrySettings(root);
#endif
  root["chech_offline_period"] = chech_offline_period;
  root["config_version"] = 5;
}

uint16_t KWS306LModel::calculateCRC(uint8_t *data, uint8_t length)
{
  uint16_t crc = 0xFFFF;

  for (uint8_t pos = 0; pos < length; pos++)
  {
    crc ^= (uint16_t)data[pos];

    for (uint8_t i = 8; i != 0; i--)
    {
      if ((crc & 0x0001) != 0)
      {
        crc >>= 1;
        crc ^= 0xA001;
      }
      else
      {
        crc >>= 1;
      }
    }
  }
  return crc;
}

bool KWS306LModel::check_crc(uint8_t *data, uint8_t length)
{
  uint16_t crc = calculateCRC(data, length - 2);
  uint16_t crc_received = data[length - 2] | (data[length - 1] << 8);
  return crc == crc_received;
}

void KWS306LModel::send_request(byte addr, byte func, byte *data, byte length)
{
  byte request[8];
  request[0] = addr;
  request[1] = func;
  for (int i = 0; i < length; i++)
  {
    request[i + 2] = data[i];
  }
  uint16_t crc = calculateCRC(request, length + 2);
  request[length + 2] = crc & 0xFF;
  request[length + 3] = crc >> 8;
  KWS306L_SERIAL.write(request, length + 4);
}

bool KWS306LModel::read_int(byte addr_index, byte param_index)
{
  if (addr_index >= addr_cnt || !addr_list[addr_index] || addr_list[addr_index] > 247)
    return false;
  if (param_index >= KWS306L_PARAM_CNT)
    return false;
  // Skip W (write-only) registers - they cannot be read
  if (KWS306L_data_params[param_index].param_type == KWS306L_TYPE_W)
    return false;
#ifdef RS485_SHARED_BUS
  RS485SharedGuard busGuard;
  if (!busGuard)
    return false;
#endif
  while (KWS306L_SERIAL.available())
    KWS306L_SERIAL.read();
  send_request(addr_list[addr_index], KWS306L_GET_INT, KWS306L_data_params[param_index].addr, 4);

  byte response[10];
  byte pos = 0;
  uint32_t started = millis();
  uint32_t last_byte = started;
  while (millis() - started < 200 && pos < sizeof(response))
  {
    if (KWS306L_SERIAL.available())
    {
      response[pos++] = KWS306L_SERIAL.read();
      last_byte = millis();
    }
    else
    {
      if (pos > 0 && millis() - last_byte >= 5)
        break;
      delay(1);
    }
  }

#ifdef ENABLE_ADAPTIVE_METER_POLL
  kwsReadStats.record(millis() - started, pos == 0);
#endif
  if (pos < 5 || !check_crc(response, pos))
  {
    return false;
  }
  if (response[0] != addr_list[addr_index] || response[1] != KWS306L_GET_INT ||
      response[2] != 2 * KWS306L_data_params[param_index].addr[3] || pos != response[2] + 5)
    return false;

  // Parse response: [addr][func][byte_count][data...][crc_l][crc_h]
  byte byte_count = response[2];
  if (byte_count == 0 || byte_count > 4)
    return false;

  // For 2-register values (4 bytes): high word first, low word next
  // For 1-register values (2 bytes): single word
  int32_t value = 0;
  if (byte_count == 2)
  {
    // Single register (16-bit)
    value = (response[3] << 8) | response[4];
  }
  else if (byte_count == 4)
  {
    // Two registers (32-bit): high word first, low word next
    value = ((int32_t)response[3] << 24) | ((int32_t)response[4] << 16) |
            ((int32_t)response[5] << 8) | response[6];
  }
  else
  {
    return false;
  }

  data[addr_index][param_index] = value;
  return true;
}

bool KWS306LModel::read_write_echo(const byte *request)
{
  byte response[8];
  byte pos = 0;
  uint32_t started = millis();
  uint32_t last_byte = started;
  while (millis() - started < 200 && pos < sizeof(response))
  {
    if (KWS306L_SERIAL.available())
    {
      response[pos++] = KWS306L_SERIAL.read();
      last_byte = millis();
    }
    else
    {
      if (pos > 0 && millis() - last_byte >= 5)
        break;
      delay(1);
    }
  }

  if (pos != sizeof(response) || !check_crc(response, pos))
    return false;
  for (byte i = 0; i < 6; i++)
  {
    if (response[i] != request[i])
      return false;
  }
  return true;
}

void KWS306LModel::process_value(byte addr_index, byte param_index)
{
  if (!is_init)
    return;
  if (data[addr_index][param_index] != data_send_local_data[addr_index][param_index])
  {
    data_send_local_data[addr_index][param_index] = data[addr_index][param_index];
    String local_addr = url + (KWS306L_data_params[param_index].param_type == KWS306L_TYPE_RW ? ".write." : ".") +
                        String(addr_index) + "." + String(param_index);
    const uint16_t previous = publishing_register;
    publishing_register = (addr_index << 8) | param_index;
    if (param_index == KWS306L_IDX_RELAY_STATUS)
      ModelSetLocalStart(local_addr, data[addr_index][param_index] != 0 ? "1" : "0");
    else
      ModelSetLocalStart(local_addr,
                         data[addr_index][param_index] * KWS306L_data_params[param_index].koef);
    publishing_register = previous;
  }
  if ((params_settings[addr_index][param_index] == KWS306L_PARAM_MODE_REALTIME ||
       params_settings[addr_index][param_index] == KWS306L_PARAM_MODE_20_CYCLES ||
       params_settings[addr_index][param_index] == KWS306L_PARAM_MODE_60_CYCLES) &&
      data[addr_index][param_index] != data_send_data[addr_index][param_index])
  {
    data_send_data[addr_index][param_index] = data[addr_index][param_index];
    if (!out_addr.empty()) pub_value_retained(out_addr.text() + "." + String(addr_index) + "." + String(param_index),
                       data[addr_index][param_index] * KWS306L_data_params[param_index].koef);
  }
}

bool KWS306LModel::periodic_param_due(byte addr_index, byte param_index)
{
  uint32_t cycles = 1;
  if (params_settings[addr_index][param_index] == KWS306L_PARAM_MODE_20_CYCLES)
    cycles = KWS306L_SLOW_PARAM_CYCLES;
  else if (params_settings[addr_index][param_index] == KWS306L_PARAM_MODE_60_CYCLES)
    cycles = KWS306L_AUX_PARAM_CYCLES;
  return cycles <= 1 || read_cycle_count % cycles == 0;
}

#ifdef KWS306L_SMART_SCAN
void KWS306LModel::mark_smart_energy_due(byte addr_index)
{
  for (byte i = 0; i < 4; i++)
    smart_energy_due[addr_index][i] = true;
}

bool KWS306LModel::should_read_smart_param(byte addr_index, byte param_index)
{
  if (params_settings[addr_index][param_index] == 0)
    return false;

  bool relay_off = smart_relay_known[addr_index] && data[addr_index][KWS306L_IDX_RELAY_STATUS] == 0;
  bool power_idle = smart_power_known[addr_index] &&
                    data[addr_index][KWS306L_IDX_ACTIVE_POWER_TOTAL] <= KWS306L_IDLE_POWER_RAW;
  if (param_index >= KWS306L_IDX_ENERGY_TOTAL && param_index <= KWS306L_IDX_ENERGY_TOTAL + 3)
  {
    if (!relay_off && !power_idle)
      return true;
    byte energy_index = param_index - KWS306L_IDX_ENERGY_TOTAL;
    return smart_energy_due[addr_index][energy_index] ||
           millis() - smart_last_energy_read_ms[addr_index][energy_index] >= KWS306L_IDLE_ENERGY_PERIOD_MS;
  }

  bool load_param = param_index >= 3 && param_index <= 21;
  return !load_param || (!relay_off && !power_idle);
}

void KWS306LModel::set_smart_idle_values(byte addr_index)
{
  for (byte param_index = 3; param_index <= 21; param_index++)
  {
    if (data[addr_index][param_index] == 0)
      continue;
    data[addr_index][param_index] = 0;
    if (params_settings[addr_index][param_index] != 0)
      process_value(addr_index, param_index);
  }
}

void KWS306LModel::update_smart_scan_state(byte addr_index, byte param_index, int previous_value)
{
  if (param_index == KWS306L_IDX_RELAY_STATUS)
  {
    bool changed = !smart_relay_known[addr_index] || previous_value != data[addr_index][param_index];
    smart_relay_known[addr_index] = true;
    smart_power_known[addr_index] = false;
    if (changed)
      mark_smart_energy_due(addr_index);
    if (data[addr_index][param_index] == 0)
      set_smart_idle_values(addr_index);
  }
  else if (param_index == KWS306L_IDX_ACTIVE_POWER_TOTAL)
  {
    bool was_idle = previous_value <= KWS306L_IDLE_POWER_RAW;
    bool is_idle = data[addr_index][param_index] <= KWS306L_IDLE_POWER_RAW;
    if (was_idle != is_idle)
      mark_smart_energy_due(addr_index);
    smart_power_known[addr_index] = true;
    if (is_idle)
      set_smart_idle_values(addr_index);
  }
  else if (param_index >= KWS306L_IDX_ENERGY_TOTAL && param_index <= KWS306L_IDX_ENERGY_TOTAL + 3)
  {
    byte energy_index = param_index - KWS306L_IDX_ENERGY_TOTAL;
    smart_last_energy_read_ms[addr_index][energy_index] = millis();
    smart_energy_due[addr_index][energy_index] = false;
  }
}
#endif

bool KWS306LModel::write_single_register(byte addr_index, byte param_index, uint16_t value)
{
  if (addr_index >= addr_cnt || !addr_list[addr_index] || addr_list[addr_index] > 247)
    return false;
  if (KWS306L_data_params[param_index].param_type != KWS306L_TYPE_RW)
    return false;
#ifdef RS485_SHARED_BUS
  RS485SharedGuard busGuard;
  if (!busGuard)
    return false;
#endif

  // KWS-306L rejects function 0x06 (Write Single Register) with Modbus
  // exception 0x01 on every RW register (relay 0x3F, over/undervoltage, etc.).
  // Only function 0x10 (Write Multiple Registers) is accepted, even for a
  // single-register write.
  byte request[11];
  request[0] = addr_list[addr_index];
  request[1] = KWS306L_WRITE_MULTIPLE;
  request[2] = KWS306L_data_params[param_index].addr[0];  // start_hi
  request[3] = KWS306L_data_params[param_index].addr[1];  // start_lo
  request[4] = 0x00;                                       // count_hi
  request[5] = 0x01;                                       // count_lo (1 register)
  request[6] = 0x02;                                       // byte count (2 bytes)
  request[7] = (value >> 8) & 0xFF;                        // value_hi
  request[8] = value & 0xFF;                               // value_lo
  uint16_t crc = calculateCRC(request, 9);
  request[9] = crc & 0xFF;
  request[10] = crc >> 8;
  while (KWS306L_SERIAL.available())
    KWS306L_SERIAL.read();
  KWS306L_SERIAL.write(request, 11);
  KWS306L_SERIAL.flush();
  // 0x10 echo is 8 bytes: addr func reg_hi reg_lo count_hi count_lo crc_lo crc_hi.
  // The first 6 bytes must match the request's first 6 bytes.
  if (read_write_echo(request))
  {
    // Update local data after successful write
    data[addr_index][param_index] = value;
#ifdef KWS306L_SMART_SCAN
    if (param_index == KWS306L_IDX_RELAY_STATUS)
    {
      smart_relay_known[addr_index] = true;
      smart_power_known[addr_index] = false;
      mark_smart_energy_due(addr_index);
      if (value == 0)
        set_smart_idle_values(addr_index);
    }
#endif
    return true;
  }
  return false;
}

bool KWS306LModel::write_command(byte addr_index, byte param_index)
{
  if (addr_index >= addr_cnt || !addr_list[addr_index] || addr_list[addr_index] > 247)
    return false;
  if (KWS306L_data_params[param_index].param_type != KWS306L_TYPE_W)
    return false;
#ifdef RS485_SHARED_BUS
  RS485SharedGuard busGuard;
  if (!busGuard)
    return false;
#endif

  // Commands require value 0x5AA5
  uint16_t cmd_value = 0x5AA5;

  byte request[8];
  request[0] = addr_list[addr_index];
  request[1] = KWS306L_WRITE_SINGLE;
  request[2] = KWS306L_data_params[param_index].addr[0];  // start_hi
  request[3] = KWS306L_data_params[param_index].addr[1];  // start_lo
  request[4] = (cmd_value >> 8) & 0xFF;  // value_hi
  request[5] = cmd_value & 0xFF;         // value_lo
  uint16_t crc = calculateCRC(request, 6);
  request[6] = crc & 0xFF;
  request[7] = crc >> 8;
  while (KWS306L_SERIAL.available())
    KWS306L_SERIAL.read();
  KWS306L_SERIAL.write(request, 8);
  KWS306L_SERIAL.flush();
  return read_write_echo(request);
}

void KWS306LModel::set_online(byte addr_index, bool online)
{
  if (is_online[addr_index] != online)
  {
    if (online)
    {
      is_online[addr_index] = true;
      is_online_send[addr_index] = 0;
#ifdef KWS306L_SMART_SCAN
      smart_relay_known[addr_index] = false;
      smart_power_known[addr_index] = false;
      mark_smart_energy_due(addr_index);
#endif
    }
    else
    {
      if (offline_counter[addr_index] < try_offline_check)
      {
        offline_counter[addr_index]++;
      }
      else
      {
        has_new_offline = true;
        is_online[addr_index] = false;
        is_online_send[addr_index] = 0;
#ifdef KWS306L_SMART_SCAN
        smart_relay_known[addr_index] = false;
        smart_power_known[addr_index] = false;
        mark_smart_energy_due(addr_index);
#endif
      }
    }
  }
  if (online)
  {
    offline_counter[addr_index] = 0;
  }
#ifdef ENABLE_ADAPTIVE_METER_POLL
  if (online)
    offline_poll.retry[addr_index].reset();
  else if (!is_online[addr_index] && addr_list[addr_index])
    offline_poll.retry[addr_index].failed(millis());
#endif

  uint16_t calc_state = ((uint16_t)(online ? 1 : 0) << 8) | offline_counter[addr_index];
  if (online_calc_state[addr_index] != calc_state)
  {
    online_calc_state[addr_index] = calc_state;
    ModelSetLocalStart(url + ".online_calc." + String(addr_index), String(online ? 255 : 0) + "_" + String(offline_counter[addr_index]));
  }
  if (is_online_send[addr_index] > 0)
  {
    is_online_send[addr_index]--;
  }
  else
  {
    ModelSetLocalStart(url + ".online." + String(addr_index), is_online[addr_index] ? 255 : 0);
    if (!out_addr.empty()) pub_value_retained(out_addr.text() + ".online." + String(addr_index), is_online[addr_index] ? 255 : 0);
    is_online_send[addr_index] = 150;
  }
}

static bool parse_hex_u16(const String &s, uint16_t &value)
{
  size_t start = s.startsWith("0x") || s.startsWith("0X") ? 2 : 0;
  if (s.length() <= start || s.length() - start > 4)
    return false;
  value = 0;
  for (size_t i = start; i < s.length(); i++)
  {
    char c = s[i];
    if (!isxdigit((unsigned char)c)) return false;
    value = (value << 4) | h2int(tolower((unsigned char)c));
  }
  return true;
}

bool KWS306LModel::config_http(String url_)
{
  // Raw Modbus endpoint: GET /<url>/raw?addr=4&func=06&reg=003F&val=0000[&count=1]
  // Returns JSON with request/response in hex, suitable for probing which
  // function code / value pattern the device accepts for a given register.
  if (url_ == "/" + url + "/raw")
  {
    byte slave, count = 1;
    uint16_t func, reg, val = 0;
    String address = server.arg("addr");
    String quantity = server.arg("count");
    // A read response needs 5 + 2 * count bytes. A 0x10 request needs 9 + 2 * count.
    if (!parseByteField(address, 0, address.length(), 247, slave) || !slave ||
        !parse_hex_u16(server.arg("func"), func) ||
        (func != 0x03 && func != 0x04 && func != 0x05 && func != 0x06 && func != 0x10) ||
        !parse_hex_u16(server.arg("reg"), reg) ||
        ((func >= 0x05 || server.hasArg("val")) && !parse_hex_u16(server.arg("val"), val)) ||
        (server.hasArg("count") && !parseByteField(quantity, 0, quantity.length(), 13, count)) ||
        !count || (func == 0x10 && count > 11) || (uint32_t)reg + count > 65536UL)
    {
      server.send(400, "application/json", "{\"error\":\"invalid Modbus request\"}");
      return true;
    }

    if (otherBusOwner(slave))
    {
      server.send(409, "application/json", "{\"err\":\"Address owned by another driver\"}");
      return true;
    }
    byte req[32];
    byte req_len = 0;
    req[req_len++] = slave;
    req[req_len++] = func;
    req[req_len++] = (reg >> 8) & 0xFF;
    req[req_len++] = reg & 0xFF;
    if (func == 0x03 || func == 0x04)
    {
      req[req_len++] = (count >> 8) & 0xFF;
      req[req_len++] = count & 0xFF;
    }
    else if (func == 0x05 || func == 0x06)
    {
      req[req_len++] = (val >> 8) & 0xFF;
      req[req_len++] = val & 0xFF;
    }
    else if (func == 0x10)
    {
      req[req_len++] = (count >> 8) & 0xFF;
      req[req_len++] = count & 0xFF;
      req[req_len++] = count * 2;
      req[req_len++] = (val >> 8) & 0xFF;
      req[req_len++] = val & 0xFF;
      // Zero-pad extra registers if count>1 (we only support single value here)
      for (uint16_t i = 1; i < count; i++)
      {
        req[req_len++] = 0;
        req[req_len++] = 0;
      }
    }
    uint16_t crc = calculateCRC(req, req_len);
    req[req_len++] = crc & 0xFF;
    req[req_len++] = crc >> 8;

#ifdef RS485_SHARED_BUS
    RS485SharedGuard busGuard;
    if (!busGuard)
    {
      server.send(200, "application/json", "{\"error\":\"bus busy\"}");
      return true;
    }
#endif
    while (KWS306L_SERIAL.available())
      KWS306L_SERIAL.read();
    KWS306L_SERIAL.write(req, req_len);
    KWS306L_SERIAL.flush();

    byte response[32];
    byte pos = 0;
    uint32_t started = millis();
    uint32_t last_byte = started;
    while (millis() - started < 300 && pos < sizeof(response))
    {
      if (KWS306L_SERIAL.available())
      {
        response[pos++] = KWS306L_SERIAL.read();
        last_byte = millis();
      }
      else
      {
        if (pos > 0 && millis() - last_byte >= 8)
          break;
        delay(1);
      }
    }

    auto to_hex = [](const byte *buf, byte n) {
      String s;
      for (byte i = 0; i < n; i++)
      {
        if (i) s += ' ';
        if (buf[i] < 0x10) s += '0';
        s += String(buf[i], HEX);
      }
      return s;
    };

    bool crc_ok = (pos >= 4) && check_crc(response, pos);
    String out = "{\"request\":\"" + to_hex(req, req_len) + "\",";
    out += "\"response\":\"" + to_hex(response, pos) + "\",";
    out += "\"response_len\":" + String(pos) + ",";
    out += "\"crc_ok\":" + String(crc_ok ? "true" : "false");
    if (pos >= 2 && (response[1] & 0x80))
      out += ",\"exception\":" + String(pos >= 3 ? response[2] : 0);

    // After any write (0x05, 0x06, 0x10) immediately read back the register
    // with func 0x03 so caller can confirm whether the write actually took.
    if (func == 0x05 || func == 0x06 || func == 0x10)
    {
      delay(20);
      byte rb[8];
      rb[0] = slave;
      rb[1] = 0x03;
      rb[2] = (reg >> 8) & 0xFF;
      rb[3] = reg & 0xFF;
      rb[4] = (count >> 8) & 0xFF;
      rb[5] = count & 0xFF;
      uint16_t crc_rb = calculateCRC(rb, 6);
      rb[6] = crc_rb & 0xFF;
      rb[7] = crc_rb >> 8;
      while (KWS306L_SERIAL.available())
        KWS306L_SERIAL.read();
      KWS306L_SERIAL.write(rb, 8);
      KWS306L_SERIAL.flush();

      byte rb_resp[32];
      byte rb_pos = 0;
      uint32_t rb_started = millis();
      uint32_t rb_last = rb_started;
      while (millis() - rb_started < 300 && rb_pos < sizeof(rb_resp))
      {
        if (KWS306L_SERIAL.available())
        {
          rb_resp[rb_pos++] = KWS306L_SERIAL.read();
          rb_last = millis();
        }
        else
        {
          if (rb_pos > 0 && millis() - rb_last >= 8)
            break;
          delay(1);
        }
      }
      bool rb_crc_ok = (rb_pos >= 5) && check_crc(rb_resp, rb_pos);
      out += ",\"readback_request\":\"" + to_hex(rb, 8) + "\"";
      out += ",\"readback_response\":\"" + to_hex(rb_resp, rb_pos) + "\"";
      out += ",\"readback_crc_ok\":" + String(rb_crc_ok ? "true" : "false");
      if (rb_crc_ok && rb_pos >= 5 && rb_resp[1] == 0x03)
      {
        byte bc = rb_resp[2];
        if (bc == 2 && rb_pos >= 7)
        {
          uint16_t rv = ((uint16_t)rb_resp[3] << 8) | rb_resp[4];
          out += ",\"readback_value\":" + String(rv);
        }
        else if (bc == 4 && rb_pos >= 9)
        {
          uint32_t rv = ((uint32_t)rb_resp[3] << 24) | ((uint32_t)rb_resp[4] << 16) |
                        ((uint32_t)rb_resp[5] << 8) | rb_resp[6];
          out += ",\"readback_value\":" + String(rv);
        }
      }
      if (rb_pos >= 2 && (rb_resp[1] & 0x80))
        out += ",\"readback_exception\":" + String(rb_pos >= 3 ? rb_resp[2] : 0);
    }
    out += "}";
    server.send(200, "application/json", out);
    return true;
  }

  if (url_ != "/" + url)
    return false;

  if (server.method() == HTTP_POST && server.hasArg("url"))
  {
    String value_t;
    String name_t;
    if (server.arg("bus_revision") != String(bus_revision))
    {
      server.send(409, "application/json", "{\"err\":\"Reload meter settings\"}");
      return true;
    }
    if (!validMeterForm(false, KWS306L_MAX_CNT, KWS306L_PARAM_CNT, this, out_addr, addr_send))
    {
      server.send(400, "application/json", "{\"err\":\"Invalid meter settings\"}");
      return true;
    }
#ifdef LOCAL_ADDRESS_ID
    if (slot_error)
    {
      server.send(409, "application/json", "{\"err\":\"METER_SLOT_CONFLICT\"}");
      return true;
    }
    DynamicJsonDocument draft(5096);
    writeSettings(draft);
    JsonArray rows = draft["kws"];
    if (draft.overflowed() || rows.size() != addr_cnt)
    {
      server.send(503, "application/json", "{\"err\":\"METER_CONFIG_SIZE\"}");
      return true;
    }
    const char *error = prepareMeterSlots<KWS306L_MAX_CNT, KWS306L_PARAM_CNT>(draft, rows, false);
    if (error)
    {
      server.send(409, "application/json", String("{\"err\":\"") + error + "\"}");
      return true;
    }
#ifdef KWS306L_REQUIRE_TOTAL_ACTIVE_ENERGY
    for (JsonObject row : rows)
      row["param_" + String(KWS306L_IDX_ENERGY_TOTAL)] = 1;
#endif
#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485) && !defined(TAC11xx_SERIAL)
    const RetrySchedule previousRetry = retrySchedule;
    if (!readRetrySettings()) return true;
    saveRetrySettings(draft);
    retrySchedule = previousRetry;
#endif
    if (!saveJsonFileAtomic("/config/" + url + ".json", draft))
    {
      server.send(500, "application/json", "{\"err\":\"METER_SAVE_FAILED\"}");
      return true;
    }
    for (byte i = 0; i < rows.size(); ++i)
      if (i >= addr_cnt || rows[i]["addr"] != addr_list[i])
      {
        reset_meter(i);
        is_init = false;
      }
    if (!readSettings(draft))
    {
      server.send(409, "application/json", "{\"err\":\"METER_SLOT_CONFLICT\"}");
      return true;
    }
#ifdef ENABLE_ADAPTIVE_METER_POLL
    offline_poll.reset();
#endif
    need_save = false;
#else
#ifdef ENABLE_ADAPTIVE_METER_POLL
#if !defined(MY_485) && !defined(TAC11xx_SERIAL)
    if (!readRetrySettings()) return true;
#endif
    const byte previous_count = addr_cnt;
    byte previous_addr[KWS306L_MAX_CNT];
    memcpy(previous_addr, addr_list, sizeof(previous_addr));
#endif
    const byte old_count = addr_cnt;
    addr_cnt = 0;
    byte param_cnt[KWS306L_PARAM_CNT];

    if (server.hasArg("read_period")) read_period = server.arg("read_period").toInt();
    if (server.hasArg("try_offline_check")) try_offline_check = server.arg("try_offline_check").toInt();
    if (try_offline_check < 2)
      try_offline_check = 2;
    if (server.hasArg("chech_offline_by_param")) chech_offline_by_param = server.arg("chech_offline_by_param").toInt();
    if (server.hasArg("chech_offline_period")) chech_offline_period = server.arg("chech_offline_period").toInt();
#ifdef ENABLE_ADAPTIVE_METER_POLL
    offline_poll.reset();
#endif

    memset(param_cnt, 0, sizeof(param_cnt));
    for (byte i = old_count; i < KWS306L_MAX_CNT; i++)
    {
      memset(params_settings[i], 0, sizeof(params_settings[i]));
    }

    for (int i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);
      if (name_t == "kws_addr" || name_t == "kws_addr[]")
      {
        if (addr_cnt >= KWS306L_MAX_CNT)
          continue;
        addr_list[addr_cnt] = value_t.toInt();
        addr_cnt++;
        continue;
      }
      if (!name_t.startsWith("kws_param_"))
        continue;
      byte param_index = name_t.substring(10).toInt();

      if (param_index >= KWS306L_PARAM_CNT or param_cnt[param_index] >= KWS306L_MAX_CNT)
        continue;
      int param_value = value_t.toInt();
      if (param_value < 0 || param_value > 5)
        continue;
      params_settings[param_cnt[param_index]][param_index] = param_value;
      param_cnt[param_index]++;
    }
    if (addr_cnt > KWS306L_MAX_CNT)
    {
      addr_cnt = KWS306L_MAX_CNT;
    }
#ifdef ENABLE_ADAPTIVE_METER_POLL
    for (byte i = 0; i < addr_cnt; i++)
    {
      if (i < previous_count && previous_addr[i] == addr_list[i])
        continue;
      reset_meter(i);
      is_init = false;
    }
#endif
#ifdef KWS306L_REQUIRE_TOTAL_ACTIVE_ENERGY
    for (byte i = 0; i < addr_cnt; i++)
      params_settings[i][KWS306L_IDX_ENERGY_TOTAL] = 1;
#endif

    need_save = true;
#endif
    save_failed = false;
    reset_poll();
    ++bus_revision;
  }

  String out = "{";
  out += "\"bus_revision\":\"" + String(bus_revision) + "\",";
  out += "\"title\":\"" + name + "\",";
  out += "\"url\":\"/" + url + "\",";
  out += "\"tpl\":\"table\",";
  out += "\"out_addr\":\"" + out_addr + "\",";
  out += "\"addr_send\":\"" + addr_send + "\",";
#ifdef ENABLE_ADAPTIVE_METER_POLL
  out += "\"bus_requests\":" + String(kwsReadStats.requests) + ",";
  out += "\"bus_timeouts\":" + String(kwsReadStats.timeouts) + ",";
  out += "\"bus_wait_ms\":" + String(kwsReadStats.wait_ms) + ",";
#endif
  out += "\"read_period\":" + String(read_period) + ",";
  out += "\"try_offline_check\":" + String(try_offline_check) + ",";
  out += "\"chech_offline_by_param\":" + String(chech_offline_by_param) + ",";
#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485) && !defined(TAC11xx_SERIAL)
  appendRetrySettings(out);
#endif
  out += "\"chech_offline_period\":" + String(chech_offline_period) + ",";
  out += "\"kws_addr\":[";
  for (byte i = 0; i < addr_cnt; i++)
  {
    out += String(addr_list[i]);
    if (i < addr_cnt - 1)
      out += ",";
  }
  out += "],\"kws\":[";
  for (byte i = 0; i < addr_cnt; i++)
  {
    out += String(i);
    if (i < addr_cnt - 1)
      out += ",";
  }
  out += "],";
  for (byte i = 0; i < KWS306L_PARAM_CNT; i++)
  {
    out += "\"kws_param_" + String(i) + "\":[";
    for (byte j = 0; j < addr_cnt; j++)
    {
      out += String(params_settings[j][i]);
      if (j < addr_cnt - 1)
        out += ",";
    }
    out += "]";
    if (i < KWS306L_PARAM_CNT - 1)
      out += ",";
  }
  out += "}";

  server.send(200, "text/html", out);
  return true;
}

void KWS306LModel::loop()
{
  if (!need_save || (save_failed && millis() - save_failed_ms < 60000UL))
    return;
  save_failed = !save();
  if (save_failed)
    save_failed_ms = millis();
}

void KWS306LModel::reset_poll()
{
  if (poll_phase == POLL_START)
    return;
  // Restart a poll that was interrupted by a change of meter settings.
  if (poll_phase == POLL_RW)
    rw_init_read = false;
  if (read_cnt == 0 || poll_phase == POLL_R_METER ||
      poll_phase == POLL_R_POWER || poll_phase == POLL_R_PARAMS)
    read_cnt = 1;
  if (chech_offline_period && (chech_offline_cnt == 0 || poll_phase == POLL_ONLINE))
    chech_offline_cnt = 1;
  poll_phase = POLL_START;
  poll_addr = 0;
  poll_param = 0;
  poll_ok = false;
  poll_fail = false;
}

void KWS306LModel::loopFast()
{
#ifdef RS485_SHARED_BUS
  if (rs485SharedBus.isBusy())
    return;
#endif
  // Keep the original logical poll periods. Yield after at most one RTU request.
  bool requested = false;
#ifdef ENABLE_ADAPTIVE_METER_POLL
  const bool can_check = chech_offline_period && chech_offline_by_param < KWS306L_PARAM_CNT &&
                         KWS306L_data_params[chech_offline_by_param].param_type != KWS306L_TYPE_W;
#else
  const bool can_check = chech_offline_period != 0 && chech_offline_by_param != 255;
#endif
  for (;;)
  {
    switch (poll_phase)
    {
    case POLL_START:
      chech_offline_cnt--;
      read_cnt--;
      rw_read_cnt--;
      poll_addr = 0;
      poll_param = 0;
      poll_phase = POLL_R_START;
      if ((rw_read_cnt == 0 || !rw_init_read) && addr_cnt > 0)
      {
        rw_read_cnt = rw_read_period;
        rw_init_read = true;
        poll_phase = POLL_RW;
      }
      break;

    case POLL_RW:
      for (; poll_addr < addr_cnt; poll_addr++, poll_param = 0)
      {
        byte i = poll_addr;
        if (!is_online[i] && is_init)
          continue;
        for (; poll_param < KWS306L_PARAM_CNT; poll_param++)
        {
          byte j = poll_param;
          if (KWS306L_data_params[j].param_type != KWS306L_TYPE_RW || !params_settings[i][j])
            continue;
#ifdef KWS306L_SMART_SCAN
          if (j == KWS306L_IDX_RELAY_STATUS)
            continue;
#endif
          if (requested)
            return;
          requested = true;
          if (read_int(i, j) && data[i][j] != data_send_local_data[i][j])
          {
            data_send_local_data[i][j] = data[i][j];
            ModelSetLocalStart(url + "." + String(i) + "." + String(j), data[i][j] * KWS306L_data_params[j].koef);
          }
        }
      }
      poll_phase = POLL_R_START;
      break;

    case POLL_R_START:
      poll_addr = 0;
      poll_phase = POLL_ONLINE_START;
      if (read_cnt == 0)
      {
        chech_offline_cnt = chech_offline_period;
        read_cnt = read_period;
        poll_phase = POLL_R_METER;
      }
      break;

    case POLL_R_METER:
    {
      if (poll_addr >= addr_cnt)
      {
        read_cycle_count++;
        is_init = true;
        poll_phase = POLL_ONLINE_START;
        break;
      }
      byte i = poll_addr;
      if (!is_online[i] && is_init)
      {
        poll_addr++;
        break;
      }
      poll_param = 0;
      poll_ok = false;
      poll_fail = false;
#ifdef KWS306L_SMART_SCAN
      if (requested)
        return;
      requested = true;
      int previous_value = data[i][KWS306L_IDX_RELAY_STATUS];
      if (!read_int(i, KWS306L_IDX_RELAY_STATUS))
      {
        set_online(i, false);
        poll_addr++;
        break;
      }
      if (!is_online[i])
        set_online(i, true);
      if (params_settings[i][KWS306L_IDX_RELAY_STATUS] != 0)
        process_value(i, KWS306L_IDX_RELAY_STATUS);
      update_smart_scan_state(i, KWS306L_IDX_RELAY_STATUS, previous_value);
      if (data[i][KWS306L_IDX_RELAY_STATUS] != 0)
      {
        poll_phase = POLL_R_POWER;
        break;
      }
      set_smart_idle_values(i);
#endif
      poll_phase = POLL_R_PARAMS;
      break;
    }

#ifdef KWS306L_SMART_SCAN
    case POLL_R_POWER:
    {
      if (requested)
        return;
      requested = true;
      byte i = poll_addr;
      int previous_value = data[i][KWS306L_IDX_ACTIVE_POWER_TOTAL];
      if (!read_int(i, KWS306L_IDX_ACTIVE_POWER_TOTAL))
      {
        set_online(i, false);
        poll_addr++;
        poll_phase = POLL_R_METER;
        break;
      }
      if (params_settings[i][KWS306L_IDX_ACTIVE_POWER_TOTAL] != 0)
        process_value(i, KWS306L_IDX_ACTIVE_POWER_TOTAL);
      update_smart_scan_state(i, KWS306L_IDX_ACTIVE_POWER_TOTAL, previous_value);
      poll_phase = POLL_R_PARAMS;
      break;
    }
#else
    case POLL_R_POWER:
      poll_phase = POLL_R_PARAMS;
      break;
#endif

    case POLL_R_PARAMS:
    {
      byte i = poll_addr;
      for (; poll_param < KWS306L_PARAM_CNT; poll_param++)
      {
        byte j = poll_param;
        if (KWS306L_data_params[j].param_type != KWS306L_TYPE_R || !periodic_param_due(i, j))
          continue;
#ifdef KWS306L_SMART_SCAN
        if (j == KWS306L_IDX_ACTIVE_POWER_TOTAL || !should_read_smart_param(i, j))
          continue;
#endif
        if (!params_settings[i][j])
          continue;
        if (requested)
          return;
        requested = true;
        int previous_value = data[i][j];
        if (read_int(i, j))
        {
          poll_ok = true;
          process_value(i, j);
#ifdef KWS306L_SMART_SCAN
          update_smart_scan_state(i, j, previous_value);
#endif
        }
        else
        {
          poll_fail = true;
#ifdef KWS306L_SMART_SCAN
          set_online(i, false);
          break;
#endif
        }
      }
#ifndef KWS306L_SMART_SCAN
      if (poll_ok)
        set_online(i, true);
      else if (poll_fail)
        set_online(i, false);
#endif
      poll_addr++;
      poll_phase = POLL_R_METER;
      break;
    }

    case POLL_ONLINE_START:
      poll_phase = POLL_PROBE;
      if (chech_offline_cnt == 0 && can_check)
      {
        chech_offline_cnt = chech_offline_period;
        poll_addr = 0;
        poll_phase = POLL_ONLINE;
      }
      break;

    case POLL_ONLINE:
      for (; poll_addr < addr_cnt; poll_addr++)
      {
        byte i = poll_addr;
#ifdef ENABLE_ADAPTIVE_METER_POLL
        if (!is_online[i] || !addr_list[i])
          continue;
#endif
        if (requested)
          return;
        requested = true;
        set_online(i, read_int(i, chech_offline_by_param));
      }
      if (read_cnt < chech_offline_period)
        read_cnt = chech_offline_period;
      poll_phase = POLL_PROBE;
      break;

    case POLL_PROBE:
#ifdef ENABLE_ADAPTIVE_METER_POLL
      // Обычное чтение сбрасывает chech_offline_cnt. Возврат прибора проверяем отдельно.
      if (is_init && can_check)
      {
        if (requested)
          return;
        const uint32_t period_ms = (uint32_t)chech_offline_period * (1000 / T_PERIOD);
        byte i = offline_poll.nextDue(millis(), period_ms, addr_cnt, is_online, [this](byte index) {
          return addr_list[index] != 0;
        });
        if (i < addr_cnt)
          set_online(i, read_int(i, chech_offline_by_param));
      }
#endif
      poll_phase = POLL_PUBLISH;
      break;

    case POLL_PUBLISH:
      if (has_addr_send && has_new_offline)
      {
        for (byte i = 0; i < addr_cnt; i++)
        {
          if (is_online[i] == false)
          {
            for (byte j = 0; j < KWS306L_PARAM_CNT; j++)
            {
              if (params_settings[i][j] == 3 && data[i][j] != data_send_data[i][j])
              {
                data_send_data[i][j] = data[i][j];
                if (!out_addr.empty()) pub_value_retained(out_addr.text() + "." + String(i) + "." + String(j), data[i][j] * KWS306L_data_params[j].koef);
              }
            }
          }
        }
      }
      poll_phase = POLL_START;
      return;
    }
  }
}

String KWS306LModel::getLocalValue(String addr)
{
  if (!addr.startsWith(url + ".") || !addr_cnt)
    return "";
  const size_t start = url.length() + 1;
  const int dot = addr.indexOf('.', start);
  byte addr_index, param_index;
  if (dot < 0)
    return "";
  if (addr.substring(start, dot) == "online") {
    if (!parseByteField(addr, dot + 1, addr.length(), addr_cnt - 1, addr_index))
      return "";
    return is_online[addr_index] ? "255" : "0";
  }
  if (!parseByteField(addr, start, dot, addr_cnt - 1, addr_index))
    return "";
  if (addr.substring(dot + 1) == "online")
    return is_online[addr_index] ? "255" : "0";
  if (!parseByteField(addr, dot + 1, addr.length(), KWS306L_PARAM_CNT - 1, param_index))
    return "";
  if (param_index == KWS306L_IDX_RELAY_STATUS)
    return data[addr_index][param_index] != 0 ? "255" : "0";
  return String(data[addr_index][param_index] * KWS306L_data_params[param_index].koef);
}

bool KWS306LModel::socketValuesPage(JsonDocument &root, size_t page)
{
  const size_t columns = KWS306L_PARAM_CNT + 1;
  if (page / columns >= addr_cnt) return false;
  const byte i = page / columns;
  const int j = int(page % columns) - 1;
  if (j == -1) {
    root["title"] = "Online";
    root["type"] = "in.digital";
    root["code"] = url + ".online." + String(i);
    root["val"] = is_online[i] ? "255" : "0";
  }
  else {
    const auto *param = &KWS306L_data_params[j];
    const bool writable = param->param_type == KWS306L_TYPE_RW;
    if (param->param_type == KWS306L_TYPE_W ||
        (!writable && !params_settings[i][j] && chech_offline_by_param != j)) return true;
    const bool relay = j == KWS306L_IDX_RELAY_STATUS;
    root["title"] = param->name;
    root["code"] = url + (writable ? ".write." : ".") + String(i) + "." + String(j);
    if (relay) {
      root["type"] = "out.digital";
      root["val"] = data[i][j] ? "255" : "0";
    }
    else {
      root["type"] = writable ? "out.analog" : "in.analog";
      // Keep the two decimal places used by the previous table.
      root["val"] = serialized(String(data[i][j] * param->koef));
      root["unit"] = param->unit;
      root["koef"] = serialized(String(param->koef));
    }
  }
  root["column"] = i;
  root["row"] = j;
  return true;
}

void KWS306LModel::dataIn(const String &addr, const String &input)
{
  if (addr == addr_send)
  {
    for (byte i = 0; i < addr_cnt; i++)
    {
      for (byte j = 0; j < KWS306L_PARAM_CNT; j++)
      {
        if (params_settings[i][j] == 3 && data[i][j] != data_send_data[i][j])
        {
          data_send_data[i][j] = data[i][j];
          if (!out_addr.empty()) pub_value(out_addr.text() + "." + String(i) + "." + String(j), data[i][j] * KWS306L_data_params[j].koef);
        }
      }
    }
  }

  // Handle W (write-only) command buttons
  // Format: kws306l.cmd.<addr_index>.<param_index>
  String cmd_prefix = url + ".cmd.";
  String local_cmd_prefix = "l" + cmd_prefix;
  if (addr.startsWith(cmd_prefix) || addr.startsWith(local_cmd_prefix))
  {
    String val = input;
    val.trim();
    if (val != "1" && val != "255") return;
    String cmd_addr = addr.substring(addr.startsWith(local_cmd_prefix) ? local_cmd_prefix.length() : cmd_prefix.length());
    int dot_pos = cmd_addr.indexOf('.');
    if (dot_pos > 0)
    {
      byte addr_index, param_index;
      if (addr_cnt && parseByteField(cmd_addr, 0, dot_pos, addr_cnt - 1, addr_index) &&
          parseByteField(cmd_addr, dot_pos + 1, cmd_addr.length(), KWS306L_PARAM_CNT - 1, param_index))
      {
        if (KWS306L_data_params[param_index].param_type == KWS306L_TYPE_W)
        {
          if (write_command(addr_index, param_index))
          {
            to_debug(2, "KWS-306L command executed:", KWS306L_data_params[param_index].name);
          }
        }
      }
    }
  }

  // Handle RW (read/write) parameter updates
  // Format: kws306l.write.<addr_index>.<param_index>
  String write_prefix = url + ".write.";
  String local_write_prefix = "l" + write_prefix;
  if (addr.startsWith(write_prefix) || addr.startsWith(local_write_prefix))
  {
    String write_addr = addr.substring(addr.startsWith(local_write_prefix) ? local_write_prefix.length() : write_prefix.length());
    int dot_pos = write_addr.indexOf('.');
    if (dot_pos > 0)
    {
      byte addr_index, param_index;
      if (addr_cnt && parseByteField(write_addr, 0, dot_pos, addr_cnt - 1, addr_index) &&
          parseByteField(write_addr, dot_pos + 1, write_addr.length(), KWS306L_PARAM_CNT - 1, param_index) &&
          publishing_register != ((addr_index << 8) | param_index))
      {
        if (KWS306L_data_params[param_index].param_type == KWS306L_TYPE_RW)
        {
          // Convert value from engineering units to raw
          String val = input;
          val.trim();
          char *end;
          float eng_value = strtof(val.c_str(), &end);
          if (!val.length() || end != val.c_str() + val.length() || !isfinite(eng_value) || eng_value < 0)
            return;
          float raw = eng_value / KWS306L_data_params[param_index].koef;
          if (!isfinite(raw) || raw > UINT16_MAX)
            return;
          if (param_index == KWS306L_IDX_RELAY_STATUS && eng_value != 0 && eng_value != 1 && eng_value != 255)
            return;
          uint16_t raw_value = param_index == KWS306L_IDX_RELAY_STATUS ? (eng_value != 0) : (uint16_t)raw;
          if (write_single_register(addr_index, param_index, raw_value))
          {
            to_debug(2, "KWS-306L RW parameter written:", KWS306L_data_params[param_index].name);
            // Update local data
            data[addr_index][param_index] = raw_value;
            data_send_local_data[addr_index][param_index] = raw_value;
            String echo_addr = url + ".write." + String(addr_index) + "." + String(param_index);
            const uint16_t previous = publishing_register;
            publishing_register = (addr_index << 8) | param_index;
            if (param_index == KWS306L_IDX_RELAY_STATUS)
              ModelSetLocalStart(echo_addr, raw_value != 0 ? "1" : "0");
            else
              ModelSetLocalStart(echo_addr, eng_value);
            publishing_register = previous;
          }
        }
      }
    }
  }
}

void KWS306L_Model_init()
{
  addModel(new KWS306LModel());
}

void KWS306LModel::haDiscovery(bool remove)
{
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!out_addr.text().startsWith("m"))
    return;
  String topic = out_addr.text().substring(1);
  for (byte i = 0; i < addr_cnt; i++)
  {
    for (byte j = 0; j < KWS306L_PARAM_CNT; j++)
    {
      if (params_settings[i][j] == 0 || KWS306L_data_params[j].param_type == KWS306L_TYPE_W)
        continue;
      String objectId = "kws_" + String(addr_list[i]) + "_" + String(j);
      if (remove)
      {
        haDiscoveryRemove("sensor", objectId);
        continue;
      }
      DynamicJsonDocument discovery(768);
      discovery["name"] = "KWS " + String(addr_list[i]) + " " + KWS306L_data_params[j].name;
      discovery["state_topic"] = topic + "." + String(i) + "." + String(j);
      discovery["availability_topic"] = topic + ".online." + String(i);
      discovery["payload_available"] = "255";
      discovery["payload_not_available"] = "0";
      discovery["unit_of_measurement"] = KWS306L_data_params[j].unit;
      discovery["state_class"] = (j >= 23 && j <= 26) ? "total_increasing" : "measurement";
      if (j <= 2) discovery["device_class"] = "voltage";
      else if (j <= 5) discovery["device_class"] = "current";
      else if (j <= 17) discovery["device_class"] = "power";
      else if (j == 22) discovery["device_class"] = "frequency";
      else if (j >= 23 && j <= 26) discovery["device_class"] = "energy";
      discovery["my_home_code"] = url + "." + String(i) + "." + String(j);
      discovery["my_home_parent"] = url + "." + String(i);
      haDiscoveryPublish("sensor", objectId, discovery,
                         "kws_" + String(addr_list[i]), "KWS " + String(addr_list[i]));
    }
  }
#endif
}
