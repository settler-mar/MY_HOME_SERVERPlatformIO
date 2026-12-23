#ifndef MY_485_H
#define MY_485_H


/**
 * my_485 module.  MY_HOME RS-485 bus master (air-control / curtains).
 *
 * Parameters:
 *   MY_485_SERIAL                — enables this module (required)
 *   MY_485_DE_PIN                — pin (optional)
 *   MY_485_RX_PIN                — pin (optional)
 *   MY_485_TX_PIN                — pin (optional)
 *
 * Dependencies: HA_DISCOVERY, MQTT_CLIENT
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <HardwareSerial.h>
#include <ArduinoJson.h>
#include "my_485/retry_settings.h"
#ifdef RS485_SHARED_BUS
#include "base/rs485_shared.h"
#endif

#ifndef MY_485_NT18B07_SCAN_LAST_ADDR
#define MY_485_NT18B07_SCAN_LAST_ADDR 16
#endif
#ifndef MY_485_NT18B07_POLL_INTERVAL_MS
#define MY_485_NT18B07_POLL_INTERVAL_MS 5000UL
#endif
#ifndef MY_485_NT18B07_PROBE_INTERVAL_MS
#define MY_485_NT18B07_PROBE_INTERVAL_MS 30000UL
#endif
#ifndef MY_485_NT18B07_RESPONSE_TIMEOUT_MS
#define MY_485_NT18B07_RESPONSE_TIMEOUT_MS 250UL
#endif
#ifndef MY_485_SENSOR_MQTT_HEARTBEAT_MS
#define MY_485_SENSOR_MQTT_HEARTBEAT_MS 300000UL
#endif
#ifndef MY_485_NT18B07_CHANNEL_COUNT
#define MY_485_NT18B07_CHANNEL_COUNT 7
#endif
#ifndef MY_485_NT38D01_PROFILE
#define MY_485_NT38D01_PROFILE 0
#endif
#ifndef MY_485_NT38D01_AUTO_BAUD_UPGRADE
#define MY_485_NT38D01_AUTO_BAUD_UPGRADE 1
#endif
#ifndef MY_485_KWS303L_ADDR
#define MY_485_KWS303L_ADDR 0
#endif
#ifndef MY_485_KWS303L_NAME
#define MY_485_KWS303L_NAME "KWS-303L"
#endif

// NT18B07 protocol map. NT38D01 uses the legacy map in nt18b07.h.
static const uint16_t NT18B07_AUTO_REPORT_REGISTER = 0x00FD;
static const uint16_t NT18B07_ADDRESS_REGISTER = 0x00FE;
static const uint16_t NT18B07_BAUD_REGISTER = 0x00FF;
static const uint16_t NT38D01_ADDRESS_REGISTER = 0x00FD;
static const uint16_t NT38D01_BAUD_REGISTER = 0x00FE;

// NT38D01 protocol profiles. Keep device-specific differences here so the
// polling and address-management logic stays shared between revisions.
struct NT38D01ProtocolProfile {
  uint32_t baudrate;
};

static const NT38D01ProtocolProfile NT38D01_PROTOCOL_PROFILES[] = {
  {4800},
  {9600}
};
static const uint8_t NT38D01_PROTOCOL_PROFILE_COUNT =
  sizeof(NT38D01_PROTOCOL_PROFILES) / sizeof(NT38D01_PROTOCOL_PROFILES[0]);

static const NT38D01ProtocolProfile& nt38d01ProtocolProfile() {
  uint8_t profile = MY_485_NT38D01_PROFILE < NT38D01_PROTOCOL_PROFILE_COUNT
                      ? MY_485_NT38D01_PROFILE : 0;
  return NT38D01_PROTOCOL_PROFILES[profile];
}

static uint32_t nt38d01AlternateBaud(uint32_t current_baudrate) {
  for (uint8_t i = 0; i < NT38D01_PROTOCOL_PROFILE_COUNT; i++) {
    if (NT38D01_PROTOCOL_PROFILES[i].baudrate != current_baudrate)
      return NT38D01_PROTOCOL_PROFILES[i].baudrate;
  }
  return 0;
}

// Полный скан пробегает по всем этим скоростям; штатный опрос работает только
// на MY_485_BAUDRATE и 4800 (для найденных NT38D01).
static const uint32_t NT18B07_FULL_SCAN_BAUDS[] = {9600, 4800, 19200, 38400, 2400, 1200};
static const uint8_t NT18B07_FULL_SCAN_BAUD_COUNT =
  sizeof(NT18B07_FULL_SCAN_BAUDS) / sizeof(NT18B07_FULL_SCAN_BAUDS[0]);

enum RS485DeviceType : uint8_t {
  RS485_DEVICE_AIR_CONTROL = 0,
  RS485_DEVICE_CURTAIN = 1,
  RS485_DEVICE_NT18B07 = 2,
  RS485_DEVICE_NT38D01 = 3,
  RS485_DEVICE_RELAY = 4
};

struct MY485KWS303LParam {
  const char* key;
  const char* title;
  const char* units;
  uint16_t reg;
  uint8_t words;
  float scale;
};

static const MY485KWS303LParam MY485_KWS303L_PARAMS[] = {
  {"voltage", "Voltage", "V", 0x000E, 1, 0.01f},
  {"current", "Current", "A", 0x0011, 2, 0.001f},
  {"active_power", "Active Power", "W", 0x0019, 2, 0.1f},
  {"power_factor", "Power Factor", "", 0x0030, 1, 0.001f},
  {"frequency", "Frequency", "Hz", 0x0033, 1, 0.01f},
  {"energy", "Total Active Energy", "kWh", 0x0036, 2, 0.01f},
  {"temperature", "Temperature", "°C", 0x003C, 1, 1.0f},
  {"runtime", "Runtime", "min", 0x003D, 1, 1.0f},
  {"alarm_status", "Alarm Status", "", 0x003E, 1, 1.0f},
  {"relay", "Relay", "", 0x003F, 1, 1.0f}
};
static const uint8_t MY485_KWS303L_PARAM_COUNT =
  sizeof(MY485_KWS303L_PARAMS) / sizeof(MY485_KWS303L_PARAMS[0]);
static const uint8_t MY485_KWS303L_SCAN_ORDER[] = {9, 2, 0, 1, 5, 4, 3, 6, 7, 8};
static const uint8_t MY485_KWS303L_SCAN_COUNT =
  sizeof(MY485_KWS303L_SCAN_ORDER) / sizeof(MY485_KWS303L_SCAN_ORDER[0]);

static const uint8_t RS485_MAX_TEMPERATURE_CHANNELS = 8;
static const uint8_t NT18B07_CHANNEL_COUNT = MY_485_NT18B07_CHANNEL_COUNT;
static const uint8_t NT38D01_CHANNEL_COUNT = 1;
static const uint32_t TEMPERATURE_POLL_INTERVAL_MIN_SECONDS = 1;
static const uint32_t TEMPERATURE_POLL_INTERVAL_MAX_SECONDS = 3600;

enum RS485CurtainAction : uint8_t {
  RS485_CURTAIN_NONE = 0,
  RS485_CURTAIN_OPEN,
  RS485_CURTAIN_CLOSE,
  RS485_CURTAIN_STOP,
  RS485_CURTAIN_SET_POSITION
};

struct RS485CurtainCommand {
  uint8_t address;
  uint8_t action;
  int8_t position;

  RS485CurtainCommand() : address(0), action(RS485_CURTAIN_NONE), position(-1) {}
};

struct RS485PendingRequest {
  uint8_t address;
  String command;
  unsigned long sent_at;
  uint8_t attempts;
  bool control;

  RS485PendingRequest() : address(0), sent_at(0), attempts(0), control(false) {}
};

// Структура для хранения информации об устройстве
struct RS485Device {
  uint8_t address;
  uint8_t device_type;  // Тип устройства (для расширения функционала)
  String name;
  String uid;
  String firmware;
  bool active;
  unsigned long last_seen;
  
  // Переменные для публикации (зависит от типа устройства)
  String mqtt_prefix;   // Префикс для MQTT (например, "air_control/1")

  // Состояние шторы (device_type == RS485_DEVICE_CURTAIN)
  int position;
  int target_position;
  String state;
  bool moving;
  uint8_t unchanged_motion_polls = 0;
  uint32_t response_timeouts = 0;
  bool online;
  uint8_t missed_responses;
  MeterRetry retry;

  void missedPoll() {
    if (missed_responses < 255) ++missed_responses;
    if (missed_responses >= 3) retry.failed(millis());
  }

  String error;
  unsigned long last_poll;
  bool curtain_inverted;
  unsigned long curtain_button_since[3];
  int16_t temperatures[RS485_MAX_TEMPERATURE_CHANNELS];
  int16_t temperature_corrections[RS485_MAX_TEMPERATURE_CHANNELS];
  bool temperature_valid[RS485_MAX_TEMPERATURE_CHANNELS];
  uint8_t temperature_missed[RS485_MAX_TEMPERATURE_CHANNELS];
  int16_t temperature_samples[RS485_MAX_TEMPERATURE_CHANNELS][3];
  uint8_t temperature_sample_count[RS485_MAX_TEMPERATURE_CHANNELS];
  uint8_t temperature_sample_next[RS485_MAX_TEMPERATURE_CHANNELS];
  uint8_t temperature_channel_count;
  uint8_t temperature_enabled_mask;
  uint32_t temperature_poll_interval_ms;
  unsigned long temperature_last_mqtt_publish[RS485_MAX_TEMPERATURE_CHANNELS];
  // 0 = not detected yet; temperature modules may use different baudrates
  // on the same RS-485 bus.
  uint32_t temperature_baudrate;
  bool temperature_baud_upgrade_attempted;

  // Состояние Modbus-релейной платы (device_type == RS485_DEVICE_RELAY).
  bool kws303l;
  uint8_t kws303l_scan_index;
  uint32_t kws303l_values[10];
  uint16_t kws303l_valid_mask;
  uint8_t relay_channel_count;
  uint8_t relay_input_mask;
  uint8_t relay_output_mask;
  uint32_t relay_poll_interval_ms;

  // Авто-калибровка после bind: 0=idle, 1=open-run, 2=close-run.
  uint8_t calibration_phase;
  unsigned long calibration_since;

  // Указатель на следующее устройство в списке
  RS485Device* next;

  RS485Device() : address(0), device_type(RS485_DEVICE_AIR_CONTROL), active(false), last_seen(0),
                  position(-1), target_position(-1), state("unknown"), moving(false), online(false),
                  missed_responses(0), last_poll(0), curtain_inverted(false),
                  temperature_channel_count(0),
                  temperature_enabled_mask(0), temperature_poll_interval_ms(5000),
                  temperature_baudrate(0),
                  temperature_baud_upgrade_attempted(false),
                  kws303l(false),
                  kws303l_scan_index(0), kws303l_valid_mask(0),
                  relay_channel_count(2), relay_input_mask(0), relay_output_mask(0),
                  relay_poll_interval_ms(1000),
                  calibration_phase(0), calibration_since(0), next(nullptr) {
    for (uint8_t button = 0; button < 3; button++)
      curtain_button_since[button] = 0;
    for (uint8_t param = 0; param < MY485_KWS303L_PARAM_COUNT; param++)
      kws303l_values[param] = 0;
    for (uint8_t channel = 0; channel < RS485_MAX_TEMPERATURE_CHANNELS; channel++) {
      temperatures[channel] = INT16_MIN;
      temperature_corrections[channel] = 0;
      temperature_valid[channel] = false;
      temperature_missed[channel] = 0;
      temperature_last_mqtt_publish[channel] = 0;
      temperature_sample_count[channel] = 0;
      temperature_sample_next[channel] = 0;
      for (uint8_t sample = 0; sample < 3; sample++)
        temperature_samples[channel][sample] = 0;
    }
  }
};

struct RS485DiscoveredDevice {
  String uid;
  String firmware;
  uint8_t device_type;
  unsigned long last_seen;

  RS485DiscoveredDevice() : device_type(RS485_DEVICE_AIR_CONTROL), last_seen(0) {}
};

class MY_485_Model : public BaseModule {
public:
  MY_485_Model();
  void loop();
  void haDiscovery(bool remove);
  bool config_http(String url);
  void val(JsonDocument& root);
  bool socketValuesPage(JsonDocument& root, size_t page) override;
  void dataIn(String addr, String val);

private:
  boolean configJson();
  boolean load();
  boolean save();
  bool saveDevicesFromHttp();
  bool config_http_device();
  void init();
  
  // Работа с устройствами
  void processIncomingData();
  void processCommand(String cmd);
  void handleDeviceResponse(String response, uint8_t device_addr);
  void publishDeviceData(uint8_t device_addr, String variable, String value);
  bool getResponseField(const String& response, const String& key, String& value);
  bool parseUInt(const String& value, int min_value, int max_value, int& result);
  bool parseFloatStrict(const String& value, float& result);
  String deviceTypeName(uint8_t type);
  bool parseCurtainState(RS485Device* dev, const String& response);
  int curtainPosition(RS485Device* dev, int position);
  String curtainState(RS485Device* dev);
  void subscribeCurtainCommands(RS485Device* dev);
  void publishCurtainState(RS485Device* dev);
  void publishCurtainAvailability(RS485Device* dev);
  void publishCurtainDiscovery(RS485Device* dev);
  void publishAirControlDiscovery(RS485Device* dev);
  void removeAirControlDiscovery(RS485Device* dev);
  void publishAllCurtainDiscovery();
  void removeCurtainDiscovery(RS485Device* dev);
  void subscribeRelayCommands(RS485Device* dev);
  
  // Режим ожидания новых подключений
  void mode_waiting_for_new();
  bool assignFreeAddress(uint8_t* free_addr);
  bool validUid(const String& uid);
  void rememberDiscoveredDevice(const String& uid, uint8_t type, const String& firmware);
  void handleBindResponse(const String& response, uint8_t response_address);
  bool assignDiscoveredDevice(const String& uid);
  
  // Управление устройствами
  RS485Device* findDevice(uint8_t address);
  RS485Device* addDevice(uint8_t address, uint8_t type, String name);
  void removeDevice(uint8_t address);
  void updateDeviceLastSeen(uint8_t address);
  bool controlCurtain(uint8_t address, const String& action, int position = -1);
  bool queueCurtainCommand(uint8_t address, const String& action, int position = -1);
  bool processQueuedCommand();
  bool hasQueuedStop();
  void clearPendingRequest();
  void processCurtainButtonFeedback();
  void pollNextDevice();
  void startCurtainCalibration(RS485Device* dev);
  void progressCurtainCalibration(RS485Device* dev);
  
  // Отправка команд
  void sendCommand(uint8_t device_addr, String cmd, uint8_t attempts = 1, bool control = false);
  void sendCommandBroadcast(String cmd);

#ifdef MY_485_NT18B07
  enum NT18B07Request : uint8_t {
    NT18B07_REQUEST_NONE = 0,
    NT18B07_REQUEST_TEMPERATURES,
    NT18B07_REQUEST_SET_AUTO_REPORT,
    NT18B07_REQUEST_SET_ADDRESS,
    NT18B07_REQUEST_SET_BAUD,
    NT18B07_REQUEST_RELAY_INPUTS,
    NT18B07_REQUEST_RELAY_OUTPUTS,
    NT18B07_REQUEST_RELAY_WRITE,
    NT18B07_REQUEST_RELAY_SET_ADDRESS,
    NT18B07_REQUEST_KWS303L_READ,
    NT18B07_REQUEST_KWS303L_RELAY_WRITE
  };
  uint16_t nt18b07Crc(const uint8_t* data, uint8_t length);
  void nt18b07SetBaud(uint32_t baudrate);
  uint32_t nt18b07BaudForAddress(uint8_t address);
  bool nt18b07Loop();
  void nt18b07StartRead(uint8_t address, uint8_t first_channel = 0,
                        uint8_t channel_count = NT18B07_CHANNEL_COUNT);
  void nt18b07StartSetAddress(uint8_t old_address, uint8_t new_address,
                              uint16_t address_register);
  void nt18b07StartConfigureAddress(uint8_t old_address, uint8_t new_address,
                                    uint16_t address_register);
  void applyAddressChange(uint8_t old_address, uint8_t new_address);
  void nt18b07StartSetBaud(uint8_t address, uint32_t baudrate);
  void relayStartRead(uint8_t address, uint8_t function, uint8_t channel_count = 2);
  void relayStartWrite(uint8_t address, uint8_t channel, bool on);
  void relayStartSetAddress(uint8_t old_address, uint8_t new_address);
  void relayProcessResponse(uint8_t address, uint8_t function);
  RS485Device* relayNextDevice();
  void relayStartScan();
  void relayPublishState(RS485Device* dev);
  void relayApplyAddressChange(uint8_t old_address, uint8_t new_address);
  void nt18b07FinishRequest(bool timeout);
  void nt18b07ScheduleNext();
  void nt18b07StartFullScan();
  void nt18b07ProcessTemperatures(uint8_t address);
  uint8_t nt18b07FirstFreeAddress();
  RS485Device* nt18b07NextDevice();
  void publishNT18B07Discovery(RS485Device* dev);
  void removeNT18B07Discovery(RS485Device* dev);
#endif
  
  String baseJson = "/pages_base/my_485.json";
  
  // Параметры модуля
  byte mode = 0;  // 0 = рабочий режим, 1 = ожидание новых подключений
  // MY_485_SERIAL (по умолчанию Serial2)
  // MY_485_BAUDRATE (по умолчанию 9600)
  int response_timeout = 1000;  // Таймаут ответа в мс
  int polling_interval = 10;    // Интервал опроса устройств (секунды)
  
  // Список устройств
  RS485Device* devices = nullptr;
  byte device_count = 0;
  
  // Буферы для работы с портом
  String input_buffer = "";
  bool discard_input_line = false;
  unsigned long waiting_mode_start = 0;
  static const uint8_t MAX_DISCOVERED_DEVICES = 8;
  static const uint8_t MAX_CONFIG_DEVICES = 16;
  RS485DiscoveredDevice discovered_devices[MAX_DISCOVERED_DEVICES];
  uint8_t discovered_count = 0;
  String pending_bind_uid = "";
  uint8_t pending_bind_address = 0;
  unsigned long pending_bind_since = 0;
  bool bind_waiting_to_send = false;
  uint32_t bus_requests = 0, bus_timeouts = 0, bus_wait_ms = 0, queue_full = 0;
  uint8_t pending_address = 0;
  RS485PendingRequest pending_request;
  unsigned long command_guard_until = 0;
  bool command_guard_active = false;
  static const uint8_t MAX_QUEUED_COMMANDS = 4;
  RS485CurtainCommand command_queue[MAX_QUEUED_COMMANDS];
  uint8_t command_queue_head = 0;
  uint8_t command_queue_tail = 0;
  uint8_t command_queue_count = 0;
  uint8_t commands_since_poll = 0;
  
  // Статус
  bool active = false;
  bool shared_bus_locked = false;
  String status_message = "Ready";

  bool lockSharedBus() {
#ifdef RS485_SHARED_BUS
    if (shared_bus_locked) return true;
    shared_bus_locked = rs485SharedBus.acquire();
    return shared_bus_locked;
#else
    return true;
#endif
  }

  void unlockSharedBus() {
#ifdef RS485_SHARED_BUS
    if (!shared_bus_locked) return;
    rs485SharedBus.release();
    shared_bus_locked = false;
#endif
  }

#ifdef MY_485_NT18B07
  NT18B07Request nt18b07_request = NT18B07_REQUEST_NONE;
  uint8_t nt18b07_request_address = 0;
  uint8_t nt18b07_assigned_address = 0;
  uint8_t nt18b07_set_address_old = 0;
  uint8_t nt18b07_set_address_new = 0;
  uint8_t nt18b07_set_address_verify_tries = 0;
  uint16_t nt18b07_address_register = NT18B07_ADDRESS_REGISTER;
  uint8_t nt18b07_auto_report_old = 0;
  uint8_t nt18b07_auto_report_new = 0;
  uint32_t nt18b07_assigned_baud = 0;
  uint8_t nt18b07_pending_address = 0;
  uint8_t nt18b07_response[21] = {};
  uint8_t nt18b07_response_length = 0;
  uint8_t nt18b07_expected_length = 0;
  uint8_t nt18b07_first_channel = 0;
  uint8_t nt18b07_channel_count = NT18B07_CHANNEL_COUNT;
  uint16_t nt18b07_scan_address = 2;
  uint8_t nt18b07_poll_address = 0;
  bool nt18b07_boot_scan = true;
  bool nt18b07_full_scan = false;
  uint8_t nt18b07_scan_baud_phase = 0;
  bool nt18b07_factory_address_mode = false;
  bool relay_scan_active = false;
  uint16_t relay_scan_address = 1;
  uint8_t relay_pending_channel = 0;
  bool relay_pending_state = false;
  uint8_t kws303l_request_param = 0;
  uint8_t kws303l_request_words = 0;
  uint8_t relay_set_address_old = 0;
  uint8_t relay_set_address_new = 0;
  bool nt18b07_address_register_retry = false;
  bool nt18b07_baud_retry = false;
  uint32_t nt18b07_baud_override = 0;
  uint32_t nt18b07_current_baud = 0;
  unsigned long nt18b07_request_started = 0;
  unsigned long nt18b07_next_request = 0;
  unsigned long nt18b07_next_poll = 0;
  unsigned long nt18b07_next_factory_probe = 0;
#endif
};

MY_485_Model::MY_485_Model() {
  name = "MY_485";
  url = "my_485";
  
  configJson();
  load();
#if MY_485_KWS303L_ADDR > 0
  RS485Device* kws303l = findDevice(MY_485_KWS303L_ADDR);
  if (!kws303l) {
    kws303l = addDevice(MY_485_KWS303L_ADDR, RS485_DEVICE_RELAY,
                        MY_485_KWS303L_NAME);
    if (kws303l) save();
  }
  if (kws303l && kws303l->device_type == RS485_DEVICE_RELAY) {
    kws303l->kws303l = true;
    kws303l->relay_channel_count = 1;
  }
#endif
  init();
}

boolean MY_485_Model::configJson() {
  tryLoad("MY_485 page", baseJson, JSON, 8192);
  
  JSON["title"] = name;
  JSON["url"] = "/" + url;
  
  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  configFile.close();

  {
    tryLoad("MY_485 device page", "/pages_base/my_485_device.json", detailJson, 4096);
    detailJson["title"] = "NT18B07 temperature module";
    detailJson["url"] = "/" + url + "_device";

    File detailFile = FileFS.open("/pages/" + url + "_device.json", "w");
    if (!detailFile) {
      to_debug(3, "Failed to open MY_485 device JSON file for writing");
      return false;
    }
    serializeJson(detailJson, detailFile);
    detailFile.close();
  }
  {
    tryLoad("MY_485 NT38D01 page", "/pages_base/my_485_nt38d01.json", detailJson, 4096);
    detailJson["title"] = "NT38D01 temperature module";
    detailJson["url"] = "/" + url + "_nt38d01";
    File detailFile = FileFS.open("/pages/" + url + "_nt38d01.json", "w");
    if (!detailFile) {
      to_debug(3, "Failed to open MY_485 NT38D01 JSON file for writing");
      return false;
    }
    serializeJson(detailJson, detailFile);
    detailFile.close();
  }
  {
    tryLoad("MY_485 curtain page", "/pages_base/my_485_curtain.json", detailJson, 4096);
    detailJson["title"] = "RS-485 curtain";
    detailJson["url"] = "/" + url + "_curtain";

    File detailFile = FileFS.open("/pages/" + url + "_curtain.json", "w");
    if (!detailFile) {
      to_debug(3, "Failed to open MY_485 curtain JSON file for writing");
      return false;
    }
    serializeJson(detailJson, detailFile);
    detailFile.close();
  }
  {
    tryLoad("MY_485 air control page", "/pages_base/my_485_air_control.json", detailJson, 4096);
    detailJson["title"] = "RS-485 air control";
    detailJson["url"] = "/" + url + "_air_control";

    File detailFile = FileFS.open("/pages/" + url + "_air_control.json", "w");
    if (!detailFile) {
      to_debug(3, "Failed to open MY_485 air control JSON file for writing");
      return false;
    }
    serializeJson(detailJson, detailFile);
    detailFile.close();
  }
  {
    tryLoad("MY_485 relay page", "/pages_base/my_485_relay.json", detailJson, 4096);
    detailJson["title"] = "Modbus relay board";
    detailJson["url"] = "/" + url + "_relay";
    File detailFile = FileFS.open("/pages/" + url + "_relay.json", "w");
    if (!detailFile) {
      to_debug(3, "Failed to open MY_485 relay JSON file for writing");
      return false;
    }
    serializeJson(detailJson, detailFile);
    detailFile.close();
  }
  return true;
}

boolean MY_485_Model::load() {
  tryLoad("MY_485 load config", "/config/" + url + ".json", root, 4224);
  
  // serial_port и baudrate теперь из дефайнов в hkl_ea8.h
  loadInt(response_timeout, "response_timeout", root);
  loadInt(polling_interval, "polling_interval", root);
  loadInt(mode, "mode", root);
  loadRetrySettings(root);
  
  // Загружаем список устройств
  if (root.containsKey("devices")) {
    JsonArray devices_arr = root["devices"];
    for (JsonVariant device_json : devices_arr) {
      if (device_count >= MAX_CONFIG_DEVICES) {
        to_debug(2, "MY_485: Device config limit reached", String(MAX_CONFIG_DEVICES));
        break;
      }
      int addr_value = device_json["address"] | 0;
      int type_value = device_json["device_type"] | -1;
      if (addr_value < 1 || addr_value > 254 ||
          type_value < RS485_DEVICE_AIR_CONTROL || type_value > RS485_DEVICE_RELAY) {
        to_debug(2, "MY_485: Invalid device in config", String(addr_value));
        continue;
      }
      uint8_t addr = (uint8_t)addr_value;
      uint8_t type = (uint8_t)type_value;
      String name_str = device_json["name"].as<String>();
      String mqtt_prefix_str = device_json["mqtt_prefix"].as<String>();
      if (name_str.length() == 0) {
        name_str = "Device " + String(addr);
      }
      
      RS485Device* dev = addDevice(addr, type, name_str);
      if (dev) {
        if (mqtt_prefix_str.length() > 0) {
          dev->mqtt_prefix = mqtt_prefix_str;
        }
        if (dev->device_type == RS485_DEVICE_CURTAIN)
          dev->curtain_inverted = device_json["curtain_inverted"] | false;
        // uid/firmware/active are discovery and link-health state.  They are
        // deliberately kept in RAM so a stale scan cannot disable a device
        // after reboot or after a config restore.
        if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
          uint8_t available_mask = (1U << dev->temperature_channel_count) - 1;
          dev->temperature_enabled_mask = (device_json["channel_mask"] | dev->temperature_enabled_mask) & available_mask;
          if (dev->temperature_enabled_mask == 0)
            dev->temperature_enabled_mask = 1;
          uint32_t poll_seconds = device_json["poll_interval"] | 5;
          if (poll_seconds < TEMPERATURE_POLL_INTERVAL_MIN_SECONDS ||
              poll_seconds > TEMPERATURE_POLL_INTERVAL_MAX_SECONDS)
            poll_seconds = 5;
          dev->temperature_poll_interval_ms = poll_seconds * 1000UL;
          uint32_t saved_baudrate = device_json["baudrate"] | 0UL;
          dev->temperature_baudrate = (saved_baudrate == 4800 || saved_baudrate == 9600) ? saved_baudrate : 0;
          JsonArray corrections = device_json["temperature_corrections"];
          for (uint8_t channel = 0; channel < dev->temperature_channel_count; channel++)
            dev->temperature_corrections[channel] = corrections[channel] | 0;
        } else if (dev->device_type == RS485_DEVICE_RELAY) {
          dev->relay_channel_count = dev->kws303l ? 1 : (device_json["channel_count"] | 2);
          if (dev->relay_channel_count != 1 && dev->relay_channel_count != 2 &&
              dev->relay_channel_count != 4 && dev->relay_channel_count != 8)
            dev->relay_channel_count = 2;
          dev->relay_poll_interval_ms = device_json["relay_poll_interval"] | 1000UL;
        }
      }
    }
  }
  
  return true;
}

bool MY_485_Model::save() {
  DynamicJsonDocument root(4224);
  
  // serial_port и baudrate теперь из дефайнов в hkl_ea8.h
  varToDict(response_timeout, "response_timeout", root);
  varToDict(polling_interval, "polling_interval", root);
  varToDict(mode, "mode", root);
  saveRetrySettings(root);
  
  // Сохраняем список устройств
  JsonArray devices_arr = root.createNestedArray("devices");
  RS485Device* dev = devices;
  while (dev) {
    JsonObject dev_obj = devices_arr.createNestedObject();
    dev_obj["address"] = dev->address;
    dev_obj["device_type"] = dev->device_type;
    dev_obj["name"] = dev->name;
    dev_obj["mqtt_prefix"] = dev->mqtt_prefix;
    if (dev->device_type == RS485_DEVICE_CURTAIN) {
      dev_obj["curtain_inverted"] = dev->curtain_inverted;
    } else if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
      dev_obj["channel_mask"] = dev->temperature_enabled_mask;
      dev_obj["poll_interval"] = dev->temperature_poll_interval_ms / 1000UL;
      if (dev->temperature_baudrate != 0)
        dev_obj["baudrate"] = dev->temperature_baudrate;
      JsonArray corrections = dev_obj.createNestedArray("temperature_corrections");
      for (uint8_t channel = 0; channel < dev->temperature_channel_count; channel++)
        corrections.add(dev->temperature_corrections[channel]);
    } else if (dev->device_type == RS485_DEVICE_RELAY) {
      dev_obj["channel_count"] = dev->relay_channel_count;
      dev_obj["relay_poll_interval"] = dev->relay_poll_interval_ms;
    }
    dev = dev->next;
  }
  
  if (root.overflowed()) return false;
  trySave("MY_485 save config", "/config/" + url + ".json", root);
  return true;
}

bool MY_485_Model::saveDevicesFromHttp() {
  String addresses[MAX_CONFIG_DEVICES];
  String types[MAX_CONFIG_DEVICES];
  String names[MAX_CONFIG_DEVICES];
  String prefixes[MAX_CONFIG_DEVICES];
  uint8_t address_count = 0;
  uint8_t type_count = 0;
  uint8_t name_count = 0;
  uint8_t prefix_count = 0;

  for (int i = 0; i < server.args(); i++) {
    String arg_name = server.argName(i);
    if ((arg_name == "device" || arg_name == "device[]") && address_count < MAX_CONFIG_DEVICES) {
      addresses[address_count++] = server.arg(i);
    } else if ((arg_name == "device_device_type" || arg_name == "device_device_type[]") && type_count < MAX_CONFIG_DEVICES) {
      types[type_count++] = server.arg(i);
    } else if ((arg_name == "device_name" || arg_name == "device_name[]") && name_count < MAX_CONFIG_DEVICES) {
      names[name_count++] = server.arg(i);
    } else if ((arg_name == "device_mqtt_prefix" || arg_name == "device_mqtt_prefix[]") && prefix_count < MAX_CONFIG_DEVICES) {
      prefixes[prefix_count++] = server.arg(i);
    }
  }

  uint8_t saved_addresses[MAX_CONFIG_DEVICES];
  uint8_t saved_count = 0;
  for (uint8_t i = 0; i < address_count; i++) {
    int address_value = StringToInt(addresses[i]);
    int type_value = i < type_count ? StringToInt(types[i]) : RS485_DEVICE_AIR_CONTROL;
    if (addresses[i].length() == 0)
      continue;
    if (address_value < 1 || address_value > 254 || type_value < 0 || type_value > RS485_DEVICE_RELAY)
      return false;

    uint8_t address = (uint8_t)address_value;
    bool duplicate = false;
    for (uint8_t j = 0; j < saved_count; j++) {
      if (saved_addresses[j] == address) {
        duplicate = true;
        break;
      }
    }
    if (duplicate)
      return false;

    saved_addresses[saved_count++] = address;
  }

  for (uint8_t i = 0; i < address_count; i++) {
    if (addresses[i].length() == 0)
      continue;
    uint8_t address = (uint8_t)StringToInt(addresses[i]);
    int type_value = i < type_count ? StringToInt(types[i]) : RS485_DEVICE_AIR_CONTROL;
    RS485Device* dev = findDevice(address);
    if (!dev) {
      String device_name = i < name_count ? names[i] : "";
      if (device_name.length() == 0)
        device_name = "Device " + String(address);
      dev = addDevice(address, (uint8_t)type_value, device_name);
    }
    if (!dev)
      return false;

    if (dev->device_type == RS485_DEVICE_CURTAIN && type_value != RS485_DEVICE_CURTAIN)
      removeCurtainDiscovery(dev);
    if (dev->device_type == RS485_DEVICE_AIR_CONTROL && type_value != RS485_DEVICE_AIR_CONTROL)
      removeAirControlDiscovery(dev);
#ifdef MY_485_NT18B07
    if ((dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) &&
        type_value != RS485_DEVICE_NT18B07 && type_value != RS485_DEVICE_NT38D01)
      removeNT18B07Discovery(dev);
#endif
    dev->device_type = (uint8_t)type_value;
    if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
      dev->temperature_channel_count = dev->device_type == RS485_DEVICE_NT38D01 ? NT38D01_CHANNEL_COUNT : NT18B07_CHANNEL_COUNT;
      dev->temperature_enabled_mask &= (1U << dev->temperature_channel_count) - 1;
      if (dev->temperature_enabled_mask == 0) dev->temperature_enabled_mask = 1;
    } else if (dev->device_type == RS485_DEVICE_RELAY) {
      if (dev->relay_channel_count == 0) dev->relay_channel_count = 2;
      if (dev->relay_poll_interval_ms == 0) dev->relay_poll_interval_ms = 1000;
#ifdef MY_485_NT18B07
      subscribeRelayCommands(dev);
#endif
    }
    if (i < name_count && names[i].length() > 0)
      dev->name = names[i];
    if (i < prefix_count && prefixes[i].length() > 0)
      dev->mqtt_prefix = prefixes[i];
    if (dev->device_type == RS485_DEVICE_CURTAIN) {
      subscribeCurtainCommands(dev);
      publishCurtainDiscovery(dev);
    } else if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
#ifdef MY_485_NT18B07
      publishNT18B07Discovery(dev);
#endif
    } else if (dev->device_type == RS485_DEVICE_AIR_CONTROL) {
      publishAirControlDiscovery(dev);
    }
  }

  RS485Device* dev = devices;
  while (dev) {
    RS485Device* next = dev->next;
    bool keep = false;
    for (uint8_t i = 0; i < saved_count; i++) {
      if (saved_addresses[i] == dev->address) {
        keep = true;
        break;
      }
    }
    if (!keep)
      removeDevice(dev->address);
    dev = next;
  }
  return save();
}

void MY_485_Model::init() {
#ifdef MY_485_SERIAL
  input_buffer.reserve(192);
  // Инициализация Serial порта из дефайна
#ifdef MY_485_NT18B07
  // Start with the selected NT38D01 profile; requests switch the port
  // between the selected NT38D01 speed and the regular bus speed.
#ifdef RS485_SHARED_BUS
  rs485SharedBus.begin(MY_485_SERIAL, nt38d01ProtocolProfile().baudrate,
                       MY_485_RX_PIN, MY_485_TX_PIN);
#else
#if defined(MY_485_RX_PIN) && defined(MY_485_TX_PIN)
  MY_485_SERIAL.begin(nt38d01ProtocolProfile().baudrate, SERIAL_8N1, MY_485_RX_PIN, MY_485_TX_PIN);
#else
  MY_485_SERIAL.begin(nt38d01ProtocolProfile().baudrate, SERIAL_8N1);
#endif
#endif
  nt18b07_current_baud = nt38d01ProtocolProfile().baudrate;
#else
#ifdef RS485_SHARED_BUS
  rs485SharedBus.begin(MY_485_SERIAL, MY_485_BAUDRATE, MY_485_RX_PIN, MY_485_TX_PIN);
#else
#if defined(MY_485_RX_PIN) && defined(MY_485_TX_PIN)
  MY_485_SERIAL.begin(MY_485_BAUDRATE, SERIAL_8N1, MY_485_RX_PIN, MY_485_TX_PIN);
#else
  MY_485_SERIAL.begin(MY_485_BAUDRATE, SERIAL_8N1);
#endif
#endif
#endif
#ifdef MY_485_DE_PIN
  pinMode(MY_485_DE_PIN, OUTPUT);
  digitalWrite(MY_485_DE_PIN, LOW);
#endif
  active = true;
#ifdef MY_485_NT18B07
  // Даём RS-485-трансиверу и подключённым модулям стабилизироваться после старта.
  nt18b07_next_request = millis() + 5000;
#endif
  
  if (active) {
    to_debug(2, "MY_485 initialized on MY_485_SERIAL at", String(MY_485_BAUDRATE));
    status_message = "Active";
  } else {
    status_message = "Error: Port not available";
  }
#else
  to_debug(2, "MY_485: MY_485_SERIAL not defined in hkl_ea8.h");
  status_message = "Error: Serial port not configured";
  active = false;
#endif
}

RS485Device* MY_485_Model::findDevice(uint8_t address) {
  RS485Device* dev = devices;
  while (dev) {
    if (dev->address == address) {
      return dev;
    }
    dev = dev->next;
  }
  return nullptr;
}

RS485Device* MY_485_Model::addDevice(uint8_t address, uint8_t type, String name) {
  if (address == 0 || address == 255 || type > RS485_DEVICE_RELAY ||
      device_count >= MAX_CONFIG_DEVICES) {
    return nullptr;
  }
  // Проверяем, не существует ли уже устройство с таким адресом
  if (findDevice(address) != nullptr) {
    return nullptr;
  }
  
  RS485Device* new_dev = new RS485Device();
  new_dev->address = address;
  new_dev->device_type = type;
  new_dev->name = name;
  new_dev->active = true;
  new_dev->last_seen = millis();
  if (type == RS485_DEVICE_CURTAIN) {
    new_dev->mqtt_prefix = "myhome/rs485/curtain/" + String(address);
  } else if (type == RS485_DEVICE_NT18B07 || type == RS485_DEVICE_NT38D01) {
    new_dev->mqtt_prefix = "my_home/heating/nt18b07/" + String(address);
    new_dev->temperature_channel_count = type == RS485_DEVICE_NT38D01 ? NT38D01_CHANNEL_COUNT : NT18B07_CHANNEL_COUNT;
    // Conservative default: only CH1 is read until the installer enables connected sensors.
    new_dev->temperature_enabled_mask = 1;
    new_dev->temperature_poll_interval_ms = MY_485_NT18B07_POLL_INTERVAL_MS;
    // Если шина сконфигурирована на 4800/9600 — сразу используем её для нового
    // NT38D01, иначе остаётся авто-подбор через alternate_baud/upgrade.
    if (type == RS485_DEVICE_NT38D01 &&
        (MY_485_BAUDRATE == 4800 || MY_485_BAUDRATE == 9600))
      new_dev->temperature_baudrate = MY_485_BAUDRATE;
  } else if (type == RS485_DEVICE_RELAY) {
    new_dev->mqtt_prefix = "my_home/rs485/relay/" + String(address);
    new_dev->kws303l = MY_485_KWS303L_ADDR > 0 && address == MY_485_KWS303L_ADDR;
    new_dev->relay_channel_count = new_dev->kws303l ? 1 : 2;
    new_dev->relay_poll_interval_ms = 1000;
  } else {
    new_dev->mqtt_prefix = "air_control/" + String(address);
  }
  
  // Добавляем в начало списка
  new_dev->next = devices;
  devices = new_dev;
  device_count++;

  subscribeCurtainCommands(new_dev);
#ifdef MY_485_NT18B07
  if (type == RS485_DEVICE_RELAY) subscribeRelayCommands(new_dev);
#endif
  if (type == RS485_DEVICE_CURTAIN) {
    publishCurtainDiscovery(new_dev);
  } else if (type == RS485_DEVICE_NT18B07 || type == RS485_DEVICE_NT38D01) {
#ifdef MY_485_NT18B07
    publishNT18B07Discovery(new_dev);
#endif
  } else if (type == RS485_DEVICE_AIR_CONTROL) {
    publishAirControlDiscovery(new_dev);
  }
  
  to_debug(2, "MY_485: Device added", String(address) + " (" + name + ")");
  return new_dev;
}

void MY_485_Model::removeDevice(uint8_t address) {
  RS485Device* dev = devices;
  RS485Device* prev = nullptr;
  
  while (dev) {
    if (dev->address == address) {
      removeCurtainDiscovery(dev);
      removeAirControlDiscovery(dev);
#ifdef MY_485_NT18B07
      removeNT18B07Discovery(dev);
#endif
      if (pending_address == address) {
        clearPendingRequest();
      }
      if (prev) {
        prev->next = dev->next;
      } else {
        devices = dev->next;
      }
      delete dev;
      device_count--;
      to_debug(2, "MY_485: Device removed", String(address));
      return;
    }
    prev = dev;
    dev = dev->next;
  }
}

void MY_485_Model::updateDeviceLastSeen(uint8_t address) {
  RS485Device* dev = findDevice(address);
  if (dev) {
    dev->last_seen = millis();
    dev->active = true;
    dev->online = true;
    dev->missed_responses = 0;
    dev->retry.reset();
  }
}

bool MY_485_Model::assignFreeAddress(uint8_t* free_addr) {
  // Адреса 0 и 255 зарезервированы протоколом
  for (uint16_t addr = 1; addr <= 254; addr++) {
    if (findDevice(addr) == nullptr) {
      *free_addr = (uint8_t)addr;
      return true;
    }
  }
  return false;
}


void MY_485_Model::clearPendingRequest() {
  if (pending_address) bus_wait_ms += millis() - pending_request.sent_at;
  pending_address = 0;
  pending_request = RS485PendingRequest();
}

void MY_485_Model::sendCommand(uint8_t device_addr, String cmd, uint8_t attempts, bool control) {
  if (!active) return;
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) return;
#endif
  
#ifdef MY_485_SERIAL
  // Незавершённый ответ предыдущего запроса не должен попасть в новый.
  input_buffer = "";
  discard_input_line = false;
  String full_cmd = String(device_addr) + ":" + cmd + "\r\n";
#ifdef MY_485_DE_PIN
  digitalWrite(MY_485_DE_PIN, HIGH);
  delayMicroseconds(100);
#endif
  MY_485_SERIAL.print(full_cmd);
#ifdef MY_485_DE_PIN
  MY_485_SERIAL.flush();
  delayMicroseconds(100);
  digitalWrite(MY_485_DE_PIN, LOW);
#endif
  to_debug(3, "MY_485 send", full_cmd);
  if (device_addr > 0) {
    ++bus_requests;
    pending_address = device_addr;
    pending_request.address = device_addr;
    pending_request.command = cmd;
    pending_request.sent_at = millis();
    pending_request.attempts = attempts;
    pending_request.control = control;
  } else if (!(mode == 1 && pending_bind_address)) {
    unlockSharedBus();
  }
#endif
}

void MY_485_Model::sendCommandBroadcast(String cmd) {
  // Отправка команды на адрес 0 (broadcast)
  sendCommand(0, cmd);
}


bool MY_485_Model::getResponseField(const String& response, const String& key, String& value) {
  String token = key + "=";
  int search_from = 0;

  while (search_from < response.length()) {
    int start = response.indexOf(token, search_from);
    if (start < 0) return false;

    if (start == 0 || response[start - 1] == ' ') {
      int value_start = start + token.length();
      int value_end = response.indexOf(' ', value_start);
      if (value_end < 0) value_end = response.length();
      if (value_end > value_start) {
        value = response.substring(value_start, value_end);
        return true;
      }
      return false;
    }

    search_from = start + token.length();
  }

  return false;
}

bool MY_485_Model::parseUInt(const String& value, int min_value, int max_value, int& result) {
  if (value.length() == 0) return false;

  int parsed = 0;
  for (int i = 0; i < value.length(); i++) {
    if (value[i] < '0' || value[i] > '9') return false;
    parsed = parsed * 10 + (value[i] - '0');
    if (parsed > max_value) return false;
  }

  if (parsed < min_value) return false;
  result = parsed;
  return true;
}

bool MY_485_Model::parseFloatStrict(const String& value, float& result) {
  if (value.length() == 0) return false;

  char* end = nullptr;
  result = strtof(value.c_str(), &end);
  if (end == value.c_str()) return false;
  while (*end == ' ' || *end == '\t') end++;
  return *end == '\0' && !isnan(result) && !isinf(result);
}

String MY_485_Model::deviceTypeName(uint8_t type) {
  if (type == RS485_DEVICE_CURTAIN) return "Curtain";
  if (type == RS485_DEVICE_NT18B07) return "NT18B07";
  if (type == RS485_DEVICE_NT38D01) return "NT38D01";
  if (type == RS485_DEVICE_RELAY) return "Modbus Relay";
  return "Air Control";
}


void MY_485_Model::loop() {
  if (!active) return;
#ifdef RS485_SHARED_BUS
  if (!lockSharedBus()) {
    yield();
    return;
  }
#endif

  processCurtainButtonFeedback();

#ifdef MY_485_NT18B07
  if (nt18b07Loop()) {
    yield();
    return;
  }
#endif
  
  // Обрабатываем входящие данные
  processIncomingData();

  // Таймаут авто-калибровки (2 мин на фазу — хватает полному открытию/закрытию).
  for (RS485Device* d = devices; d; d = d->next) {
    if (d->calibration_phase != 0 && millis() - d->calibration_since > 120000UL) {
      d->calibration_phase = 0;
      status_message = "Calibration timed out for " + d->name;
    }
  }

  // В зависимости от режима
  if (mode == 1) {
    // Режим ожидания новых подключений
    mode_waiting_for_new();
  } else {
    // В линии находится только один запрос; следующий отправляется после ответа/таймаута
    pollNextDevice();
  }

#ifdef RS485_SHARED_BUS
  if (pending_address == 0 && !(mode == 1 && pending_bind_address)
#ifdef MY_485_NT18B07
      && nt18b07_request == NT18B07_REQUEST_NONE
#endif
  ) unlockSharedBus();
#endif
  
  yield();
}


void MY_485_Model::val(JsonDocument& root) {
  for (size_t page = 0; socketValuesPage(root, page); ++page) {}
}

bool MY_485_Model::socketValuesPage(JsonDocument& root, size_t page) {
  if (page == 0) {
    JsonObject data = root.createNestedObject();
    data["href"] = "/#" + url;
    data["title"] = name + " · Шина RS-485";

    JsonArray array2 = data.createNestedArray("data");

    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".status";
      item["type"] = "in.text";
      item["val"] = status_message;
    }

    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".mode";
      item["type"] = "in.text";
      item["val"] = mode == 0 ? "Normal" : "Waiting";
    }

    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".device_count";
      item["type"] = "in.text";
      item["val"] = device_count;
    }

    return true;
  }
  if (page > device_count) return false;

  // Сортируем только карточки. Порядок опроса шины не меняем.
  RS485Device* ordered[MAX_CONFIG_DEVICES];
  size_t count = 0;
  for (RS485Device* dev = devices; dev && count < MAX_CONFIG_DEVICES; dev = dev->next) {
    size_t i = count++;
    while (i && ordered[i - 1]->address > dev->address) {
      ordered[i] = ordered[i - 1];
      --i;
    }
    ordered[i] = dev;
  }
  if (page > count) return false;
  RS485Device* current_device = ordered[page - 1];
  String title = current_device->name;
  if (!title.length()) title = deviceTypeName(current_device->device_type);
  // Старый интерфейс вставляет заголовок как HTML.
  title.replace("&", "&amp;");
  title.replace("<", "&lt;");
  title.replace(">", "&gt;");
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = title + " · RS-485 · Адрес " + String(current_device->address);
  JsonArray array2 = data.createNestedArray("data");
  if (current_device->device_type == RS485_DEVICE_AIR_CONTROL) {
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(current_device->address) + ".temperature";
      item["type"] = "in.text";
      item["val"] = "-";
      item["mqtt"] = current_device->mqtt_prefix + "/temperature";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(current_device->address) + ".humidity";
      item["type"] = "in.text";
      item["val"] = "-";
      item["mqtt"] = current_device->mqtt_prefix + "/humidity";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(current_device->address) + ".pressure";
      item["type"] = "in.text";
      item["val"] = "-";
      item["mqtt"] = current_device->mqtt_prefix + "/pressure";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(current_device->address) + ".angle";
      item["type"] = "in.text";
      item["val"] = "-";
      item["mqtt"] = current_device->mqtt_prefix + "/angle";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(current_device->address) + ".valve_angle";
      item["type"] = "in.text";
      item["val"] = "-";
      item["mqtt"] = current_device->mqtt_prefix + "/valve_angle";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(current_device->address) + ".valve_state";
      item["type"] = "in.text";
      item["val"] = "-";
      item["mqtt"] = current_device->mqtt_prefix + "/valve_state";
    }
  }
  else if (current_device->device_type == RS485_DEVICE_CURTAIN) {
    String devBase = url + ".dev" + String(current_device->address);
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = devBase + ".online";
      item["type"] = "in.didgi";
      item["title"] = current_device->name + " online";
      item["val"] = current_device->online ? 255 : 0;
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = devBase + ".state";
      item["type"] = "in.text";
      item["title"] = current_device->name + " state";
      item["val"] = curtainState(current_device);
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = devBase + ".position";
      item["type"] = "out.text";
      item["title"] = current_device->name + " position";
      item["val"] = curtainPosition(current_device, current_device->position);
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = devBase + ".open";
      item["type"] = "out.didgi";
      item["title"] = current_device->name + ": Open";
      item["val"] = 0;
      item["on"] = "OPEN";
      item["off"] = "OPEN";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = devBase + ".close";
      item["type"] = "out.didgi";
      item["title"] = current_device->name + ": Close";
      item["val"] = 0;
      item["on"] = "CLOSE";
      item["off"] = "CLOSE";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = devBase + ".stop";
      item["type"] = "out.didgi";
      item["title"] = current_device->name + ": Stop";
      item["val"] = 0;
      item["on"] = "STOP";
      item["off"] = "STOP";
    }
  }
  else if (current_device->device_type == RS485_DEVICE_NT18B07 || current_device->device_type == RS485_DEVICE_NT38D01) {
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(current_device->address) + ".online";
      item["type"] = "in.didgi";
      item["val"] = current_device->online ? 255 : 0;
    }
    for (uint8_t channel = 0; channel < current_device->temperature_channel_count; channel++) {
      if (!(current_device->temperature_enabled_mask & (1U << channel))) continue;
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(current_device->address) + ".temperature" + String(channel + 1);
      item["type"] = "in.analog";
      item["title"] = current_device->name + " CH" + String(channel + 1);
      item["units"] = "°C";
      if (current_device->temperature_valid[channel])
        item["val"] = String((current_device->temperatures[channel] + current_device->temperature_corrections[channel]) / 10.0f, 1);
      else
        item["val"] = "";
      item["mqtt"] = current_device->mqtt_prefix + "/temperature/" + String(channel + 1);
    }
  }
  else if (current_device->device_type == RS485_DEVICE_RELAY) {
    String devBase = url + ".dev" + String(current_device->address);
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = devBase + ".online";
      item["type"] = "in.didgi";
      item["title"] = current_device->name + " online";
      item["val"] = current_device->online ? 255 : 0;
    }
    for (uint8_t channel = 0; channel < current_device->relay_channel_count; channel++) {
      JsonObject input = array2.createNestedObject();
      input["code"] = devBase + ".input" + String(channel + 1);
      input["type"] = "in.didgi";
      input["title"] = current_device->name + " IN" + String(channel + 1);
      input["val"] = (current_device->relay_input_mask & (1U << channel)) ? 255 : 0;
      input["mqtt"] = current_device->mqtt_prefix + "/input/" + String(channel + 1);
      JsonObject output = array2.createNestedObject();
      output["code"] = devBase + ".output" + String(channel + 1);
      output["type"] = "out.didgi";
      output["title"] = current_device->name + " OUT" + String(channel + 1);
      output["val"] = (current_device->relay_output_mask & (1U << channel)) ? 255 : 0;
      output["on"] = "1";
      output["off"] = "0";
      output["mqtt"] = current_device->mqtt_prefix + "/output/" + String(channel + 1);
    }
    if (current_device->kws303l) {
      for (uint8_t param_index = 0; param_index < MY485_KWS303L_PARAM_COUNT; param_index++) {
        if (param_index == 9) continue;
        const MY485KWS303LParam& param = MY485_KWS303L_PARAMS[param_index];
        JsonObject item = array2.createNestedObject();
        item["code"] = devBase + "." + param.key;
        item["type"] = "in.analog";
        item["title"] = current_device->name + ": " + param.title;
        item["units"] = param.units;
        if (current_device->kws303l_valid_mask & (1U << param_index))
          item["val"] = String(current_device->kws303l_values[param_index] * param.scale, 3);
        else
          item["val"] = "";
        item["mqtt"] = current_device->mqtt_prefix + "/meter/" + param.key;
      }
    }
  }
  return true;
}

void MY_485_Model_init() {
  addModel(new MY_485_Model());
}

// Определения методов, вынесенных в подмодули (включаются ПОСЛЕ класса).
#include "my_485/ha_discovery.h"
#include "my_485/curtain.h"
#include "my_485/bind.h"
#include "my_485/protocol.h"
#include "my_485/nt18b07.h"
#include "my_485/relay.h"
#include "my_485/http.h"

#endif
