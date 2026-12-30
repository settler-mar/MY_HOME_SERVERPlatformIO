
/**
 * tac11xx module.  TAC-11XX series RS-485 meter.
 *
 * Dependencies: HA_DISCOVERY, MQTT_CLIENT, RS485_SHARED_BUS, TAC11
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

#ifndef TAC11xx_BAUDRATE
#define TAC11xx_BAUDRATE 9600
#endif
#ifndef TAC11xx_RX_PIN
#define TAC11xx_RX_PIN 16
#endif
#ifndef TAC11xx_TX_PIN
#define TAC11xx_TX_PIN 17
#endif
#ifndef TAC11xx_READ_PERIOD
#define TAC11xx_READ_PERIOD 30
#endif

#define TAC11xx_GET_INT 0x03
#define TAC11xx_WRITE_SINGLE 0x06

#define TAC11XX_DEVICE_TAC 0
#define TAC11XX_DEVICE_KWS303L 1

#define TAC11xx_addr_voltage {0x00, 0x00, 0x00, 0x02}
#define TAC11xx_addr_current {0x00, 0x06, 0x00, 0x02}
#define TAC11xx_addr_active_power {0x00, 0x0C, 0x00, 0x02}
#define TAC11xx_addr_reactive_power {0x00, 0x12, 0x00, 0x02}
#define TAC11xx_addr_apparent_power {0x00, 0x18, 0x00, 0x02}
#define TAC11xx_addr_frequency {0x00, 0x2A, 0x00, 0x01}
#define TAC11xx_addr_active_power_demand {0x00, 0x66, 0x00, 0x02}
#define TAC11xx_addr_reactive_power_demand {0x00, 0x68, 0x00, 0x02}
#define TAC11xx_addr_apparent_power_demand {0x00, 0x6A, 0x00, 0x02}
#define TAC11xx_addr_current_demand {0x00, 0x6C, 0x00, 0x02}
#define TAC11xx_addr_import_active_power_demand {0x00, 0x74, 0x00, 0x02}
#define TAC11xx_addr_export_active_power_demand {0x00, 0x76, 0x00, 0x02}
#define TAC11xx_addr_total_import_active_energy {0x04, 0x00, 0x00, 0x02}
#define TAC11xx_addr_total_export_active_energy {0x04, 0x02, 0x00, 0x02}
#define TAC11xx_addr_total_active_energy {0x04, 0x04, 0x00, 0x02}
#define TAC11xx_addr_total_import_reactive_energy {0x04, 0x06, 0x00, 0x02}
#define TAC11xx_addr_total_export_reactive_energy {0x04, 0x08, 0x00, 0x02}
#define TAC11xx_addr_total_reactive_energy {0x04, 0x0A, 0x00, 0x02}

#define TAC11xx_koef_voltage 0.01
#define TAC11xx_koef_current 0.001
#define TAC11xx_koef_active_power 0.001
#define TAC11xx_koef_reactive_power 0.001
#define TAC11xx_koef_apparent_power 0.001
#define TAC11xx_koef_frequency 0.01
#define TAC11xx_koef_active_power_demand 0.001
#define TAC11xx_koef_reactive_power_demand 0.001
#define TAC11xx_koef_apparent_power_demand 0.001
#define TAC11xx_koef_current_demand 0.001
#define TAC11xx_koef_import_active_power_demand 0.001
#define TAC11xx_koef_export_active_power_demand 0.001
#define TAC11xx_koef_total_import_active_energy 0.01
#define TAC11xx_koef_total_export_active_energy 0.01
#define TAC11xx_koef_total_active_energy 0.01
#define TAC11xx_koef_total_import_reactive_energy 0.01
#define TAC11xx_koef_total_export_reactive_energy 0.01
#define TAC11xx_koef_total_reactive_energy 0.01

#define TAC11xx_unit_voltage "V"
#define TAC11xx_unit_current "A"
#define TAC11xx_unit_active_power "kW"
#define TAC11xx_unit_reactive_power "kVAR"
#define TAC11xx_unit_apparent_power "kVA"
#define TAC11xx_unit_frequency "Hz"
#define TAC11xx_unit_active_power_demand "kW"
#define TAC11xx_unit_reactive_power_demand "kVAR"
#define TAC11xx_unit_apparent_power_demand "kVA"
#define TAC11xx_unit_current_demand "A"
#define TAC11xx_unit_import_active_power_demand "kW"
#define TAC11xx_unit_export_active_power_demand "kW"
#define TAC11xx_unit_total_import_active_energy "kWh"
#define TAC11xx_unit_total_export_active_energy "kWh"
#define TAC11xx_unit_total_active_energy "kWh"
#define TAC11xx_unit_total_import_reactive_energy "kVARh"
#define TAC11xx_unit_total_export_reactive_energy "kVARh"
#define TAC11xx_unit_total_reactive_energy "kVARh"

struct TAC11xx_data_params_struct
{
  const char *name;
  byte addr[4];
  float koef;
  const char *unit;
};

TAC11xx_data_params_struct TAC11xx_data_params[] = {
    {"Voltage", TAC11xx_addr_voltage, TAC11xx_koef_voltage, TAC11xx_unit_voltage},
    {"Current", TAC11xx_addr_current, TAC11xx_koef_current, TAC11xx_unit_current},
    {"Active Power", TAC11xx_addr_active_power, TAC11xx_koef_active_power, TAC11xx_unit_active_power},
    {"Reactive Power", TAC11xx_addr_reactive_power, TAC11xx_koef_reactive_power, TAC11xx_unit_reactive_power},
    {"Apparent Power", TAC11xx_addr_apparent_power, TAC11xx_koef_apparent_power, TAC11xx_unit_apparent_power},
    {"Frequency", TAC11xx_addr_frequency, TAC11xx_koef_frequency, TAC11xx_unit_frequency},
    {"Active Power Demand", TAC11xx_addr_active_power_demand, TAC11xx_koef_active_power_demand, TAC11xx_unit_active_power_demand},
    {"Reactive Power Demand", TAC11xx_addr_reactive_power_demand, TAC11xx_koef_reactive_power_demand, TAC11xx_unit_reactive_power_demand},
    {"Apparent Power Demand", TAC11xx_addr_apparent_power_demand, TAC11xx_koef_apparent_power_demand, TAC11xx_unit_apparent_power_demand},
    {"Current Demand", TAC11xx_addr_current_demand, TAC11xx_koef_current_demand, TAC11xx_unit_current_demand},
    {"Import Active Power Demand", TAC11xx_addr_import_active_power_demand, TAC11xx_koef_import_active_power_demand, TAC11xx_unit_import_active_power_demand},
    {"Export Active Power Demand", TAC11xx_addr_export_active_power_demand, TAC11xx_koef_export_active_power_demand, TAC11xx_unit_export_active_power_demand},
    {"Total Import Active Energy", TAC11xx_addr_total_import_active_energy, TAC11xx_koef_total_import_active_energy, TAC11xx_unit_total_import_active_energy},
    {"Total Export Active Energy", TAC11xx_addr_total_export_active_energy, TAC11xx_koef_total_export_active_energy, TAC11xx_unit_total_export_active_energy},
    {"Total Active Energy", TAC11xx_addr_total_active_energy, TAC11xx_koef_total_active_energy, TAC11xx_unit_total_active_energy},
    {"Total Import Reactive Energy", TAC11xx_addr_total_import_reactive_energy, TAC11xx_koef_total_import_reactive_energy, TAC11xx_unit_total_import_reactive_energy},
    {"Total Export Reactive Energy", TAC11xx_addr_total_export_reactive_energy, TAC11xx_koef_total_export_reactive_energy, TAC11xx_unit_total_export_reactive_energy},
    {"Total Reactive Energy", TAC11xx_addr_total_reactive_energy, TAC11xx_koef_total_reactive_energy, TAC11xx_unit_total_reactive_energy},
    {"Relay", {0x00, 0x00, 0x00, 0x01}, 1.0, ""},
    {"Power Factor", {0x00, 0x00, 0x00, 0x01}, 1.0, ""},
    {"Temperature", {0x00, 0x00, 0x00, 0x01}, 1.0, "C"},
    {"Runtime", {0x00, 0x00, 0x00, 0x01}, 1.0, "min"},
    {"Alarm Status", {0x00, 0x00, 0x00, 0x01}, 1.0, ""}};

#define TAC11xx_PARAM_CNT (sizeof(TAC11xx_data_params) / sizeof(TAC11xx_data_params[0]))
#define TAC11xx_CURRENT_PARAM 1
#define TAC11xx_ACTIVE_POWER_PARAM 2
#define TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM 14
#define TAC11xx_RELAY_PARAM 18
#define TAC11xx_POWER_FACTOR_PARAM 19
#define TAC11xx_TEMPERATURE_PARAM 20
#define TAC11xx_RUNTIME_PARAM 21
#define TAC11xx_ALARM_STATUS_PARAM 22
#define TAC11xx_PARAM_MODE_REALTIME 1
#define TAC11xx_PARAM_MODE_LOCAL 2
#define TAC11xx_PARAM_MODE_COMMAND 3
#define TAC11xx_PARAM_MODE_20_CYCLES 4
#define TAC11xx_PARAM_MODE_60_CYCLES 5

#ifndef TAC11xx_SLOW_PARAM_CYCLES
#define TAC11xx_SLOW_PARAM_CYCLES 1UL
#endif
#ifndef TAC11xx_AUX_PARAM_CYCLES
#define TAC11xx_AUX_PARAM_CYCLES 1UL
#endif

byte TAC11xx_default_param_setting(bool enabled, byte param_index)
{
  if (!enabled)
    return 0;
#ifdef TAC11xx_AUX_PARAM_MASK
  if ((TAC11xx_AUX_PARAM_MASK & (1UL << param_index)) != 0)
    return TAC11xx_PARAM_MODE_60_CYCLES;
#endif
#ifdef TAC11xx_SLOW_PARAM_MASK
  if ((TAC11xx_SLOW_PARAM_MASK & (1UL << param_index)) != 0)
    return TAC11xx_PARAM_MODE_20_CYCLES;
#endif
  return TAC11xx_PARAM_MODE_REALTIME;
}

#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
#ifndef TAC11xx_SMART_IDLE_ENERGY_PERIOD_MS
#define TAC11xx_SMART_IDLE_ENERGY_PERIOD_MS 60000UL
#endif
#ifndef TAC11xx_SMART_IDLE_POWER_RAW
#define TAC11xx_SMART_IDLE_POWER_RAW 0
#endif
#ifdef TAC11xx_SMART_KWS_SCAN
const byte KWS303L_scan_order[] = {
    TAC11xx_RELAY_PARAM,
    TAC11xx_ACTIVE_POWER_PARAM,
    0,
    TAC11xx_CURRENT_PARAM,
    TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM,
    5,
    TAC11xx_POWER_FACTOR_PARAM,
    TAC11xx_TEMPERATURE_PARAM,
    TAC11xx_RUNTIME_PARAM,
    TAC11xx_ALARM_STATUS_PARAM};
#endif
#ifdef TAC11xx_SMART_TAC_SCAN
const byte TAC11xx_scan_order[] = {
    TAC11xx_ACTIVE_POWER_PARAM,
    0,
    TAC11xx_CURRENT_PARAM,
    3,
    4,
    5,
    6,
    7,
    8,
    9,
    10,
    11,
    TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM,
    12,
    13,
    15,
    16,
    17};
#endif
#endif

TAC11xx_data_params_struct KWS303L_voltage = {"Voltage", {0x00, 0x0E, 0x00, 0x01}, 0.01, "V"};
TAC11xx_data_params_struct KWS303L_current = {"Current", {0x00, 0x11, 0x00, 0x02}, 0.001, "A"};
TAC11xx_data_params_struct KWS303L_active_power = {"Active Power", {0x00, 0x19, 0x00, 0x02}, 0.1, "W"};
TAC11xx_data_params_struct KWS303L_power_factor = {"Power Factor", {0x00, 0x30, 0x00, 0x01}, 0.001, ""};
TAC11xx_data_params_struct KWS303L_frequency = {"Frequency", {0x00, 0x33, 0x00, 0x01}, 0.01, "Hz"};
TAC11xx_data_params_struct KWS303L_active_energy = {"Total Active Energy", {0x00, 0x36, 0x00, 0x02}, 0.01, "kWh"};
TAC11xx_data_params_struct KWS303L_temperature = {"Temperature", {0x00, 0x3C, 0x00, 0x01}, 1.0, "C"};
TAC11xx_data_params_struct KWS303L_runtime = {"Runtime", {0x00, 0x3D, 0x00, 0x01}, 1.0, "min"};
TAC11xx_data_params_struct KWS303L_alarm_status = {"Alarm Status", {0x00, 0x3E, 0x00, 0x01}, 1.0, ""};
TAC11xx_data_params_struct KWS303L_relay = {"Relay", {0x00, 0x3F, 0x00, 0x01}, 1.0, ""};

TAC11xx_data_params_struct *TAC11xx_get_param(byte device_type, byte param_index)
{
  if (param_index >= TAC11xx_PARAM_CNT)
    return nullptr;
  if (device_type == TAC11XX_DEVICE_TAC)
  {
    if (param_index >= TAC11xx_RELAY_PARAM)
      return nullptr;
    return &TAC11xx_data_params[param_index];
  }
  if (device_type != TAC11XX_DEVICE_KWS303L)
    return nullptr;

  switch (param_index)
  {
  case 0:
    return &KWS303L_voltage;
  case 1:
    return &KWS303L_current;
  case 2:
    return &KWS303L_active_power;
  case 5:
    return &KWS303L_frequency;
  case TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM:
    return &KWS303L_active_energy;
  case TAC11xx_RELAY_PARAM:
    return &KWS303L_relay;
  case TAC11xx_POWER_FACTOR_PARAM:
    return &KWS303L_power_factor;
  case TAC11xx_TEMPERATURE_PARAM:
    return &KWS303L_temperature;
  case TAC11xx_RUNTIME_PARAM:
    return &KWS303L_runtime;
  case TAC11xx_ALARM_STATUS_PARAM:
    return &KWS303L_alarm_status;
  default:
    return nullptr;
  }
}

const char *TAC11xx_device_name(byte device_type)
{
  return device_type == TAC11XX_DEVICE_KWS303L ? "KWS-303L" : "TAC11xx";
}

class TACModel : public BaseModule
{

public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override;
#endif
  TACModel();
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
  byte slot_owner[TAC11xx_MAX_CNT] = {};
  bool slot_error = false;
#endif
  bool readSettings(JsonDocument &root);
  void writeSettings(JsonDocument &root);

  uint16_t calculateCRC(uint8_t *data, uint8_t length);
  bool check_crc(uint8_t *data, uint8_t length);
  void send_request(byte addr, byte func, byte *data, byte length);
  bool read_int(byte addr_index, byte param_index);
  bool read_next_param();
  bool read_offline_param();
  void process_value(byte addr_index, byte param_index, TAC11xx_data_params_struct *param);
  bool periodic_param_due(byte addr_index, byte param_index, bool shared);
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
  bool shared_param(byte addr_index, byte param_index);
  byte shared_param_source(byte addr_index, byte param_index);
  void process_shared_value(byte addr_index, byte param_index);
#endif
#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
  bool smart_scan_enabled(byte addr_index);
  byte scan_param_index(byte addr_index, byte scan_index);
  bool should_read_smart_param(byte addr_index, byte param_index);
  void update_smart_scan_state(byte addr_index, byte param_index, int previous_value);
  void set_smart_idle_values(byte addr_index);
#endif
  bool write_relay(byte addr_index, bool state);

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
  byte addr_list[TAC11xx_MAX_CNT];
  byte device_type[TAC11xx_MAX_CNT];
  byte addr_cnt = 0;
  byte publishing_relay = 255;
  byte params_settings[TAC11xx_MAX_CNT][TAC11xx_PARAM_CNT];
  int data[TAC11xx_MAX_CNT][TAC11xx_PARAM_CNT];
  int data_send_data[TAC11xx_MAX_CNT][TAC11xx_PARAM_CNT];
  int data_send_local_data[TAC11xx_MAX_CNT][TAC11xx_PARAM_CNT];
  bool is_online[TAC11xx_MAX_CNT];
  int is_online_send[TAC11xx_MAX_CNT];
  byte offline_counter[TAC11xx_MAX_CNT];
#ifdef ENABLE_ADAPTIVE_METER_POLL
  MeterRetryList<TAC11xx_MAX_CNT> offline_poll;
#endif
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
  byte shared_group[TAC11xx_MAX_CNT];
  uint32_t shared_failed_param_mask[TAC11xx_MAX_CNT];
#endif
#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
  bool smart_relay_known[TAC11xx_MAX_CNT];
  bool smart_power_known[TAC11xx_MAX_CNT];
  bool smart_energy_due[TAC11xx_MAX_CNT];
  uint32_t smart_last_energy_read_ms[TAC11xx_MAX_CNT];
#endif
  byte try_offline_check = 3;

  SignalAddress out_addr;

  int read_period = TAC11xx_READ_PERIOD;
  byte chech_offline_by_param = 0;
  byte chech_offline_period = T_PERIOD / 2;

  byte read_addr_index = 0;
  byte read_param_index = 0;
#ifndef ENABLE_ADAPTIVE_METER_POLL
  byte offline_addr_index = 0;
#endif
  bool read_cycle_complete = false;
  bool read_offline_first = false;
  uint32_t read_cycle_count = 0;
  uint32_t next_read_ms = 0;
#ifndef ENABLE_ADAPTIVE_METER_POLL
  uint32_t next_offline_check_ms = 0;
#endif

  bool has_addr_send = false;
  SignalAddress addr_send = "ltac11xx.send";
  bool has_new_offline = false;
};

void TACModel::reset_meter(byte i)
{
  is_online[i] = false;
  is_online_send[i] = 0;
  offline_counter[i] = 0;
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
  shared_failed_param_mask[i] = 0;
#endif
#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
  smart_relay_known[i] = false;
  smart_power_known[i] = false;
  smart_energy_due[i] = true;
  smart_last_energy_read_ms[i] = 0;
#endif

  for (int j = 0; j < TAC11xx_PARAM_CNT; j++)
  {
    data[i][j] = 0;
    // sentinel: force first publish even when sensor reads 0
    data_send_data[i][j] = INT32_MIN;
    data_send_local_data[i][j] = INT32_MIN;
  }
}

TACModel::TACModel()
{
  to_debug(2, "Power meters model created");
  name = "Power meters";
  url = "tac11xx";
#ifdef TAC11xx_DEFAULT_OUT_ADDR
  out_addr = TAC11xx_DEFAULT_OUT_ADDR;
#endif
  configJson();
  for (int i = 0; i < TAC11xx_MAX_CNT; i++)
  {
    addr_list[i] = i;
    device_type[i] = TAC11XX_DEVICE_TAC;
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
    shared_group[i] = 0;
#endif
    reset_meter(i);
    for (int j = 0; j < TAC11xx_PARAM_CNT; j++)
      params_settings[i][j] = 1;
  }

#if defined(TAC11xx_DEFAULT_ADDRS) && defined(TAC11xx_DEFAULT_PARAM_MASKS)
  const byte defaultAddr[] = TAC11xx_DEFAULT_ADDRS;
  const uint32_t defaultParamMask[] = TAC11xx_DEFAULT_PARAM_MASKS;
#ifdef TAC11xx_DEFAULT_TYPES
  const byte defaultType[] = TAC11xx_DEFAULT_TYPES;
#endif
  addr_cnt = min((size_t)TAC11xx_MAX_CNT, sizeof(defaultAddr) / sizeof(defaultAddr[0]));
  for (byte i = 0; i < addr_cnt; i++)
  {
    addr_list[i] = defaultAddr[i];
#ifdef TAC11xx_DEFAULT_TYPES
    if (i < sizeof(defaultType) / sizeof(defaultType[0]))
      device_type[i] = defaultType[i];
#endif
    for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
      params_settings[i][j] = TAC11xx_default_param_setting((defaultParamMask[i] & (1UL << j)) != 0, j);
  }
#endif

#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
  const byte defaultSharedGroup[] = TAC11xx_DEFAULT_SHARED_GROUPS;
  for (byte i = 0; i < addr_cnt && i < sizeof(defaultSharedGroup) / sizeof(defaultSharedGroup[0]); i++)
    shared_group[i] = defaultSharedGroup[i];
#endif

#ifdef RS485_SHARED_BUS
  rs485SharedBus.begin(TAC11xx_SERIAL, TAC11xx_BAUDRATE, TAC11xx_RX_PIN, TAC11xx_TX_PIN);
#else
  TAC11xx_SERIAL.begin(TAC11xx_BAUDRATE, SERIAL_8N1, TAC11xx_RX_PIN, TAC11xx_TX_PIN);
#endif
#ifdef TAC11xx_DE_PIN
  pinMode(TAC11xx_DE_PIN, OUTPUT);
  digitalWrite(TAC11xx_DE_PIN, LOW);
#endif
  if (!TAC11xx_SERIAL)
  {
    to_debug(2, "Serial TACxxx failed to start");
  }
  else
  {
    to_debug(2, "Serial TACxxx started");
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
  mqttRequestTopics();
  test_has_addr_send();
}

#ifdef MQTT_CLIENT
void TACModel::collectMqtt(MqttTopicSet &out)
{
  if (!out_addr.mqtt())
    return;
  for (byte i = 0; i < addr_cnt; i++)
  {
    if (device_type[i] != TAC11XX_DEVICE_KWS303L) continue;
    char suffix[20];
    int length = snprintf(suffix, sizeof(suffix), "/%u/relay/set", (unsigned)i);
    if (length < 0 || length >= (int)sizeof(suffix)) {
      out.fail();
      return;
    }
    out.add(out_addr, suffix);
  }
}
#endif

void TACModel::test_has_addr_send()
{
  for (byte i = 0; i < TAC11xx_PARAM_CNT; i++)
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

bool TACModel::configJson()
{
  tryLoad("TACxxx page", baseJson, JSON, 8704);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  JsonObject types = JSON.createNestedObject("types");
  {
    JsonArray item_type = types.createNestedArray("tac");
    {
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "addr";
        item["name"] = "addr";
        item["width"] = "60px";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "select";
        item["title"] = "Device";
        item["name"] = "device_type";
        JsonObject variant = item.createNestedObject("variant");
        variant[String(TAC11XX_DEVICE_TAC)] = "TAC11xx";
        variant[String(TAC11XX_DEVICE_KWS303L)] = "KWS-303L";
      }
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "select";
        item["title"] = "Group";
        item["name"] = "group";
        JsonObject variant = item.createNestedObject("variant");
        variant["0"] = "No group";
        variant["1"] = "1";
        variant["2"] = "2";
        variant["3"] = "3";
      }
#endif
      for (byte i = 0; i < TAC11xx_PARAM_CNT; i++)
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "select";
        item["title"] = TAC11xx_data_params[i].name;
        item["name"] = "param_" + String(i);
        byte device_mask = 0;
        if (TAC11xx_get_param(TAC11XX_DEVICE_TAC, i) != nullptr)
          device_mask |= 1 << TAC11XX_DEVICE_TAC;
        if (TAC11xx_get_param(TAC11XX_DEVICE_KWS303L, i) != nullptr)
          device_mask |= 1 << TAC11XX_DEVICE_KWS303L;
        item["device_mask"] = device_mask;
        JsonObject variant = item.createNestedObject("variant");
        variant["0"] = "OFF";
        variant["1"] = "Real time";
        variant["2"] = "Only local";
        variant["3"] = "by command";
        variant["4"] = "Real time / 20 cycles";
        variant["5"] = "Real time / 60 cycles";
      }
    }
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "hidden";
    data["title"] = "";
    data["name"] = "url";
  }
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Group polling";
    data["name"] = "group_help";
  }
#endif
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "multiinput";
    data["title"] = "Meter parameters";
    data["name"] = "tac";
    data["class_name"] = "vertical";
    data["maxLine"] = TAC11xx_MAX_CNT;
    data["minLine"] = 1;
    data["subtype"] = "tac";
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
    for (byte i = 0; i < TAC11xx_PARAM_CNT; i++)
    {
      variant[String(i)] = TAC11xx_data_params[i].name;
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

#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485)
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

bool TACModel::load()
{
  tryLoad("Power meters load config", "/config/" + url + ".json", root, 32768);

  return readSettings(root);
}

bool TACModel::readSettings(JsonDocument &root)
{
#ifdef LOCAL_ADDRESS_ID
  // Пустой объект сохраняет настройки профиля.
  if (!root.containsKey("tac")) return root.is<JsonObject>() && root.size() == 0;
#endif
  if (root.containsKey("tac"))
  {
    JsonArray tac_params = root["tac"];
    if (tac_params.isNull() || tac_params.size() > TAC11xx_MAX_CNT) return false;
    byte occupied[31] = {};
    for (JsonObjectConst row : tac_params)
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
    byte order[TAC11xx_MAX_CNT];
    if (!loadMeterSlots(root, tac_params, slot_owner, order)) return false;
#endif
    addr_cnt = min((size_t)TAC11xx_MAX_CNT, tac_params.size());
    bool legacy_config = false;
    bool migrate_poll_periods = (root["config_version"] | 0) < 5;
    for (byte i = 0; i < addr_cnt; i++)
    {
#ifdef LOCAL_ADDRESS_ID
      JsonObject item = tac_params[order[i]];
#else
      JsonObject item = tac_params[i];
#endif
      addr_list[i] = item["addr"];
      if (item.containsKey("device_type"))
      {
        device_type[i] = item["device_type"];
        if (device_type[i] > TAC11XX_DEVICE_KWS303L)
          device_type[i] = TAC11XX_DEVICE_TAC;
      }
      else
      {
        device_type[i] = TAC11XX_DEVICE_TAC;
        legacy_config = true;
      }
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
      if (item.containsKey("group"))
      {
        shared_group[i] = item["group"];
        if (shared_group[i] > 3)
          shared_group[i] = 0;
      }
#endif
      for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
      {
        params_settings[i][j] = item["param_" + String(j)];
        if (migrate_poll_periods && params_settings[i][j] == TAC11xx_PARAM_MODE_REALTIME)
        {
          byte migrated = TAC11xx_default_param_setting(true, j);
          if (migrated != params_settings[i][j])
          {
            params_settings[i][j] = migrated;
            need_save = true;
          }
        }
      }
#ifdef TAC11xx_REQUIRE_TOTAL_ACTIVE_ENERGY
      if (params_settings[i][TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM] == 0)
      {
        params_settings[i][TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM] = 1;
        need_save = true;
      }
#endif
    }

#if defined(TAC11xx_DEFAULT_ADDRS) && defined(TAC11xx_DEFAULT_PARAM_MASKS) && defined(TAC11xx_DEFAULT_TYPES)
    if (legacy_config)
    {
      const byte defaultAddr[] = TAC11xx_DEFAULT_ADDRS;
      const byte defaultType[] = TAC11xx_DEFAULT_TYPES;
      const uint32_t defaultParamMask[] = TAC11xx_DEFAULT_PARAM_MASKS;
      const byte defaultCount = min(sizeof(defaultAddr) / sizeof(defaultAddr[0]), sizeof(defaultType) / sizeof(defaultType[0]));
      for (byte d = 0; d < defaultCount && addr_cnt < TAC11xx_MAX_CNT; d++)
      {
        if (defaultType[d] == TAC11XX_DEVICE_TAC)
          continue;
        bool exists = false;
        for (byte i = 0; i < addr_cnt; i++)
          exists |= addr_list[i] == defaultAddr[d];
        if (exists)
          continue;
        addr_list[addr_cnt] = defaultAddr[d];
        device_type[addr_cnt] = defaultType[d];
        for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
          params_settings[addr_cnt][j] = TAC11xx_default_param_setting((defaultParamMask[d] & (1UL << j)) != 0, j);
        addr_cnt++;
      }
      need_save = true;
    }
#endif
  }
  loadStr(out_addr, "out_addr", root);
  if (out_addr == "ltac_pub") out_addr.clear();
  loadStr(addr_send, "addr_send", root);
  if (addr_send == "ltac_send") addr_send = "ltac11xx.send";
  loadIntMin(read_period, "read_period", root, T_PERIOD);
  loadIntMin(try_offline_check, "try_offline_check", root, 2);
  loadInt(chech_offline_by_param, "chech_offline_by_param", root);
#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485)
  loadRetrySettings(root);
#endif
  loadIntMin(chech_offline_period, "chech_offline_period", root, T_PERIOD / 2);
#ifdef ENABLE_ADAPTIVE_METER_POLL
  if (root["chech_offline_period"].is<int>() && root["chech_offline_period"].as<int>() == 0)
    chech_offline_period = 0;
#endif
  return true;
}

bool TACModel::save()
{
  DynamicJsonDocument root(32768);
  writeSettings(root);
  trySave("Power meters save config", "/config/" + url + ".json", root);
  need_save = false;
  return true;
}

void TACModel::writeSettings(JsonDocument &root)
{
#ifdef LOCAL_ADDRESS_ID
  root["slot_version"] = 1;
#endif
  JsonArray tac_params = root.createNestedArray("tac");
#ifndef LOCAL_ADDRESS_ID
  if (addr_cnt < 1) {
    addr_cnt = 1;
    mqttRequestTopics();
  }
  if (addr_cnt > TAC11xx_MAX_CNT) {
    addr_cnt = TAC11xx_MAX_CNT;
    mqttRequestTopics();
  }
#endif
  for (byte i = 0; i < addr_cnt; i++)
  {
    JsonObject item = tac_params.createNestedObject();
    item["addr"] = addr_list[i];
#ifdef LOCAL_ADDRESS_ID
    item["slot"] = i;
    item["slot_owner"] = addr_list[i] ? addr_list[i] : slot_owner[i];
#endif
    item["device_type"] = device_type[i];
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
    item["group"] = shared_group[i];
#endif
    for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
    {
      item["param_" + String(j)] = params_settings[i][j];
    }
  }
  root["out_addr"] = out_addr;
  root["addr_send"] = addr_send;
  root["read_period"] = read_period;
  root["try_offline_check"] = try_offline_check;
  root["chech_offline_by_param"] = chech_offline_by_param;
#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485)
  saveRetrySettings(root);
#endif
  root["chech_offline_period"] = chech_offline_period;
  root["config_version"] = 5;
}

uint16_t TACModel::calculateCRC(uint8_t *data, uint8_t length)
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

// Функция для проверки контрольной суммы CRC16
bool TACModel::check_crc(uint8_t *data, uint8_t length)
{
  uint16_t crc = calculateCRC(data, length - 2);
  uint16_t crc_received = data[length - 2] | (data[length - 1] << 8);
  return crc == crc_received;
}

void TACModel::send_request(byte addr, byte func, byte *data, byte length)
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
#ifdef TAC11xx_DE_PIN
  digitalWrite(TAC11xx_DE_PIN, HIGH);
#endif
  TAC11xx_SERIAL.write(request, length + 4);
#ifdef TAC11xx_DE_PIN
  TAC11xx_SERIAL.flush();
  digitalWrite(TAC11xx_DE_PIN, LOW);
#endif
}

bool TACModel::write_relay(byte addr_index, bool state)
{
  if (addr_index >= addr_cnt || !addr_list[addr_index] || addr_list[addr_index] > 247 ||
      device_type[addr_index] != TAC11XX_DEVICE_KWS303L)
    return false;
#ifdef RS485_SHARED_BUS
  RS485SharedGuard busGuard;
  if (!busGuard)
    return false;
#endif
  while (TAC11xx_SERIAL.available())
    TAC11xx_SERIAL.read();

  byte request_data[] = {0x00, 0x3F, 0x00, state ? (byte)1 : (byte)0};
  send_request(addr_list[addr_index], TAC11xx_WRITE_SINGLE, request_data, sizeof(request_data));

  byte response[8];
  byte pos = 0;
  uint32_t started = millis();
  while (millis() - started < 800 && pos < sizeof(response))
  {
    if (TAC11xx_SERIAL.available())
      response[pos++] = TAC11xx_SERIAL.read();
    else
      delay(1);
  }
  if (pos != sizeof(response) || !check_crc(response, pos))
    return false;
  for (byte i = 0; i < 6; i++)
  {
    byte expected = i < 2 ? (i == 0 ? addr_list[addr_index] : TAC11xx_WRITE_SINGLE) : request_data[i - 2];
    if (response[i] != expected)
      return false;
  }

  data[addr_index][TAC11xx_RELAY_PARAM] = state ? 1 : 0;
#ifdef TAC11xx_SMART_KWS_SCAN
  smart_relay_known[addr_index] = true;
  smart_power_known[addr_index] = false;
  smart_energy_due[addr_index] = true;
  if (!state)
    set_smart_idle_values(addr_index);
#endif
  data_send_local_data[addr_index][TAC11xx_RELAY_PARAM] = data[addr_index][TAC11xx_RELAY_PARAM];
  data_send_data[addr_index][TAC11xx_RELAY_PARAM] = data[addr_index][TAC11xx_RELAY_PARAM];
  const byte previous = publishing_relay;
  publishing_relay = addr_index;
  ModelSetLocalStart(url + ".write." + String(addr_index) + "." + String(TAC11xx_RELAY_PARAM), state ? "1" : "0");
  publishing_relay = previous;
  if (!out_addr.empty()) pub_value(out_addr.text() + "." + String(addr_index) + "." + String(TAC11xx_RELAY_PARAM), state ? "1" : "0");
  if (!out_addr.empty()) pub_value(out_addr.text() + "/" + String(addr_index) + "/relay/state", state ? "1" : "0");
  return true;
}

bool TACModel::read_int(byte addr_index, byte param_index)
{
  if (addr_index >= addr_cnt || !addr_list[addr_index] || addr_list[addr_index] > 247)
    return false;
  TAC11xx_data_params_struct *param = TAC11xx_get_param(device_type[addr_index], param_index);
  if (param == nullptr)
    return false;
#ifdef RS485_SHARED_BUS
  RS485SharedGuard busGuard;
  if (!busGuard)
    return false;
#endif
  while (TAC11xx_SERIAL.available())
    TAC11xx_SERIAL.read();
  send_request(addr_list[addr_index], TAC11xx_GET_INT, param->addr, 4);

  byte response[10];
  byte pos = 0;
  uint32_t started = millis();
  uint32_t last_byte = started;
  while (millis() - started < 200 && pos < sizeof(response))
  {
    if (TAC11xx_SERIAL.available())
    {
      response[pos++] = TAC11xx_SERIAL.read();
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
  tacReadStats.record(millis() - started, pos == 0);
#endif
  if (pos < 5 || !check_crc(response, pos))
  {
    return false;
  }
  if (response[0] != addr_list[addr_index] || response[1] != TAC11xx_GET_INT ||
      response[2] != 2 * param->addr[3] || pos != response[2] + 5)
    return false;

  if (response[2] == 0 || response[2] > 4 || pos < response[2] + 5)
    return false;

  uint32_t raw_value = 0;
  for (int i = 0; i < response[2]; i++)
  {
    raw_value = (raw_value << 8) | response[i + 3];
  }
  data[addr_index][param_index] = (int32_t)raw_value;
  return true;
}

void TACModel::process_value(byte addr_index, byte param_index, TAC11xx_data_params_struct *param)
{
  if (!is_init)
    return;
  if (data[addr_index][param_index] != data_send_local_data[addr_index][param_index])
  {
    data_send_local_data[addr_index][param_index] = data[addr_index][param_index];
    String local_addr = url + (param_index == TAC11xx_RELAY_PARAM ? ".write." : ".") +
                        String(addr_index) + "." + String(param_index);
    const byte previous = publishing_relay;
    publishing_relay = param_index == TAC11xx_RELAY_PARAM ? addr_index : previous;
    ModelSetLocalStart(local_addr, data[addr_index][param_index] * param->koef);
    publishing_relay = previous;
  }
  if ((params_settings[addr_index][param_index] == TAC11xx_PARAM_MODE_REALTIME ||
       params_settings[addr_index][param_index] == TAC11xx_PARAM_MODE_20_CYCLES ||
       params_settings[addr_index][param_index] == TAC11xx_PARAM_MODE_60_CYCLES) &&
      data[addr_index][param_index] != data_send_data[addr_index][param_index])
  {
    data_send_data[addr_index][param_index] = data[addr_index][param_index];
    String value = param_index == TAC11xx_RELAY_PARAM ? String(data[addr_index][param_index]) :
                                                       String(data[addr_index][param_index] * param->koef, 3);
    if (!out_addr.empty()) pub_value_retained(out_addr.text() + "." + String(addr_index) + "." + String(param_index), value);
    if (param_index == TAC11xx_RELAY_PARAM)
      if (!out_addr.empty()) pub_value_retained(out_addr.text() + "/" + String(addr_index) + "/relay/state", value);
  }
}

bool TACModel::periodic_param_due(byte addr_index, byte param_index, bool shared)
{
  uint32_t cycles = 0;
  for (byte i = 0; i < addr_cnt; i++)
  {
    if (!shared && i != addr_index)
      continue;
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
    if (shared && shared_group[i] != shared_group[addr_index])
      continue;
#endif
    if (params_settings[i][param_index] == 0 || TAC11xx_get_param(device_type[i], param_index) == nullptr)
      continue;
    uint32_t item_cycles = 1;
    if (params_settings[i][param_index] == TAC11xx_PARAM_MODE_20_CYCLES)
      item_cycles = TAC11xx_SLOW_PARAM_CYCLES;
    else if (params_settings[i][param_index] == TAC11xx_PARAM_MODE_60_CYCLES)
      item_cycles = TAC11xx_AUX_PARAM_CYCLES;
    if (cycles == 0 || item_cycles < cycles)
      cycles = item_cycles;
  }
  return cycles <= 1 || read_cycle_count % cycles == 0;
}

#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
bool TACModel::shared_param(byte addr_index, byte param_index)
{
  if (addr_index >= addr_cnt || shared_group[addr_index] == 0 ||
      (TAC11xx_SHARED_PARAM_MASK & (1UL << param_index)) == 0)
    return false;
  for (byte i = 0; i < addr_cnt; i++)
  {
    if (shared_group[i] == shared_group[addr_index] && params_settings[i][param_index] != 0 &&
        TAC11xx_get_param(device_type[i], param_index) != nullptr)
      return true;
  }
  return false;
}

byte TACModel::shared_param_source(byte addr_index, byte param_index)
{
  for (byte pass = 0; pass < 3; pass++)
  {
    for (byte i = 0; i < addr_cnt; i++)
    {
      if (shared_group[i] != shared_group[addr_index] ||
          TAC11xx_get_param(device_type[i], param_index) == nullptr)
        continue;
      if (pass < 2 && (shared_failed_param_mask[i] & (1UL << param_index)) != 0)
        continue;
      if (pass == 0 && (!is_online[i] || offline_counter[i] != 0))
        continue;
      if (pass == 1 && offline_counter[i] != 0)
        continue;
      return i;
    }
  }
  return 255;
}

void TACModel::process_shared_value(byte addr_index, byte param_index)
{
  for (byte i = 0; i < addr_cnt; i++)
  {
    if (shared_group[i] != shared_group[addr_index] || params_settings[i][param_index] == 0)
      continue;
    TAC11xx_data_params_struct *param = TAC11xx_get_param(device_type[i], param_index);
    if (param == nullptr)
      continue;
    data[i][param_index] = data[addr_index][param_index];
    process_value(i, param_index, param);
  }
}
#endif

#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
bool TACModel::smart_scan_enabled(byte addr_index)
{
#ifdef TAC11xx_SMART_KWS_SCAN
  if (device_type[addr_index] == TAC11XX_DEVICE_KWS303L)
    return true;
#endif
#ifdef TAC11xx_SMART_TAC_SCAN
  if (device_type[addr_index] == TAC11XX_DEVICE_TAC)
    return true;
#endif
  return false;
}

byte TACModel::scan_param_index(byte addr_index, byte scan_index)
{
#ifdef TAC11xx_SMART_KWS_SCAN
  if (device_type[addr_index] == TAC11XX_DEVICE_KWS303L)
    return scan_index < COUNT(KWS303L_scan_order) ? KWS303L_scan_order[scan_index] : 255;
#endif
#ifdef TAC11xx_SMART_TAC_SCAN
  if (device_type[addr_index] == TAC11XX_DEVICE_TAC)
    return scan_index < COUNT(TAC11xx_scan_order) ? TAC11xx_scan_order[scan_index] : 255;
#endif
  return scan_index;
}

bool TACModel::should_read_smart_param(byte addr_index, byte param_index)
{
#ifdef TAC11xx_SMART_KWS_SCAN
  if (device_type[addr_index] == TAC11XX_DEVICE_KWS303L)
  {
    if (param_index == TAC11xx_RELAY_PARAM)
      return true;

    bool relay_off = smart_relay_known[addr_index] && data[addr_index][TAC11xx_RELAY_PARAM] == 0;
    if (param_index == TAC11xx_ACTIVE_POWER_PARAM)
      return !relay_off;

    bool power_idle = smart_power_known[addr_index] &&
                      data[addr_index][TAC11xx_ACTIVE_POWER_PARAM] <= TAC11xx_SMART_IDLE_POWER_RAW;
    if (param_index == TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM)
    {
      if (!relay_off && !power_idle)
        return true;
      return smart_energy_due[addr_index] ||
             millis() - smart_last_energy_read_ms[addr_index] >= TAC11xx_SMART_IDLE_ENERGY_PERIOD_MS;
    }

    if (params_settings[addr_index][param_index] == 0)
      return false;
    if (param_index == TAC11xx_CURRENT_PARAM || param_index == TAC11xx_POWER_FACTOR_PARAM)
      return !relay_off && !power_idle;
    return true;
  }
#endif

#ifdef TAC11xx_SMART_TAC_SCAN
  if (device_type[addr_index] == TAC11XX_DEVICE_TAC)
  {
    if (param_index == TAC11xx_ACTIVE_POWER_PARAM)
      return true;
    if (params_settings[addr_index][param_index] == 0)
      return false;

    bool power_idle = smart_power_known[addr_index] &&
                      data[addr_index][TAC11xx_ACTIVE_POWER_PARAM] <= TAC11xx_SMART_IDLE_POWER_RAW;
    if (param_index == TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM)
    {
      if (!power_idle)
        return true;
      return smart_energy_due[addr_index] ||
             millis() - smart_last_energy_read_ms[addr_index] >= TAC11xx_SMART_IDLE_ENERGY_PERIOD_MS;
    }
    bool load_param = param_index == TAC11xx_CURRENT_PARAM || param_index == 3 || param_index == 4 ||
                      (param_index >= 6 && param_index <= 11);
    return !load_param || !power_idle;
  }
#endif

  if (params_settings[addr_index][param_index] == 0)
    return false;
  return true;
}

void TACModel::set_smart_idle_values(byte addr_index)
{
  const byte kws_idle_params[] = {TAC11xx_CURRENT_PARAM, TAC11xx_ACTIVE_POWER_PARAM, TAC11xx_POWER_FACTOR_PARAM};
  const byte tac_idle_params[] = {TAC11xx_CURRENT_PARAM, TAC11xx_ACTIVE_POWER_PARAM, 3, 4, 6, 7, 8, 9, 10, 11};
  const byte *idle_params = device_type[addr_index] == TAC11XX_DEVICE_KWS303L ? kws_idle_params : tac_idle_params;
  byte idle_param_count = device_type[addr_index] == TAC11XX_DEVICE_KWS303L ? COUNT(kws_idle_params) : COUNT(tac_idle_params);
  for (byte i = 0; i < idle_param_count; i++)
  {
    byte param_index = idle_params[i];
    if (data[addr_index][param_index] == 0)
      continue;
    data[addr_index][param_index] = 0;
    TAC11xx_data_params_struct *param = TAC11xx_get_param(device_type[addr_index], param_index);
    if (param != nullptr && params_settings[addr_index][param_index] != 0)
      process_value(addr_index, param_index, param);
  }
}

void TACModel::update_smart_scan_state(byte addr_index, byte param_index, int previous_value)
{
#ifdef TAC11xx_SMART_KWS_SCAN
  if (device_type[addr_index] == TAC11XX_DEVICE_KWS303L && param_index == TAC11xx_RELAY_PARAM)
  {
    bool changed = !smart_relay_known[addr_index] || previous_value != data[addr_index][param_index];
    smart_relay_known[addr_index] = true;
    smart_power_known[addr_index] = false;
    if (changed)
      smart_energy_due[addr_index] = true;
    if (data[addr_index][param_index] == 0)
      set_smart_idle_values(addr_index);
    return;
  }
#endif
  if (param_index == TAC11xx_ACTIVE_POWER_PARAM)
  {
    bool was_idle = previous_value <= TAC11xx_SMART_IDLE_POWER_RAW;
    bool is_idle = data[addr_index][param_index] <= TAC11xx_SMART_IDLE_POWER_RAW;
    if (was_idle != is_idle)
      smart_energy_due[addr_index] = true;
    smart_power_known[addr_index] = true;
    if (is_idle)
      set_smart_idle_values(addr_index);
  }
  else if (param_index == TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM)
  {
    smart_last_energy_read_ms[addr_index] = millis();
    smart_energy_due[addr_index] = false;
  }
}
#endif

bool TACModel::read_next_param()
{
  if (addr_cnt == 0)
    return false;
  uint16_t checked = 0;
  uint16_t max_checked = (uint16_t)addr_cnt * TAC11xx_PARAM_CNT;
  while (checked++ < max_checked)
  {
    byte addr_index = read_addr_index;
    byte param_index = read_param_index;
#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
    param_index = scan_param_index(addr_index, read_param_index);
#endif
    bool wrapped = false;
    read_param_index++;
    if (read_param_index >= TAC11xx_PARAM_CNT)
    {
      read_param_index = 0;
      read_addr_index++;
      if (read_addr_index >= addr_cnt)
      {
        read_addr_index = 0;
        wrapped = true;
        read_cycle_complete = true;
      }
    }

    TAC11xx_data_params_struct *param = TAC11xx_get_param(device_type[addr_index], param_index);
    bool is_shared = false;
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
    is_shared = param != nullptr && shared_param(addr_index, param_index);
#endif
    bool should_read = param != nullptr && periodic_param_due(addr_index, param_index, is_shared) &&
                       (params_settings[addr_index][param_index] != 0 || is_shared);
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
    if (should_read && is_shared)
      should_read = shared_param_source(addr_index, param_index) == addr_index;
#endif
#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
    if (param != nullptr && smart_scan_enabled(addr_index) && !is_shared)
      should_read = should_read_smart_param(addr_index, param_index);
#endif
    if (param == nullptr || (is_init && !is_online[addr_index]) || !should_read)
    {
      if (wrapped)
        return false;
      continue;
    }

    int previous_value = data[addr_index][param_index];
    bool result = read_int(addr_index, param_index);
    if (result)
    {
      if (!is_online[addr_index])
        set_online(addr_index, true);
      if (is_shared)
      {
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
        process_shared_value(addr_index, param_index);
#endif
      }
      else if (params_settings[addr_index][param_index] != 0)
        process_value(addr_index, param_index, param);
#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
      if (smart_scan_enabled(addr_index))
        update_smart_scan_state(addr_index, param_index, previous_value);
#endif
    }
    else
    {
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
      if (is_shared)
        shared_failed_param_mask[addr_index] |= 1UL << param_index;
#endif
      set_online(addr_index, false);
      read_param_index = 0;
      read_addr_index = addr_index + 1;
      if (read_addr_index >= addr_cnt)
      {
        read_addr_index = 0;
        read_cycle_complete = true;
      }
    }
    return true;
  }
  return false;
}

void TACModel::set_online(byte addr_index, bool online)
{
  if (is_online[addr_index] != online)
  {
    if (online)
    {
      is_online[addr_index] = true;
      is_online_send[addr_index] = 0;
#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
      if (smart_scan_enabled(addr_index))
      {
        smart_relay_known[addr_index] = false;
        smart_power_known[addr_index] = false;
        smart_energy_due[addr_index] = true;
      }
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
#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)
        if (smart_scan_enabled(addr_index))
        {
          smart_relay_known[addr_index] = false;
          smart_power_known[addr_index] = false;
          smart_energy_due[addr_index] = true;
        }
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

  ModelSetLocalStart(url + ".online_calc." + String(addr_index), String(online ? 255 : 0) + "_" + String(offline_counter[addr_index]));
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

bool TACModel::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;
  // DynamicJsonDocument root(4048);

  if (server.method() == HTTP_POST && server.hasArg("url"))
  {
    String value_t;
    String name_t;
    if (server.arg("bus_revision") != String(bus_revision))
    {
      server.send(409, "application/json", "{\"err\":\"Reload meter settings\"}");
      return true;
    }
    if (!validMeterForm(true, TAC11xx_MAX_CNT, TAC11xx_PARAM_CNT, this, out_addr, addr_send))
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
    DynamicJsonDocument draft(32768);
    writeSettings(draft);
    JsonArray rows = draft["tac"];
    if (draft.overflowed() || rows.size() != addr_cnt)
    {
      server.send(503, "application/json", "{\"err\":\"METER_CONFIG_SIZE\"}");
      return true;
    }
    const char *error = prepareMeterSlots<TAC11xx_MAX_CNT, TAC11xx_PARAM_CNT>(draft, rows, true);
    if (error)
    {
      server.send(409, "application/json", String("{\"err\":\"") + error + "\"}");
      return true;
    }
#ifdef TAC11xx_REQUIRE_TOTAL_ACTIVE_ENERGY
    for (JsonObject row : rows)
      row["param_" + String(TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM)] = 1;
#endif
#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485)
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
    read_addr_index = 0;
    read_param_index = 0;
    read_offline_first = false;
    need_save = false;
#else
#ifdef ENABLE_ADAPTIVE_METER_POLL
#if !defined(MY_485)
    if (!readRetrySettings()) return true;
#endif
    const byte previous_count = addr_cnt;
    byte previous_addr[TAC11xx_MAX_CNT];
    memcpy(previous_addr, addr_list, sizeof(previous_addr));
    byte previous_type[TAC11xx_MAX_CNT];
    memcpy(previous_type, device_type, sizeof(previous_type));
#endif
    const byte old_count = addr_cnt;
    addr_cnt = 0;
    byte device_type_cnt = 0;
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
    byte group_cnt = 0;
#endif
    byte param_cnt[TAC11xx_PARAM_CNT];

    if (server.hasArg("read_period")) read_period = server.arg("read_period").toInt();
    if (server.hasArg("try_offline_check")) try_offline_check = server.arg("try_offline_check").toInt();
    if (try_offline_check < 2)
      try_offline_check = 2;
    if (server.hasArg("chech_offline_by_param")) chech_offline_by_param = server.arg("chech_offline_by_param").toInt();
    if (server.hasArg("chech_offline_period")) chech_offline_period = server.arg("chech_offline_period").toInt();
#ifdef ENABLE_ADAPTIVE_METER_POLL
    offline_poll.reset();
    read_addr_index = 0;
    read_param_index = 0;
    read_offline_first = false;
#endif

    memset(param_cnt, 0, sizeof(param_cnt));
    for (byte i = old_count; i < TAC11xx_MAX_CNT; i++)
    {
      memset(params_settings[i], 0, sizeof(params_settings[i]));
      device_type[i] = TAC11XX_DEVICE_TAC;
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
      shared_group[i] = 0;
#endif
    }

    for (int i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);
      if (name_t == "tac_addr" || name_t == "tac_addr[]")
      {
        if (addr_cnt >= TAC11xx_MAX_CNT)
          continue;
        addr_list[addr_cnt] = value_t.toInt();
        addr_cnt++;
        continue;
      }
      if (name_t == "tac_device_type" || name_t == "tac_device_type[]")
      {
        if (device_type_cnt >= TAC11xx_MAX_CNT)
          continue;
        byte value = value_t.toInt();
        device_type[device_type_cnt] = value <= TAC11XX_DEVICE_KWS303L ? value : TAC11XX_DEVICE_TAC;
        device_type_cnt++;
        continue;
      }
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
      if (name_t == "tac_group" || name_t == "tac_group[]")
      {
        if (group_cnt >= TAC11xx_MAX_CNT)
          continue;
        byte value = value_t.toInt();
        shared_group[group_cnt] = value <= 3 ? value : 0;
        group_cnt++;
        continue;
      }
#endif
      if (!name_t.startsWith("tac_param_"))
        continue;
      byte param_index = name_t.substring(10).toInt();

      if (param_index >= TAC11xx_PARAM_CNT or param_cnt[param_index] >= TAC11xx_MAX_CNT)
        continue;
      int param_value = value_t.toInt();
      if (param_value < 0 || param_value > 5)
        continue;
      params_settings[param_cnt[param_index]][param_index] = param_value;
      param_cnt[param_index]++;
    }
    if (addr_cnt > TAC11xx_MAX_CNT)
    {
      addr_cnt = TAC11xx_MAX_CNT;
    }
#ifdef ENABLE_ADAPTIVE_METER_POLL
    for (byte i = 0; i < addr_cnt; i++)
    {
      if (i < previous_count && previous_addr[i] == addr_list[i] && previous_type[i] == device_type[i])
        continue;
      reset_meter(i);
      is_init = false;
    }
#endif

#ifdef TAC11xx_REQUIRE_TOTAL_ACTIVE_ENERGY
    for (byte i = 0; i < addr_cnt; i++)
      params_settings[i][TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM] = 1;
#endif

    need_save = true;
#endif
    save_failed = false;
    ++bus_revision;
    mqttRequestTopics();
  }

  String out = "{";
  out += "\"bus_revision\":\"" + String(bus_revision) + "\",";
  out += "\"title\":\"" + name + "\",";
  out += "\"url\":\"/" + url + "\",";
  out += "\"tpl\":\"table\",";
  out += "\"out_addr\":\"" + out_addr + "\",";
  out += "\"addr_send\":\"" + addr_send + "\",";
#ifdef ENABLE_ADAPTIVE_METER_POLL
  out += "\"bus_requests\":" + String(tacReadStats.requests) + ",";
  out += "\"bus_timeouts\":" + String(tacReadStats.timeouts) + ",";
  out += "\"bus_wait_ms\":" + String(tacReadStats.wait_ms) + ",";
#endif
  out += "\"read_period\":" + String(read_period) + ",";
  out += "\"try_offline_check\":" + String(try_offline_check) + ",";
  out += "\"chech_offline_by_param\":" + String(chech_offline_by_param) + ",";
#if defined(ENABLE_ADAPTIVE_METER_POLL) && !defined(MY_485)
  appendRetrySettings(out);
#endif
  out += "\"chech_offline_period\":" + String(chech_offline_period) + ",";
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
  out += "\"group_help\":\"Группа 0 отключает общий опрос. Приборы групп 1-3 совместно используют напряжение, частоту и температуру: значение читается один раз с первого доступного прибора, при ошибке выбирается следующий, затем результат копируется во включённые выходы группы. Режимы Real time / 20 cycles и / 60 cycles задают редкий опрос выбранного параметра; для группы используется самый частый из включённых периодов.\",";
#endif
  out += "\"tac_addr\":[";
  for (byte i = 0; i < addr_cnt; i++)
  {
    out += String(addr_list[i]);
    if (i < addr_cnt - 1)
      out += ",";
  }
  out += "],\"tac_device_type\":[";
  for (byte i = 0; i < addr_cnt; i++)
  {
    out += String(device_type[i]);
    if (i < addr_cnt - 1)
      out += ",";
  }
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
  out += "],\"tac_group\":[";
  for (byte i = 0; i < addr_cnt; i++)
  {
    out += String(shared_group[i]);
    if (i < addr_cnt - 1)
      out += ",";
  }
#endif
  out += "],\"tac\":[";
  for (byte i = 0; i < addr_cnt; i++)
  {
    out += String(i);
    if (i < addr_cnt - 1)
      out += ",";
  }
  out += "],";
  for (byte i = 0; i < TAC11xx_PARAM_CNT; i++)
  {
    out += "\"tac_param_" + String(i) + "\":[";
    for (byte j = 0; j < addr_cnt; j++)
    {
      out += String(params_settings[j][i]);
      if (j < addr_cnt - 1)
        out += ",";
    }
    out += "]";
    if (i < TAC11xx_PARAM_CNT - 1)
      out += ",";
  }
  out += "}";

  server.send(200, "text/html", out);
  return true;
}

void TACModel::loop()
{
  if (!need_save || (save_failed && millis() - save_failed_ms < 60000UL))
    return;
  save_failed = !save();
  if (save_failed)
    save_failed_ms = millis();
}

bool TACModel::read_offline_param()
{
#ifdef ENABLE_ADAPTIVE_METER_POLL
  if (is_init && chech_offline_by_param < TAC11xx_PARAM_CNT && chech_offline_period)
  {
    const uint32_t period_ms = (uint32_t)chech_offline_period * (1000 / T_PERIOD);
    byte i = offline_poll.nextDue(millis(), period_ms, addr_cnt, is_online, [this](byte index) {
      return addr_list[index] && TAC11xx_get_param(device_type[index], chech_offline_by_param) != nullptr;
    }, period_ms * addr_cnt);
    if (i < addr_cnt)
    {
      set_online(i, read_int(i, chech_offline_by_param));
      return true;
    }
  }
#else
  uint32_t now = millis();
  if (is_init && addr_cnt > 0 && chech_offline_period != 0 && chech_offline_by_param != 255 &&
      (int32_t)(now - next_offline_check_ms) >= 0)
  {
    byte addr_index = offline_addr_index++;
    if (offline_addr_index >= addr_cnt)
      offline_addr_index = 0;
    bool requested = !is_online[addr_index] && TAC11xx_get_param(device_type[addr_index], chech_offline_by_param) != nullptr;
    if (requested)
      set_online(addr_index, read_int(addr_index, chech_offline_by_param));
    next_offline_check_ms = millis() + (uint32_t)chech_offline_period * (1000 / T_PERIOD);
    return requested;
  }
#endif
  return false;
}

void TACModel::loopFast()
{
#ifdef RS485_SHARED_BUS
  // Занятая шина не означает отказ счётчика. Сохраняем индекс и срок опроса.
  if (rs485SharedBus.isBusy())
    return;
#endif
  // После основного запроса даём ход проверке недоступных устройств.
  const bool checked_offline = read_offline_first;
  bool requested = checked_offline && read_offline_param();
  read_offline_first = false;
  uint32_t now = millis();
  if (!requested && (int32_t)(now - next_read_ms) >= 0)
  {
    requested = read_next_param();
    if (requested)
    {
      read_offline_first = true;
      if (read_cycle_complete)
      {
        read_cycle_complete = false;
        read_cycle_count++;
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
        for (byte i = 0; i < addr_cnt; i++)
          shared_failed_param_mask[i] = 0;
#endif
        is_init = true;
        next_read_ms = millis() + (uint32_t)read_period * (1000 / T_PERIOD);
      }
      else
      {
        next_read_ms = millis() + 5;
      }
    }
    else
    {
      if (read_cycle_complete)
      {
        read_cycle_count++;
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
        for (byte i = 0; i < addr_cnt; i++)
          shared_failed_param_mask[i] = 0;
#endif
      }
      read_cycle_complete = false;
      is_init = true;
      next_read_ms = millis() + (uint32_t)read_period * (1000 / T_PERIOD);
    }
  }

  if (!requested && !checked_offline)
    read_offline_param();
  if (has_addr_send && has_new_offline)
  {
    for (byte i = 0; i < addr_cnt; i++)
    {
      if (is_online[i] == false)
      {
        for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
        {
          TAC11xx_data_params_struct *param = TAC11xx_get_param(device_type[i], j);
          if (param != nullptr && params_settings[i][j] == 3 && data[i][j] != data_send_data[i][j])
          {
            data_send_data[i][j] = data[i][j];
            String value = j == TAC11xx_RELAY_PARAM ? String(data[i][j]) : String(data[i][j] * param->koef, 3);
            if (!out_addr.empty()) pub_value_retained(out_addr.text() + "." + String(i) + "." + String(j), value);
          }
        }
      }
    }
  }
}

String TACModel::getLocalValue(String addr)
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
  if (!parseByteField(addr, dot + 1, addr.length(), TAC11xx_PARAM_CNT - 1, param_index))
    return "";
  TAC11xx_data_params_struct *param = TAC11xx_get_param(device_type[addr_index], param_index);
  if (param == nullptr)
  {
    return "";
  }
  return String(data[addr_index][param_index] * param->koef);
}
bool TACModel::socketValuesPage(JsonDocument &root, size_t page)
{
  const size_t columns = TAC11xx_PARAM_CNT + 2;
  if (page / columns >= addr_cnt) return false;
  const byte i = page / columns;
  const int j = int(page % columns) - 2;
  if (j == -2) {
    root["title"] = "Device";
    root["type"] = "in.text";
    root["val"] = TAC11xx_device_name(device_type[i]);
  }
  else if (j == -1) {
    root["title"] = "Online";
    root["type"] = "in.digital";
    root["code"] = url + ".online." + String(i);
    root["val"] = is_online[i] ? "255" : "0";
  }
  else {
    auto *param = TAC11xx_get_param(device_type[i], j);
    if (!param || (!params_settings[i][j] && chech_offline_by_param != j)) return true;
    const bool relay = j == TAC11xx_RELAY_PARAM;
    const bool writable = relay;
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

void TACModel::dataIn(const String &addr, const String &input)
{
  if (addr == addr_send)
  {
    for (byte i = 0; i < addr_cnt; i++)
    {
      for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
      {
        TAC11xx_data_params_struct *param = TAC11xx_get_param(device_type[i], j);
        if (param != nullptr && params_settings[i][j] == 3 && data[i][j] != data_send_data[i][j])
        {
          data_send_data[i][j] = data[i][j];
          String value = j == TAC11xx_RELAY_PARAM ? String(data[i][j]) : String(data[i][j] * param->koef, 3);
          if (!out_addr.empty()) pub_value(out_addr.text() + "." + String(i) + "." + String(j), value);
        }
      }
    }
  }

  String local_write_prefix = "l" + url + ".write.";
  if (addr.startsWith(local_write_prefix))
  {
    String write_addr = addr.substring(local_write_prefix.length());
    int dot_pos = write_addr.indexOf('.');
    if (dot_pos > 0)
    {
      byte addr_index, param_index;
      if (addr_cnt && parseByteField(write_addr, 0, dot_pos, addr_cnt - 1, addr_index) &&
          parseByteField(write_addr, dot_pos + 1, write_addr.length(), TAC11xx_PARAM_CNT - 1, param_index) &&
          publishing_relay != addr_index && param_index == TAC11xx_RELAY_PARAM &&
          device_type[addr_index] == TAC11XX_DEVICE_KWS303L)
      {
        String val = input;
        val.trim();
        val.toUpperCase();
        bool result = false;
        bool has_command = true;
        if (val == "1" || val == "255" || val == "ON" || val == "TRUE")
          result = write_relay(addr_index, true);
        else if (val == "0" || val == "OFF" || val == "FALSE")
          result = write_relay(addr_index, false);
        else
          has_command = false;
        if (has_command)
          to_debug(result ? 2 : 3, result ? "KWS-303L relay write OK" : "KWS-303L relay write failed", String(addr_list[addr_index]));
      }
    }
    return;
  }

  for (byte i = 0; i < addr_cnt; i++)
  {
    if (device_type[i] != TAC11XX_DEVICE_KWS303L ||
        addr != out_addr.text() + "/" + String(i) + "/relay/set")
      continue;
    String val = input;
    val.trim();
    val.toUpperCase();
    if (val == "1" || val == "255" || val == "ON" || val == "TRUE")
      write_relay(i, true);
    else if (val == "0" || val == "OFF" || val == "FALSE")
      write_relay(i, false);
    return;
  }
}

void TAC11xx_Model_init()
{
  addModel(new TACModel());
}

void TACModel::haDiscovery(bool remove)
{
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!out_addr.text().startsWith("m"))
    return;
  String topic = out_addr.text().substring(1);
  for (byte i = 0; i < addr_cnt; i++)
  {
    for (byte j = 0; j < TAC11xx_PARAM_CNT; j++)
    {
      TAC11xx_data_params_struct *param = TAC11xx_get_param(device_type[i], j);
      if (params_settings[i][j] == 0 || param == nullptr)
        continue;
      String objectId = "tac_" + String(addr_list[i]) + "_" + String(j);
      if (j == TAC11xx_RELAY_PARAM && device_type[i] == TAC11XX_DEVICE_KWS303L)
      {
        if (remove)
        {
          haDiscoveryRemove("switch", objectId);
          continue;
        }
        DynamicJsonDocument discovery(768);
        discovery["name"] = String(TAC11xx_device_name(device_type[i])) + " " + String(addr_list[i]) + " Relay";
        discovery["state_topic"] = topic + "/" + String(i) + "/relay/state";
        discovery["command_topic"] = topic + "/" + String(i) + "/relay/set";
        discovery["payload_on"] = "1";
        discovery["payload_off"] = "0";
        discovery["state_on"] = "1";
        discovery["state_off"] = "0";
        discovery["availability_topic"] = topic + ".online." + String(i);
        discovery["payload_available"] = "255";
        discovery["payload_not_available"] = "0";
        discovery["my_home_code"] = url + "." + String(i) + "." + String(j);
        discovery["my_home_parent"] = url + "." + String(i);
        haDiscoveryPublish("switch", objectId, discovery,
                           "tac_" + String(addr_list[i]), String(TAC11xx_device_name(device_type[i])) + " " + String(addr_list[i]));
        continue;
      }
      if (remove)
      {
        haDiscoveryRemove("sensor", objectId);
        continue;
      }
      DynamicJsonDocument discovery(768);
      discovery["name"] = String(TAC11xx_device_name(device_type[i])) + " " + String(addr_list[i]) + " " + param->name;
      discovery["state_topic"] = topic + "." + String(i) + "." + String(j);
      discovery["availability_topic"] = topic + ".online." + String(i);
      discovery["payload_available"] = "255";
      discovery["payload_not_available"] = "0";
      discovery["unit_of_measurement"] = param->unit;
      discovery["state_class"] = j >= 12 && j <= 17 ? "total_increasing" : "measurement";
      if (j == 0) discovery["device_class"] = "voltage";
      else if (j == 1 || j == 9) discovery["device_class"] = "current";
      else if (j == 2 || j == 6 || j == 10 || j == 11) discovery["device_class"] = "power";
      else if (j == 5) discovery["device_class"] = "frequency";
      else if (j >= 12 && j <= 17) discovery["device_class"] = "energy";
      else if (j == TAC11xx_TEMPERATURE_PARAM) discovery["device_class"] = "temperature";
      else if (j == TAC11xx_RUNTIME_PARAM) discovery["device_class"] = "duration";
      discovery["my_home_code"] = url + "." + String(i) + "." + String(j);
      discovery["my_home_parent"] = url + "." + String(i);
      haDiscoveryPublish("sensor", objectId, discovery,
                         "tac_" + String(addr_list[i]), String(TAC11xx_device_name(device_type[i])) + " " + String(addr_list[i]));
    }
  }
#endif
}
