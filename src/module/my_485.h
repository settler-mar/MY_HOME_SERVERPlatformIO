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
#include "my_485/custom_limits.h"
#if MY_485_CUSTOM_MODBUS_ENABLED
#include "my_485/custom_transport.h"
#include "my_485/custom_runtime.h"
#if defined(ESP32) && !defined(MY_485_NT18B07)
#include <driver/uart.h>
#endif
#endif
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

#ifdef LOCAL_ADDRESS_ID
#include "my_485/device_slots.h"
#endif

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
#ifdef LOCAL_ADDRESS_ID
  uint8_t slot;
#endif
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
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override;
#endif
  void loop();
#if MY_485_CUSTOM_MODBUS_ENABLED
  void loopFast() override;
#endif
  void haDiscovery(bool remove);
  bool config_http(String url);
  void val(JsonDocument& root);
  bool socketValuesPage(JsonDocument& root, size_t page) override;
#if MY_485_CUSTOM_MODBUS_ENABLED
  bool uniqueValuesPage(size_t page) override { return page > device_count; }
#endif
  void dataIn(const String &addr, const String &val);

private:
  boolean configJson();
  boolean load();
#ifdef LOCAL_ADDRESS_ID
  bool slotsValid = true;
  static constexpr size_t configBytes = 4864;
#else
  static constexpr size_t configBytes = 4224;
#endif
  boolean save();
  void writeBusSettings(JsonDocument &root);
  void writeDevice(JsonObject dev_obj, RS485Device *dev);
  RS485Device *createDevice(uint8_t address, uint8_t type, const String &name);
  void registerDevice(RS485Device *dev);
#ifdef LOCAL_ADDRESS_ID
  bool commitDevices(String *addresses, String *types, String *names,
                     byte count, byte remove = 0, bool keep = false);
#endif
  uint32_t bus_revision = random(1, 0x7fffffff);
  bool assigningAddress() {
#ifdef MY_485_NT18B07
    if (nt18b07_pending_address || nt18b07_set_address_verify_tries ||
        nt18b07_request == NT18B07_REQUEST_SET_AUTO_REPORT ||
        nt18b07_request == NT18B07_REQUEST_RELAY_SET_ADDRESS) return true;
#endif
    return pending_bind_address != 0;
  }
  bool addressPending(byte address) {
    if (pending_bind_address == address) return true;
#ifdef MY_485_NT18B07
    if ((nt18b07_pending_address && (address == 1 || nt18b07_pending_address == address)) ||
        (nt18b07_set_address_verify_tries &&
         (nt18b07_set_address_old == address || nt18b07_set_address_new == address)) ||
        (nt18b07_request == NT18B07_REQUEST_SET_AUTO_REPORT &&
         (nt18b07_auto_report_old == address || nt18b07_auto_report_new == address)) ||
        (nt18b07_request == NT18B07_REQUEST_RELAY_SET_ADDRESS && relay_set_address_new == address))
      return true;
#endif
    return false;
  }
#ifdef RS485_SHARED_BUS
  bool ownsBusAddress(byte address) override {
    return findDevice(address) || addressPending(address)
#if MY_485_CUSTOM_MODBUS_ENABLED
      || custom_runtime.findDevice(address)
#endif
      ;
  }
#endif
  int saveDevicesFromHttp();
  bool config_http_device();
  void init();
  void loopBus();
  
  // Работа с устройствами
  void processIncomingData();
  void processCommand(String cmd);
  void handleDeviceResponse(String response, uint8_t device_addr);
  uint16_t publishing_state = UINT16_MAX;
  static uint8_t localNumber(const RS485Device *dev) {
#ifdef LOCAL_ADDRESS_ID
    return LocalAddress::busSlots.names[dev->slot];
#else
    return dev->address;
#endif
  }
  void publishControlState(uint8_t address, uint8_t output, const String& name, const String& value);
  void publishDeviceData(uint8_t device_addr, String variable, String value);
  bool getResponseField(const String& response, const String& key, String& value);
  bool parseUInt(const String& value, int min_value, int max_value, int& result);
  bool parseFloatStrict(const String& value, float& result);
  String deviceTypeName(uint8_t type);
  bool parseCurtainState(RS485Device* dev, const String& response);
  int curtainPosition(RS485Device* dev, int position);
  String curtainState(RS485Device* dev);
  void publishCurtainState(RS485Device* dev);
  void publishCurtainAvailability(RS485Device* dev);
  void publishCurtainDiscovery(RS485Device* dev);
  void publishAirControlDiscovery(RS485Device* dev);
  void removeAirControlDiscovery(RS485Device* dev);
  void publishAllCurtainDiscovery();
  void removeCurtainDiscovery(RS485Device* dev);
  
  // Режим ожидания новых подключений
  void mode_waiting_for_new();
  bool assignFreeAddress(uint8_t* free_addr);
  bool validUid(const String& uid);
  void rememberDiscoveredDevice(const String& uid, uint8_t type, const String& firmware);
  void handleBindResponse(const String& response, uint8_t response_address);
  bool assignDiscoveredDevice(const String& uid);
  
  // Управление устройствами
  RS485Device* findDevice(uint8_t address);
  RS485Device* addDevice(uint8_t address, uint8_t type, String name, int slot = -1, bool register_now = true);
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

#if MY_485_CUSTOM_MODBUS_ENABLED
  CustomModbusRead custom_read;
  CustomModbusRuntime custom_runtime;
  bool customRuntimeBusy() { return custom_service_active || custom_runtime.busy() ||
                                    custom_read.phase != CustomModbusRead::Phase::Idle; }
  bool customDeviceAvailable(uint8_t address, uint8_t slot);
  bool customWrite(uint8_t address, uint8_t channel, double value, bool mqtt = false);
  bool customScanStart(uint8_t firstAddress, uint8_t lastAddress, uint8_t fc,
                       uint16_t firstReg, uint16_t lastReg, uint16_t timeoutMs,
                       uint32_t baud = 0, bool allBauds = false, bool serviceConfirmed = false,
                       uint8_t format = 0, bool page = false, uint32_t offset = 0);
  bool customServiceAvailable();
  uint32_t customOperatingBaud() const { return custom_operating_baud; }
  uint32_t customOperatingTarget() const { return custom_operating_target; }
  bool customOperatingAvailable();
  bool customSetOperatingBaud(uint32_t baud, bool confirmed);
  bool customOperatingLoop();
  bool customLegacyAvailable() const {
    return custom_operating_baud == MY_485_BAUDRATE && custom_operating_target == MY_485_BAUDRATE &&
           !custom_service_active && !(custom_runtime.scan.active && custom_runtime.scan.service);
  }
  uint32_t custom_operating_baud = MY_485_BAUDRATE, custom_operating_target = MY_485_BAUDRATE;
  uint32_t custom_operating_since = 0, custom_operating_quiet = 0;
  void customRuntimeRevokeMqtt();
  bool customServiceLoop();
  bool customServiceSwitch(uint32_t baud, uint8_t format = 0);
  bool customServiceRestore();
  bool custom_service_active = false;
  uint32_t custom_service_baud = MY_485_BAUDRATE;
  uint8_t custom_service_format = 0;
  uint32_t custom_service_started = 0, custom_service_quiet = 0;
  bool custom_input_from_mailbox = false;
  uint32_t custom_input_queued_at = 0;
  uint32_t custom_mqtt_generation = 0, custom_mqtt_revision = 0;
  uint64_t custom_mqtt_token = 0;
  String customMqttWriteToken();
  void customRuntimeMqttTick();
#ifdef MQTT_CLIENT
  void customRuntimeCollectMqtt(MqttTopicSet& out);
#endif
  void customScanCancel();
  void customRuntimeSchedule();
  void customRuntimeComplete();
  bool custom_runtime_pending = false;
  bool custom_scan_turn = false;
  bool custom_legacy_turn = true;
  uint32_t custom_write_queued_at = 0;
  bool customRuntimeClaim();
  void customRuntimeLoad();
  bool config_http_custom(const String& path);
  void customRuntimePublish(CustomModbusRuntime::Device& dev, uint8_t index);
  void customRuntimeAvailability(CustomModbusRuntime::Device& dev);
  bool customRuntimeDataIn(const String& addr,const String& val);
  bool customDispatchOtherTask(const String& addr, const String& val);
  void customDrainInput();
  void customInputRefreshTopics();
#if defined(ESP32) && defined(TWO_CORE)
  struct CustomInput {
    char address[128], value[72];
    uint32_t queuedAt, revision;
    uint8_t target;
    bool stop, legacy;
  };
  static const uint8_t customInputCapacity = 4;
  CustomInput customInput[customInputCapacity];
  uint8_t customInputCount = 0;
  uint32_t customInputRevision = 0, customInputDrops = 0;
  struct CustomInputTopic { uint32_t hash; uint8_t target; };
  CustomInputTopic customInputTopics[MAX_CONFIG_DEVICES];
  uint8_t customInputTopicCount = 0;
  portMUX_TYPE customInputLock = portMUX_INITIALIZER_UNLOCKED;
#endif
  bool customRuntimeSocketValues(JsonDocument& root,uint8_t page);
  void customRuntimeDiscovery(bool remove);
  void customRuntimeRetire(uint8_t slot, uint8_t number, uint64_t mask);
  void customRuntimeDiscoveryTick();
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  uint64_t custom_ha_remove[16] = {};
  uint8_t custom_ha_names[16] = {};
  uint16_t custom_ha_publish = 0;
  uint8_t custom_ha_index = 0;
  uint32_t custom_ha_next = 0;
  std::unique_ptr<DynamicJsonDocument> custom_ha_metadata;
  uint8_t custom_ha_metadata_id = 0;
#endif
  uint32_t customInputDropCount() {
#if defined(ESP32) && defined(TWO_CORE)
    portENTER_CRITICAL(&customInputLock);
    const uint32_t count = customInputDrops;
    portEXIT_CRITICAL(&customInputLock);
    return count;
#else
    return 0;
#endif
  }
  bool customReadStart(const ModbusRtu::Request& request, uint16_t timeout_ms);
  void customReadCancel();
  bool customReadSupported();
  bool customReadOccupied(uint8_t address);
  bool customReadMotion();
  bool customReadLoop();
#endif

  bool lockSharedBus() {
#if MY_485_CUSTOM_MODBUS_ENABLED
    if (custom_service_active || (custom_runtime.scan.active && custom_runtime.scan.service) ||
        custom_read.ownsBus() || custom_read.phase == CustomModbusRead::Phase::Noise) return false;
#endif
#ifdef RS485_SHARED_BUS
    if (shared_bus_locked) return true;
    shared_bus_locked = rs485SharedBus.acquire();
    return shared_bus_locked;
#else
    return true;
#endif
  }

  void unlockSharedBus() {
#if MY_485_CUSTOM_MODBUS_ENABLED
    if (custom_service_active) return;
#endif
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
#ifdef LOCAL_ADDRESS_ID
  const String path = "/config/" + url + ".json";
  slotsValid = load() || (!FileFS.exists(path) && !FileFS.exists(path + ".bak"));
#else
  load();
#endif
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
#if MY_485_CUSTOM_MODBUS_ENABLED
  customRuntimeLoad();
#endif
}

boolean MY_485_Model::configJson() {
  tryLoad("MY_485 page", baseJson, JSON, 8192);
  
  JSON["title"] = name;
  JSON["url"] = "/" + url;
#if MY_485_CUSTOM_MODBUS_ENABLED
  JSON["sub-menu"] = "/pages/my_485_custom_nav.json";
#endif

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
    tryLoad("MY_485 relay page", "/pages_base/my_485_relay.json", detailJson, 6656);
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
#if MY_485_CUSTOM_MODBUS_ENABLED
  // Templates are already complete schemas. Copy without parsing into RAM.
  static const char* const customPages[] = {
    "/pages_base/my_485_custom.json",
    "/pages_base/my_485_custom_device.json",
    "/pages_base/my_485_custom_nav.json",
    "/pages_base/my_485_custom_scan.json",
    "/pages_base/my_485_custom_template.json",
    "/pages_base/my_485_custom_templates.json"
  };
  for (const char* page : customPages) {
    File source = FileFS.open(page, "r");
    const String destination = "/pages/" + String(page + 12);
    if (!source) return false;
    File target = FileFS.open(destination, "w");
    if (!target) return false;
    uint8_t buffer[128];
    while (source.available()) {
      const size_t count = source.read(buffer, sizeof(buffer));
      if (!count || target.write(buffer, count) != count) return false;
    }
    target.close();
    source.close();
  }
#endif
  return true;
}

boolean MY_485_Model::load() {
  tryLoad("MY_485 load config", "/config/" + url + ".json", root, configBytes);
#ifdef LOCAL_ADDRESS_ID
  LocalAddress::BusSlots slots;
  if (!root.is<JsonObject>() || !loadBusSlots(root.as<JsonVariantConst>(), slots))
    return false;
  for (JsonObjectConst row : root["devices"].as<JsonArrayConst>())
    if (otherBusOwner(row["address"].as<uint8_t>())) return false;
  LocalAddress::busSlots = slots;
#endif
  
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
      const char *mqtt_prefix_str = device_json["mqtt_prefix"] | "";
      if (name_str.length() == 0) {
        name_str = "Device " + String(addr);
      }
      
#ifdef LOCAL_ADDRESS_ID
      int slot = device_json["slot"] | LocalAddress::busSlots.find(addr);
      RS485Device* dev = addDevice(addr, type, name_str, slot, false);
      if (!dev) return false;
#else
      RS485Device* dev = addDevice(addr, type, name_str, -1, false);
#endif
      if (dev) {
        String prefix = mqtt_prefix_str;
        if ((type == RS485_DEVICE_CURTAIN && prefix == "myhome/rs485/curtain/" + String(addr)) ||
            ((type == RS485_DEVICE_NT18B07 || type == RS485_DEVICE_NT38D01) &&
             prefix == "my_home/heating/nt18b07/" + String(addr)) ||
            (type == RS485_DEVICE_RELAY && prefix == "my_home/rs485/relay/" + String(addr)) ||
            (type == RS485_DEVICE_AIR_CONTROL && prefix == "air_control/" + String(addr))) {
          prefix = "";
        }
        dev->mqtt_prefix = std::move(prefix);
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
        registerDevice(dev);
      }
    }
  }
  
  return true;
}

bool MY_485_Model::save() {
  ++bus_revision;
  DynamicJsonDocument root(configBytes);
#ifdef LOCAL_ADDRESS_ID
  if (!slotsValid) return false;
  saveBusSlots(root, LocalAddress::busSlots);
#endif
  
  writeBusSettings(root);
  JsonArray devices_arr = root.createNestedArray("devices");
  for (RS485Device *dev = devices; dev; dev = dev->next)
    writeDevice(devices_arr.createNestedObject(), dev);

  if (root.overflowed()) return false;
  trySave("MY_485 save config", "/config/" + url + ".json", root);
  return true;
}

void MY_485_Model::writeBusSettings(JsonDocument &root) {
  // serial_port и baudrate теперь из дефайнов в hkl_ea8.h
  varToDict(response_timeout, "response_timeout", root);
  varToDict(polling_interval, "polling_interval", root);
  varToDict(mode, "mode", root);
  saveRetrySettings(root);
}

void MY_485_Model::writeDevice(JsonObject dev_obj, RS485Device *dev) {
  dev_obj["address"] = dev->address;
#ifdef LOCAL_ADDRESS_ID
  dev_obj["slot"] = dev->slot;
#endif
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
}

#ifdef LOCAL_ADDRESS_ID
// Сначала записать карту и список. До успешной записи не менять подписки и рабочий список.
bool MY_485_Model::commitDevices(String *addresses, String *types, String *names,
                                 byte count, byte remove, bool keep) {
  if (!slotsValid || count > MAX_CONFIG_DEVICES) return false;
#if MY_485_CUSTOM_MODBUS_ENABLED
  if (!customLegacyAvailable()) return false;
#endif
  LocalAddress::BusSlots slots = LocalAddress::busSlots;
  std::unique_ptr<RS485Device> added[MAX_CONFIG_DEVICES];
  RS485Device *current[MAX_CONFIG_DEVICES] = {};
  DynamicJsonDocument root(configBytes);
  writeBusSettings(root);
  JsonArray rows = root.createNestedArray("devices");
  uint16_t retained = 0;
  if (keep) {
    for (auto *dev = devices; dev; dev = dev->next) {
      if (dev->address == remove) continue;
      retained |= 1U << dev->slot;
      writeDevice(rows.createNestedObject(), dev);
    }
  }
  for (byte i = 0; i < count; ++i) {
    if (!addresses[i].length()) continue;
    const byte address = addresses[i].toInt();
    const byte type = types[i].toInt();
    auto *dev = findDevice(address);
    if (!dev) {
#if MY_485_CUSTOM_MODBUS_ENABLED
      if (custom_runtime.findDevice(address)) return false;
#endif
      int slot = slots.add(address);
      if (slot < 0 || otherBusOwner(address) || addressPending(address)) return false;
      if (!names[i].length()) names[i] = "Device " + String(address);
      added[i].reset(createDevice(address, type, names[i]));
      dev = added[i].get();
      if (!dev) return false;
      dev->slot = slot;
    }
    if (dev->device_type != type || (retained & (1U << dev->slot))) return false;
    retained |= 1U << dev->slot;
    current[i] = dev;
    JsonObject row = rows.createNestedObject();
    writeDevice(row, dev);
    if (names[i].length()) row["name"] = names[i];
  }
  saveBusSlots(root, slots);
  if (root.overflowed() || !saveJsonFileAtomic("/config/" + url + ".json", root)) return false;
  ++bus_revision;
  for (auto *dev = devices; dev;) {
    auto *next = dev->next;
    if (!(retained & (1U << dev->slot))) removeDevice(dev->address);
    dev = next;
  }
  for (byte i = 0; i < count; ++i) {
    auto *dev = current[i];
    if (!dev) continue;
    if (names[i].length()) dev->name = std::move(names[i]);
    if (added[i]) {
      __atomic_store_n(LocalAddress::busSlots.names + dev->slot, slots.names[dev->slot], __ATOMIC_RELAXED);
      added[i].release();
      dev->next = devices;
      devices = dev;
      ++device_count;
    }
    registerDevice(dev);
  }
  return true;
}
#endif

int MY_485_Model::saveDevicesFromHttp() {
  String addresses[MAX_CONFIG_DEVICES];
  String types[MAX_CONFIG_DEVICES];
  String names[MAX_CONFIG_DEVICES];
  int prefix_args[MAX_CONFIG_DEVICES];
  uint8_t address_count = 0;
  uint8_t type_count = 0;
  uint8_t name_count = 0;
  uint8_t prefix_count = 0;

  for (int i = 0; i < server.args(); i++) {
    String arg_name = server.argName(i);
    if (arg_name == "device" || arg_name == "device[]") {
      if (address_count >= MAX_CONFIG_DEVICES) return 400;
      addresses[address_count++] = server.arg(i);
    } else if (arg_name == "device_device_type" || arg_name == "device_device_type[]") {
      if (type_count >= MAX_CONFIG_DEVICES) return 400;
      types[type_count++] = server.arg(i);
    } else if (arg_name == "device_name" || arg_name == "device_name[]") {
      if (name_count >= MAX_CONFIG_DEVICES) return 400;
      names[name_count++] = server.arg(i);
    } else if (arg_name == "device_mqtt_prefix" || arg_name == "device_mqtt_prefix[]") {
      if (prefix_count >= MAX_CONFIG_DEVICES) return 400;
      prefix_args[prefix_count++] = i;
    }
  }

  if (!address_count || (type_count && type_count != address_count) ||
      (name_count && name_count != address_count) || (prefix_count && prefix_count != address_count))
    return 400;

  uint8_t saved_addresses[MAX_CONFIG_DEVICES];
  uint8_t saved_count = 0, required = device_count;
  for (uint8_t i = 0; i < address_count; i++) {
    int address_value, type_value = RS485_DEVICE_AIR_CONTROL;
    if (addresses[i].length() == 0) {
      if (prefix_count && server.arg(prefix_args[i]).length()) return 400;
      continue;
    }
    if ((i < type_count && !parseUInt(types[i], 0, RS485_DEVICE_RELAY, type_value)) ||
        !parseUInt(addresses[i], 1, type_value == RS485_DEVICE_RELAY ? 247 : 254, address_value))
      return 400;

    uint8_t address = (uint8_t)address_value;
    bool duplicate = false;
    for (uint8_t j = 0; j < saved_count; j++) {
      if (saved_addresses[j] == address) {
        duplicate = true;
        break;
      }
    }
    if (duplicate)
      return 400;

    if (otherBusOwner(address) || addressPending(address)) return 400;
    RS485Device* current = findDevice(address);
    if (prefix_count) {
      const String prefix = server.arg(prefix_args[i]);
      if (current ? prefix != current->mqtt_prefix : prefix.length() != 0) return 400;
    }
#ifdef LOCAL_ADDRESS_ID
    if (!slotsValid || (current && current->device_type != type_value) ||
        (!current && (LocalAddress::busSlots.find(address) >= 0 ||
         required - device_count >= LocalAddress::busSlots.available()))) return 400;
#endif
    if (!current && ++required > MAX_CONFIG_DEVICES) return 400;
    if (!type_count && current && current->device_type != RS485_DEVICE_AIR_CONTROL)
      return 400;
    saved_addresses[saved_count++] = address;
  }

  if (!saved_count) return 400;
#ifdef LOCAL_ADDRESS_ID
  return commitDevices(addresses, types, names, address_count) ? 200 : 500;
#endif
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
      return 500;

    if (dev->device_type == RS485_DEVICE_CURTAIN && type_value != RS485_DEVICE_CURTAIN)
      removeCurtainDiscovery(dev);
    if (dev->device_type == RS485_DEVICE_AIR_CONTROL && type_value != RS485_DEVICE_AIR_CONTROL)
      removeAirControlDiscovery(dev);
#ifdef MY_485_NT18B07
    if ((dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) &&
        type_value != RS485_DEVICE_NT18B07 && type_value != RS485_DEVICE_NT38D01)
      removeNT18B07Discovery(dev);
#endif
    if (dev->device_type != (uint8_t)type_value) mqttRequestTopics();
    dev->device_type = (uint8_t)type_value;
    if (dev->device_type == RS485_DEVICE_NT18B07 || dev->device_type == RS485_DEVICE_NT38D01) {
      dev->temperature_channel_count = dev->device_type == RS485_DEVICE_NT38D01 ? NT38D01_CHANNEL_COUNT : NT18B07_CHANNEL_COUNT;
      dev->temperature_enabled_mask &= (1U << dev->temperature_channel_count) - 1;
      if (dev->temperature_enabled_mask == 0) dev->temperature_enabled_mask = 1;
    } else if (dev->device_type == RS485_DEVICE_RELAY) {
      if (dev->relay_channel_count == 0) dev->relay_channel_count = 2;
      if (dev->relay_poll_interval_ms == 0) dev->relay_poll_interval_ms = 1000;
      mqttRequestTopics();
    }
    if (i < name_count && names[i].length() > 0)
      dev->name = names[i];
    if (dev->device_type == RS485_DEVICE_CURTAIN) {
      mqttRequestTopics();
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
  return save() ? 200 : 500;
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

RS485Device* MY_485_Model::addDevice(uint8_t address, uint8_t type, String name, int slot, bool register_now) {
#if MY_485_CUSTOM_MODBUS_ENABLED
  if (!customLegacyAvailable()) return nullptr;
#endif
  if (address == 0 || address == 255 || type > RS485_DEVICE_RELAY ||
      (type == RS485_DEVICE_RELAY && address > 247) || otherBusOwner(address) ||
      device_count >= MAX_CONFIG_DEVICES) {
    return nullptr;
  }
  // Проверяем, не существует ли уже устройство с таким адресом
  if (findDevice(address) != nullptr
#if MY_485_CUSTOM_MODBUS_ENABLED
      || custom_runtime.findDevice(address)
#endif
  ) {
    return nullptr;
  }
  
#ifdef LOCAL_ADDRESS_ID
  if (!slotsValid) return nullptr;
  if (slot < 0 && (!LocalAddress::busSlots.available() || LocalAddress::busSlots.find(address) >= 0)) {
    status_message = "NO_FREE_SLOT";
    return nullptr;
  }
#endif
  RS485Device* new_dev = createDevice(address, type, name);
  if (!new_dev) return nullptr;
#ifdef LOCAL_ADDRESS_ID
  new_dev->slot = slot < 0 ? LocalAddress::busSlots.add(address) : slot;
#endif
  // Добавляем в начало списка
  new_dev->next = devices;
  devices = new_dev;
  device_count++;

  if (register_now) registerDevice(new_dev);
  to_debug(2, "MY_485: Device added", String(address) + " (" + name + ")");
  return new_dev;
}

RS485Device *MY_485_Model::createDevice(uint8_t address, uint8_t type, const String &name) {
  RS485Device *new_dev = new (std::nothrow) RS485Device();
  if (!new_dev) return nullptr;
  new_dev->address = address;
  new_dev->device_type = type;
  new_dev->name = name;
  new_dev->active = true;
  new_dev->last_seen = millis();
  if (type == RS485_DEVICE_NT18B07 || type == RS485_DEVICE_NT38D01) {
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
    new_dev->kws303l = MY_485_KWS303L_ADDR > 0 && address == MY_485_KWS303L_ADDR;
    new_dev->relay_channel_count = new_dev->kws303l ? 1 : 2;
    new_dev->relay_poll_interval_ms = 1000;
  }
  return new_dev;
}

#ifdef MQTT_CLIENT
void MY_485_Model::collectMqtt(MqttTopicSet &out) {
  // Новые устройства добавляются в начало списка.
  RS485Device* ordered[MAX_CONFIG_DEVICES];
  byte count = 0;
  for (auto *dev = devices; dev; dev = dev->next) {
    if (count == MAX_CONFIG_DEVICES) {
      out.fail();
      return;
    }
    ordered[count++] = dev;
  }
  while (count) {
    auto *dev = ordered[--count];
    if (!dev->mqtt_prefix.length()) continue;
    if (dev->device_type == RS485_DEVICE_CURTAIN) {
      out.addRaw(dev->mqtt_prefix, "/set");
      out.addRaw(dev->mqtt_prefix, "/set_position");
    }
#ifdef MY_485_NT18B07
    else if (dev->device_type == RS485_DEVICE_RELAY) {
      for (uint8_t channel = 0; channel < dev->relay_channel_count; channel++) {
        char suffix[16];
        int length = snprintf(suffix, sizeof(suffix), "/output/%u", (unsigned)channel + 1);
        if (length < 0 || length >= (int)sizeof(suffix)) {
          out.fail();
          return;
        }
        out.addRaw(dev->mqtt_prefix, suffix);
      }
    }
#endif
  }
#if MY_485_CUSTOM_MODBUS_ENABLED
  customInputRefreshTopics();
  customRuntimeCollectMqtt(out);
#endif
}
#endif

void MY_485_Model::registerDevice(RS485Device *new_dev) {
  const uint8_t type = new_dev->device_type;
  mqttRequestTopics();
  if (type == RS485_DEVICE_CURTAIN) {
    publishCurtainDiscovery(new_dev);
  } else if (type == RS485_DEVICE_NT18B07 || type == RS485_DEVICE_NT38D01) {
#ifdef MY_485_NT18B07
    publishNT18B07Discovery(new_dev);
#endif
  } else if (type == RS485_DEVICE_AIR_CONTROL) {
    publishAirControlDiscovery(new_dev);
  }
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
      mqttRequestTopics();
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
#if MY_485_CUSTOM_MODBUS_ENABLED
  if (!customLegacyAvailable()) return false;
#endif
  if (device_count >= MAX_CONFIG_DEVICES) return false;
#ifdef LOCAL_ADDRESS_ID
  if (!slotsValid || !LocalAddress::busSlots.available()) return false;
#endif
  // Адреса 0 и 255 зарезервированы протоколом
  for (uint16_t addr = 1; addr <= 254; addr++) {
#ifdef LOCAL_ADDRESS_ID
    if (LocalAddress::busSlots.find(addr) >= 0) continue;
#endif
    if (!findDevice(addr) && !otherBusOwner(addr) && !addressPending(addr)
#if MY_485_CUSTOM_MODBUS_ENABLED
        && !custom_runtime.findDevice(addr)
#endif
    ) {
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
#if MY_485_CUSTOM_MODBUS_ENABLED
  if (!customLegacyAvailable() || custom_read.ownsBus() || custom_read.phase == CustomModbusRead::Phase::Noise) return;
#endif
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


#if MY_485_CUSTOM_MODBUS_ENABLED
#if defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
static int customReadUart() {
#if SOC_UART_NUM > 1
  if (&MY_485_SERIAL == &Serial1) return UART_NUM_1;
#endif
#if SOC_UART_NUM > 2
  if (&MY_485_SERIAL == &Serial2) return UART_NUM_2;
#endif
  return -1;
}
#endif

#if defined(ESP32) && defined(TWO_CORE)
static uint32_t customInputHash(const char* data, size_t length) {
  uint32_t hash = 2166136261UL;
  while (length--) { hash ^= uint8_t(*data++); hash *= 16777619UL; }
  return hash;
}
#endif

void MY_485_Model::customInputRefreshTopics() {
#if defined(ESP32) && defined(TWO_CORE)
  if (customInputRevision == bus_revision) return;
  CustomInputTopic topics[MAX_CONFIG_DEVICES];
  uint8_t count = 0;
  for (auto* dev = devices; dev && count < MAX_CONFIG_DEVICES; dev = dev->next) {
    if (dev->device_type != RS485_DEVICE_CURTAIN || !dev->mqtt_prefix.length()) continue;
    topics[count++] = {customInputHash(dev->mqtt_prefix.c_str(), dev->mqtt_prefix.length()), localNumber(dev)};
  }
  portENTER_CRITICAL(&customInputLock);
  memcpy(customInputTopics, topics, count * sizeof(CustomInputTopic));
  customInputTopicCount = count;
  customInputRevision = bus_revision;
  portEXIT_CRITICAL(&customInputLock);
#endif
}

bool MY_485_Model::customDispatchOtherTask(const String& addr, const String& val) {
#if defined(ESP32) && defined(TWO_CORE) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  extern TaskHandle_t loop_core0_handle;
  if (customReadUart() < 0 || (loop_core0_handle && xTaskGetCurrentTaskHandle() == loop_core0_handle)) return false;
  if (!loop_core0_handle || addr.length() >= sizeof(customInput[0].address) ||
      val.length() >= sizeof(customInput[0].value)) return true;
  uint8_t target = 0;
  bool legacy = false, stop = false;
  uint32_t mqttHash = 0;
  bool legacyMqtt = false;
  if (addr.startsWith("lmy_485.dev")) {
    const char* p = addr.c_str() + 11;
    unsigned n = 0;
    while (*p >= '0' && *p <= '9') { n = n * 10 + *p++ - '0'; if (n > 254) return true; }
    if (!n || *p++ != '.') return true;
    target = n;
    if (!strncmp(p,"cmd",3)) legacy = false;
    else if (!strcmp(p,"stop") || !strcmp(p,"open") || !strcmp(p,"close") || !strcmp(p,"position")) {
      legacy = true;
      String command = val; command.trim();
      stop = !strcmp(p,"stop") && command == "1";
    } else return true;
  } else if (addr.startsWith("m") && (addr.endsWith("/set") || addr.endsWith("/set_position"))) {
    const int suffix = addr.lastIndexOf('/');
    if (suffix <= 1) return true;
    mqttHash = customInputHash(addr.c_str() + 1, suffix - 1);
    legacyMqtt = legacy = true;
    String command = val; command.trim(); command.toUpperCase();
    stop = addr.endsWith("/set") && command == "STOP";
  } else if (!addr.startsWith("mmy_home/") ||
             addr != "mmy_home/" + getChipId() + "/rs485/write") return true;
  const uint32_t now = millis();
  portENTER_CRITICAL(&customInputLock);
  if (legacyMqtt) {
    for (uint8_t i = 0; i < customInputTopicCount; ++i)
      if (customInputTopics[i].hash == mqttHash) { target = customInputTopics[i].target; break; }
    if (!target) { portEXIT_CRITICAL(&customInputLock); return true; }
  }
  if (stop) {
    // Replace duplicate STOPs and remove older motion requests for this slot.
    for (uint8_t i = 0; i < customInputCount;) {
      if (customInput[i].legacy && customInput[i].target == target) {
        for (uint8_t j = i + 1; j < customInputCount; ++j) customInput[j - 1] = customInput[j];
        --customInputCount;
      } else ++i;
    }
    if (customInputCount == customInputCapacity) {
      for (int i = customInputCount - 1; i >= 0; --i) {
        if (customInput[i].stop) continue;
        for (uint8_t j = i + 1; j < customInputCount; ++j) customInput[j - 1] = customInput[j];
        --customInputCount;
        ++customInputDrops;
        break;
      }
    }
  }
  if (customInputCount < customInputCapacity) {
    CustomInput& item = customInput[customInputCount++];
    memcpy(item.address, addr.c_str(), addr.length() + 1);
    memcpy(item.value, val.c_str(), val.length() + 1);
    item.queuedAt = now; item.revision = customInputRevision;
    item.target = target; item.stop = stop; item.legacy = legacy;
  } else ++customInputDrops;
  portEXIT_CRITICAL(&customInputLock);
  return true;
#else
  return false;
#endif
}

void MY_485_Model::customDrainInput() {
#if defined(ESP32) && defined(TWO_CORE)
  customInputRefreshTopics();
  for (uint8_t i = 0; i < customInputCapacity; ++i) {
    CustomInput item;
    portENTER_CRITICAL(&customInputLock);
    const bool have = customInputCount != 0;
    if (have) {
      uint8_t selected = 0;
      for (uint8_t j = 0; j < customInputCount; ++j)
        if (customInput[j].stop) { selected = j; break; }
      item = customInput[selected];
      for (uint8_t j = selected + 1; j < customInputCount; ++j) customInput[j - 1] = customInput[j];
      --customInputCount;
    }
    portEXIT_CRITICAL(&customInputLock);
    if (!have) return;
    if ((!item.stop && uint32_t(millis() - item.queuedAt) >= 5000) ||
        (!item.legacy && item.revision != bus_revision)) continue;
    custom_input_from_mailbox = true;
    custom_input_queued_at = item.queuedAt;
    dataIn(String(item.address), String(item.value));
    custom_input_from_mailbox = false;
  }
#endif
}

bool MY_485_Model::customReadSupported() {
#if defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  const uint32_t expected = custom_service_active ? custom_service_baud : custom_operating_baud;
  return active && customReadUart() >= 0 && expected >= 9600 &&
         MY_485_SERIAL.baudRate() == expected;
#else
  // Legacy NT/relay requests can switch baud and send directly outside this loop.
  return false;
#endif
}

bool MY_485_Model::customDeviceAvailable(uint8_t address, uint8_t slot) {
  if (!address || address > 247 || slot >= 16 || findDevice(address) ||
      otherBusOwner(address) || addressPending(address)) return false;
  for (auto* dev = custom_runtime.devices; dev; dev = dev->next)
    if (dev->slot == slot && dev->address != address) return false;
#ifdef LOCAL_ADDRESS_ID
  if (!slotsValid) return false;
  for (auto* dev = devices; dev; dev = dev->next)
    if (dev->slot == slot) return false;
  const int existing = LocalAddress::busSlots.find(address);
  if (existing >= 0 && existing != slot) return false;
  if (LocalAddress::busSlots.names[slot] && LocalAddress::busSlots.names[slot] != address) return false;
#else
  if (device_count + custom_runtime.deviceCount() >= MAX_CONFIG_DEVICES &&
      !custom_runtime.findDevice(address)) return false;
#endif
  return true;
}

bool MY_485_Model::customReadOccupied(uint8_t address) {
  if (findDevice(address) || otherBusOwner(address) || addressPending(address)) return true;
  const auto* dev = custom_runtime.findDevice(address);
  if (dev) {
    using Task = CustomModbusRuntime::Task;
    return !(custom_runtime.current == dev ||
             (custom_runtime.task == Task::Scan &&
              custom_runtime.scan.firstAddress == custom_runtime.scan.lastAddress));
  }
#ifdef LOCAL_ADDRESS_ID
  if (LocalAddress::busSlots.find(address) >= 0) return true;
#endif
  return false;
}

bool MY_485_Model::customWrite(uint8_t address, uint8_t channel, double value, bool mqtt) {
#ifndef MY_485_DE_PIN
  const auto* dev = custom_runtime.findDevice(address);
  if (!dev) return false;
  const auto* write = ModbusMap::findWrite(dev->map->writes, dev->map->writeCount, channel);
  if (!write || (write->writeFc != 16 && write->confirmation != ModbusMap::Confirmation::Readback)) return false;
#endif
  return custom_operating_target == custom_operating_baud && !custom_service_active && customReadSupported() && mode == 0 && !customReadMotion() &&
         custom_runtime.requestWrite(address, channel, value, custom_input_from_mailbox ? custom_input_queued_at : millis(), mqtt);
}

bool MY_485_Model::customScanStart(uint8_t firstAddress, uint8_t lastAddress, uint8_t fc,
                                  uint16_t firstReg, uint16_t lastReg, uint16_t timeoutMs,
                                  uint32_t baud, bool allBauds, bool serviceConfirmed,
                                  uint8_t format, bool page, uint32_t offset) {
  if (!baud) baud = custom_operating_baud;
  const bool service = allBauds || baud != custom_operating_baud || format;
  if (!customReadSupported() || mode != 0 || custom_service_active || custom_operating_target != custom_operating_baud ||
      (service && (!serviceConfirmed || !customServiceAvailable() || customRuntimeBusy()))) return false;
  if (!custom_runtime.startScan(firstAddress, lastAddress, fc, firstReg, lastReg,
                                timeoutMs, baud, allBauds, service, format, page, offset)) return false;
  if (service) custom_service_started = millis();
  return true;
}

bool MY_485_Model::customOperatingAvailable() {
#if defined(RS485_SHARED_BUS)
  // Another driver may acquire the shared UART later. A persistent alternate
  // baud cannot be isolated using the transaction-level arbiter.
  return false;
#else
  return customServiceAvailable() && customReadSupported();
#endif
}

bool MY_485_Model::customSetOperatingBaud(uint32_t baud, bool confirmed) {
  if (!baud) baud = MY_485_BAUDRATE;
  if (baud != MY_485_BAUDRATE && (!confirmed || !CustomModbusRuntime::validBaud(baud) ||
                                  !customOperatingAvailable())) return false;
  if (!customReadSupported() || mode != 0 || customRuntimeBusy()) return false;
  custom_operating_target = baud;
  custom_operating_since = millis();
  custom_operating_quiet = micros();
  return true;
}

bool MY_485_Model::customOperatingLoop() {
#if defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  if (custom_operating_baud == MY_485_BAUDRATE && custom_operating_target == MY_485_BAUDRATE)
    return false;
  if (devices || mode != 0 || !active) custom_operating_target = MY_485_BAUDRATE;
  if (custom_operating_target == custom_operating_baud) return false;
  if (custom_read.ownsBus() || custom_read.phase == CustomModbusRead::Phase::Queued) {
    custom_runtime.cancelPending();
    customReadCancel();
    customReadLoop();
    customRuntimeComplete();
    return true;
  }
  customRuntimeComplete();
  if (custom_operating_target != MY_485_BAUDRATE && !customOperatingAvailable())
    custom_operating_target = custom_operating_baud;
  if (custom_operating_target == custom_operating_baud) return false;
  uint8_t count = 64;
  bool received = false;
  while (count-- && MY_485_SERIAL.available()) { MY_485_SERIAL.read(); received = true; }
  if (received || MY_485_SERIAL.available()) custom_operating_quiet = micros();
  const bool expired = uint32_t(millis() - custom_operating_since) >= 5000UL;
  if (expired && custom_operating_target != MY_485_BAUDRATE) {
    custom_operating_target = custom_operating_baud;
    status_message = "Modbus: baud change failed; bus not quiet";
    return false;
  }
  if (!expired && uint32_t(micros() - custom_operating_quiet) < 4000UL) return true;
  if (!customServiceSwitch(custom_operating_target)) {
    // Do not permit legacy or custom transmission at an unverified speed.
    custom_operating_baud = MY_485_SERIAL.baudRate();
    custom_operating_target = MY_485_BAUDRATE;
    status_message = "Modbus: restoring operating baud";
    return true;
  }
  custom_operating_baud = custom_operating_target;
  status_message = "Modbus: operating baud " + String(custom_operating_baud);
  return true;
#else
  return false;
#endif
}

void MY_485_Model::customRuntimeRevokeMqtt() {
  custom_runtime.cancelMqttCommands();
  if (custom_runtime.task == CustomModbusRuntime::Task::Write && custom_runtime.writeFromMqtt &&
      !custom_read.transmitted) customReadCancel();
}

bool MY_485_Model::customServiceAvailable() {
#if defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  if (!active || customReadUart() < 0 || mode != 0 || devices || pending_address ||
      pending_bind_address || command_queue_count || command_guard_active || assigningAddress() ||
      customReadMotion()) return false;
#ifdef RS485_SHARED_BUS
  if (!custom_service_active && rs485SharedBus.isBusy()) return false;
  for (uint16_t address = 1; address < 255; ++address)
    if (otherBusOwner(uint8_t(address))) return false;
#endif
  return true;
#else
  return false;
#endif
}

// Change UART parameters only between transactions. Verify the complete format.
bool MY_485_Model::customServiceSwitch(uint32_t baud, uint8_t format) {
#if defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  const int uart = customReadUart();
  if (format >= CustomModbusRuntime::allFormats || uart < 0 || custom_read.ownsBus() ||
      uart_wait_tx_done((uart_port_t)uart, 0) != ESP_OK) return false;
  const uart_port_t port = (uart_port_t)uart;
  const uart_parity_t parity = format < 2 ? UART_PARITY_DISABLE : format < 4 ? UART_PARITY_EVEN : UART_PARITY_ODD;
  const uart_stop_bits_t stops = format & 1 ? UART_STOP_BITS_2 : UART_STOP_BITS_1;
  uart_parity_t actualParity;
  uart_stop_bits_t actualStops;
  uart_word_length_t bits;
  if (uart_get_parity(port, &actualParity) != ESP_OK ||
      uart_get_stop_bits(port, &actualStops) != ESP_OK ||
      uart_get_word_length(port, &bits) != ESP_OK || bits != UART_DATA_8_BITS) return false;
  if (MY_485_SERIAL.baudRate() != baud && uart_set_baudrate(port, baud) != ESP_OK) return false;
  if (actualParity != parity && uart_set_parity(port, parity) != ESP_OK) return false;
  if (actualStops != stops && uart_set_stop_bits(port, stops) != ESP_OK) return false;
  if (MY_485_SERIAL.baudRate() != baud ||
      uart_get_parity(port, &actualParity) != ESP_OK || actualParity != parity ||
      uart_get_stop_bits(port, &actualStops) != ESP_OK || actualStops != stops) return false;
  custom_service_baud = baud;
  custom_service_format = format;
  custom_service_quiet = micros();
  return true;
#else
  return false;
#endif
}

bool MY_485_Model::customServiceRestore() {
  if (!custom_service_active) return true;
  if (!customServiceSwitch(custom_operating_baud)) {
    status_message = "Modbus service: restoring UART; bus locked";
    return false;
  }
  custom_service_active = false;
  unlockSharedBus();
  status_message = "Modbus service: UART restored";
  return true;
}

bool MY_485_Model::customServiceLoop() {
#if defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  using Task = CustomModbusRuntime::Task;
  using Phase = CustomModbusRead::Phase;
  using Result = CustomModbusRead::Result;
  auto& scan = custom_runtime.scan;
  if (!custom_service_active && !(scan.active && scan.service)) return false;
  const bool expired = uint32_t(millis() - custom_service_started) >= 180000UL;
  if (!custom_service_active) {
    if (!customServiceAvailable() || !customReadSupported() || expired) {
      custom_runtime.cancelScan(); scan.lastResult = Result::Unsupported;
      return true;
    }
#ifdef RS485_SHARED_BUS
    if (!rs485SharedBus.acquire()) return true;
    shared_bus_locked = true;
#endif
    custom_service_active = true;
    custom_service_baud = custom_operating_baud;
    custom_service_format = 0;
    custom_service_quiet = micros();
    status_message = "Modbus service: exclusive scan";
  }
  // Keep the lock until the last request drains and normal UART parameters are verified.
  if (expired || !active || mode != 0 || devices || pending_address ||
      pending_bind_address || command_queue_count || command_guard_active) {
    custom_runtime.cancelScan();
    if (custom_runtime.task == Task::Scan) customReadCancel();
  }
  if (custom_read.phase == Phase::Noise) custom_runtime.cancelScan();
  if (custom_read.ownsBus()) {
    customReadLoop();
    customRuntimeComplete();
    return true;
  }
  customRuntimeComplete();
  if (!scan.active || !customServiceAvailable()) {
    custom_runtime.cancelScan();
    if (custom_runtime.task == Task::Scan) customReadCancel();
    customRuntimeComplete();
    customServiceRestore();
    return true;
  }
  if (custom_read.phase == Phase::Queued) {
    customRuntimeClaim();
    return true;
  }
  if (custom_read.phase != Phase::Idle) {
    custom_runtime.cancelScan();
    customServiceRestore();
    return true;
  }
  uint8_t count = 64;
  bool received = false;
  while (count-- && MY_485_SERIAL.available()) {
    MY_485_SERIAL.read();
    received = true;
  }
  if (received || MY_485_SERIAL.available()) {
    custom_service_quiet = micros();
    return true;
  }
  // Allow a silent interval for up to 12 bits per character at 9600 baud.
  if (uint32_t(micros() - custom_service_quiet) < 5000UL) return true;
  if (custom_service_baud != scan.baud || custom_service_format != scan.format) {
    if (!customServiceSwitch(scan.baud, scan.format)) {
      custom_runtime.cancelScan();
      scan.lastResult = Result::Unsupported;
      customServiceRestore();
    }
    return true;
  }
  custom_runtime.task = Task::Scan;
  custom_runtime_pending = true;
  if (!customReadStart(custom_runtime.scanRequest(), scan.timeoutMs)) {
    customRuntimeComplete();
    if (custom_read.result == Result::Unsupported) custom_runtime.cancelScan();
  } else customRuntimeClaim();
  return true;
#else
  return false;
#endif
}

void MY_485_Model::customScanCancel() {
  custom_runtime.cancelScan();
  if (custom_runtime.task == CustomModbusRuntime::Task::Scan) customReadCancel();
}

void MY_485_Model::customRuntimeComplete() {
  using Task = CustomModbusRuntime::Task;
  using Result = CustomModbusRead::Result;
  if (!custom_runtime_pending || custom_read.ownsBus() ||
      custom_read.phase == CustomModbusRead::Phase::Queued) return;
  custom_runtime_pending = false;
  if (custom_runtime.task == Task::Scan) {
    uint16_t value = 0;
    if (custom_read.result == Result::Normal)
      value = custom_read.request.function <= 2 ? custom_read.frame[3] & 1 :
              ModbusRtu::getWord(custom_read.frame + 3);
    custom_runtime.scanResult(custom_read.result, custom_read.exception, value);
    custom_runtime.clearTask();
  } else if (custom_runtime.task == Task::Write) {
    custom_runtime.finishWrite(custom_read);
    if (custom_runtime.task == Task::None) custom_runtime.clearTask();
  } else if (custom_runtime.task == Task::Read || custom_runtime.task == Task::Readback) {
    auto* dev = custom_runtime.current;
    const bool online = dev->online;
    if (custom_runtime.finishRead(custom_read, millis())) {
      for (uint8_t i = 0; i < custom_runtime.batchCount; ++i) {
        const uint8_t p = custom_runtime.index + i;
        if (dev->values[p].changed) customRuntimePublish(*dev, p);
      }
    }
    if (online != dev->online) customRuntimeAvailability(*dev);
    custom_runtime.clearTask();
  }
}

void MY_485_Model::customRuntimeSchedule() {
  using Task = CustomModbusRuntime::Task;
  using Result = CustomModbusRead::Result;
  customRuntimeComplete();
  if (!customReadSupported() || mode != 0) {
    custom_runtime.cancelPending();
    if (custom_runtime.task == Task::Readback && !custom_runtime_pending) {
      custom_runtime.writeResult = CustomModbusRuntime::WriteResult::Uncertain;
      custom_runtime.clearTask();
    }
    return;
  }
  if (custom_read.phase != CustomModbusRead::Phase::Idle || customReadMotion()) return;
  ModbusRtu::Request request = {};
  uint16_t timeout = 0;
  if (custom_runtime.task == Task::Readback) {
    if (!custom_runtime.prepareReadback(request)) {
      custom_runtime.writeResult = CustomModbusRuntime::WriteResult::Uncertain;
      custom_runtime.clearTask();
      return;
    }
    timeout = custom_runtime.current->timeoutMs;
    custom_runtime_pending = customReadStart(request, timeout);
  } else {
    ModbusMap::WritePlan plan;
    if (custom_runtime.prepareWrite(plan, timeout, millis())) {
      custom_write_queued_at = millis();
      custom_runtime_pending = !customReadOccupied(plan.request.address) &&
        custom_read.queueWrite(plan.request, plan.words, custom_operating_baud, timeout);
    } else if (custom_runtime.scan.active && custom_scan_turn) {
      custom_runtime.task = Task::Scan;
      request = custom_runtime.scanRequest();
      custom_runtime_pending = customReadStart(request, custom_runtime.scan.timeoutMs);
      custom_scan_turn = false;
    } else if (custom_runtime.prepareRead(millis(), request, timeout, custom_operating_baud)) {
      custom_runtime_pending = customReadStart(request, timeout);
      custom_scan_turn = true;
    } else if (custom_runtime.scan.active) {
      custom_runtime.task = Task::Scan;
      request = custom_runtime.scanRequest();
      custom_runtime_pending = customReadStart(request, custom_runtime.scan.timeoutMs);
    }
  }
  if (custom_runtime.task != Task::None && !custom_runtime_pending) {
    if (custom_runtime.task == Task::Write)
      custom_read.reject(Result::Occupied);
    custom_runtime_pending = true;
    customRuntimeComplete();
  }
}

// Do not start a low-priority scan while known curtain motion or calibration is active.
bool MY_485_Model::customReadMotion() {
  for (RS485Device* dev = devices; dev; dev = dev->next) {
    if (dev->device_type == RS485_DEVICE_CURTAIN &&
        (dev->moving || dev->calibration_phase)) return true;
  }
  return false;
}

// Called only by the owner of loop(). No command path sends directly to UART.
bool MY_485_Model::customReadStart(const ModbusRtu::Request& request, uint16_t timeout_ms) {
  if (custom_read.phase != CustomModbusRead::Phase::Idle) return false;
  if (!customReadSupported()) {
    custom_read.reject(CustomModbusRead::Result::Unsupported);
    return false;
  }
  if (!ModbusRtu::validRequest(request) || request.function > 4 ||
      timeout_ms < 10 || timeout_ms > 1000) {
    custom_read.reject(CustomModbusRead::Result::Invalid);
    return false;
  }
  if (customReadOccupied(request.address)) {
    custom_read.reject(CustomModbusRead::Result::Occupied);
    return false;
  }
  return custom_read.queue(request, custom_service_active ? custom_service_baud : custom_operating_baud, timeout_ms,
    CustomModbusRuntime::formatBits(custom_service_active ? custom_service_format : 0));
}

void MY_485_Model::customReadCancel() {
  const bool locked = custom_read.ownsBus();
  custom_read.cancel();
  if (locked && !custom_read.ownsBus()) unlockSharedBus();
}

bool MY_485_Model::customReadLoop() {
#if defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  using Phase = CustomModbusRead::Phase;
  using Result = CustomModbusRead::Result;
  if (custom_read.phase == Phase::Queued &&
      (!active || mode != 0 || (custom_read.request.function > 4 &&
       (customReadMotion() || !custom_runtime.mayTransmitWrite() || uint32_t(millis() - custom_write_queued_at) >= 5000)))) customReadCancel();
  if (custom_read.phase == Phase::Noise) {
    // A noisy UART is not reserved between loop calls. Legacy TX in MY_485
    // waits for silence; another registered owner can still acquire the bus.
#ifdef RS485_SHARED_BUS
    if (!shared_bus_locked) shared_bus_locked = rs485SharedBus.acquire();
    if (!shared_bus_locked) return true;
#endif
    uint8_t count = 64;
    while (count-- && MY_485_SERIAL.available()) {
      const int byte = MY_485_SERIAL.read();
      if (byte >= 0) custom_read.receive(uint8_t(byte), micros());
    }
    custom_read.step(micros(), MY_485_SERIAL.available());
    unlockSharedBus();
    return true;
  }
  if (!custom_read.ownsBus()) return false;

  if (custom_read.phase == Phase::Quiet) {
    if (!active || mode != 0 || customReadOccupied(custom_read.request.address) ||
        (custom_read.request.function > 4 &&
         (customReadMotion() || !custom_runtime.mayTransmitWrite() || uint32_t(millis() - custom_write_queued_at) >= 5000))) {
      customReadCancel();
      return true;
    }
    if (!customReadSupported()) {
      customReadCancel();
      custom_read.reject(Result::Unsupported);
      return true;
    }
    if (pending_address || pending_bind_address || command_queue_count ||
        command_guard_active || customReadMotion() || MY_485_SERIAL.available()) {
      custom_read.defer();
      unlockSharedBus();
      return true;
    }
    if (!custom_read.ready(micros())) return true;

    const int uart = customReadUart();
    // A zero-tick check prevents flush() from waiting for earlier TX data.
    if (uart < 0 || uart_wait_tx_done((uart_port_t)uart, 0) != ESP_OK ||
        MY_485_SERIAL.availableForWrite() < custom_read.txLength || MY_485_SERIAL.available()) {
      custom_read.defer();
      unlockSharedBus();
      return true;
    }
#ifdef MY_485_DE_PIN
    digitalWrite(MY_485_DE_PIN, HIGH);
    delayMicroseconds(100);
#endif
    const size_t sent = MY_485_SERIAL.write(custom_read.frame, custom_read.txLength);
    // Wait only for the bounded RTU request frame.
    MY_485_SERIAL.flush();
    bool echoOverflow = false;
#ifdef MY_485_DE_PIN
    // Any byte received while the master still drives the bus is not a
    // slave reply. Discard local echo before enabling slave transmission.
    uint8_t echoBudget = 64;
    while (echoBudget-- && MY_485_SERIAL.available()) MY_485_SERIAL.read();
    echoOverflow = MY_485_SERIAL.available();
    delayMicroseconds(100);
    digitalWrite(MY_485_DE_PIN, LOW);
#endif
    custom_read.sent(micros());
    ++bus_requests;
    if (sent != custom_read.txLength || echoOverflow) customReadCancel();
    return true;
  }

  if (!active || mode != 0 || hasQueuedStop() || customReadOccupied(custom_read.request.address))
    customReadCancel();

  uint8_t count = 64;
  while (count-- && MY_485_SERIAL.available()) {
    const int byte = MY_485_SERIAL.read();
    if (byte >= 0) custom_read.receive(uint8_t(byte), micros());
  }
  custom_read.step(micros(), MY_485_SERIAL.available());
  if (!custom_read.ownsBus()) {
    if (custom_read.result == Result::Timeout || custom_read.result == Result::Invalid ||
        custom_read.result == Result::Noise) ++bus_timeouts;
    input_buffer = "";
    discard_input_line = false;
    unlockSharedBus();
  }
  return true;
#else
  return false;
#endif
}
#endif

#if MY_485_CUSTOM_MODBUS_ENABLED
bool MY_485_Model::customRuntimeClaim() {
#ifdef MY_485_SERIAL
  if (custom_read.phase == CustomModbusRead::Phase::Queued &&
      !pending_address && !pending_bind_address && !command_queue_count &&
      !command_guard_active && mode == 0 && !customReadMotion() && !input_buffer.length() &&
      !discard_input_line && !MY_485_SERIAL.available()) {
    if (custom_read.request.function > 4 && !custom_runtime.mayTransmitWrite()) {
      custom_read.cancel();
    } else if (customReadOccupied(custom_read.request.address)) {
      custom_read.cancel();
      custom_read.reject(CustomModbusRead::Result::Occupied);
    } else if (!customReadSupported()) {
      custom_read.cancel();
      custom_read.reject(CustomModbusRead::Result::Unsupported);
    } else {
      custom_read.claim(micros());
      custom_legacy_turn = true;
      return true;
    }
  }
#endif
  return false;
}
#endif

void MY_485_Model::loop() {
#if MY_485_CUSTOM_MODBUS_ENABLED && defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  if (customReadUart() >= 0) return;
#endif
  loopBus();
}

#if MY_485_CUSTOM_MODBUS_ENABLED
void MY_485_Model::loopFast() {
#if defined(ESP32) && defined(MY_485_SERIAL) && !defined(MY_485_NT18B07)
  if (customReadUart() >= 0) {
    customDrainInput();
    loopBus();
  }
#endif
}
#endif

void MY_485_Model::loopBus() {
#if MY_485_CUSTOM_MODBUS_ENABLED
  customRuntimeMqttTick();
  if (customServiceLoop() || customOperatingLoop()) { yield(); return; }
  if (!active || mode != 0) {
    custom_runtime.cancelPending();
    if (custom_runtime.task == CustomModbusRuntime::Task::Readback && !custom_runtime_pending) {
      custom_runtime.writeResult = CustomModbusRuntime::WriteResult::Uncertain;
      custom_runtime.clearTask();
    }
  }
  if (customReadLoop()) {
    customRuntimeComplete();
    yield();
    return;
  }
  customRuntimeComplete();
#endif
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

#if MY_485_CUSTOM_MODBUS_ENABLED
  if (!pending_address && !pending_bind_address && !command_queue_count &&
      custom_read.phase == CustomModbusRead::Phase::Idle) customRuntimeDiscoveryTick();
  customRuntimeSchedule();
  if (!custom_legacy_turn && customRuntimeClaim()) {
    yield();
    return;
  }
#endif
  // В зависимости от режима
  if (mode == 1) {
    // Режим ожидания новых подключений
    mode_waiting_for_new();
  } else {
    // В линии находится только один запрос; следующий отправляется после ответа/таймаута
    pollNextDevice();
#if MY_485_CUSTOM_MODBUS_ENABLED
    if (pending_address) custom_legacy_turn = false;
#endif
  }

#if MY_485_CUSTOM_MODBUS_ENABLED
  if (customRuntimeClaim()) {
    yield();
    return;
  }
#endif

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
  if (page > device_count) {
#if MY_485_CUSTOM_MODBUS_ENABLED
    if (page - device_count - 1 < 256)
      return customRuntimeSocketValues(root, uint8_t(page - device_count - 1));
#endif
    return false;
  }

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
      item["code"] = url + ".dev" + String(localNumber(current_device)) + ".temperature";
      item["type"] = "in.text";
      item["val"] = "-";
      if (current_device->mqtt_prefix.length())
        item["mqtt"] = "m" + current_device->mqtt_prefix + "/temperature";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(localNumber(current_device)) + ".humidity";
      item["type"] = "in.text";
      item["val"] = "-";
      if (current_device->mqtt_prefix.length())
        item["mqtt"] = "m" + current_device->mqtt_prefix + "/humidity";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(localNumber(current_device)) + ".pressure";
      item["type"] = "in.text";
      item["val"] = "-";
      if (current_device->mqtt_prefix.length())
        item["mqtt"] = "m" + current_device->mqtt_prefix + "/pressure";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(localNumber(current_device)) + ".angle";
      item["type"] = "in.text";
      item["val"] = "-";
      if (current_device->mqtt_prefix.length())
        item["mqtt"] = "m" + current_device->mqtt_prefix + "/angle";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(localNumber(current_device)) + ".valve_angle";
      item["type"] = "in.text";
      item["val"] = "-";
      if (current_device->mqtt_prefix.length())
        item["mqtt"] = "m" + current_device->mqtt_prefix + "/valve_angle";
    }
    {
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(localNumber(current_device)) + ".valve_state";
      item["type"] = "in.text";
      item["val"] = "-";
      if (current_device->mqtt_prefix.length())
        item["mqtt"] = "m" + current_device->mqtt_prefix + "/valve_state";
    }
  }
  else if (current_device->device_type == RS485_DEVICE_CURTAIN) {
    String devBase = url + ".dev" + String(localNumber(current_device));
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
      item["code"] = url + ".dev" + String(localNumber(current_device)) + ".online";
      item["type"] = "in.didgi";
      item["val"] = current_device->online ? 255 : 0;
    }
    for (uint8_t channel = 0; channel < current_device->temperature_channel_count; channel++) {
      if (!(current_device->temperature_enabled_mask & (1U << channel))) continue;
      JsonObject item = array2.createNestedObject();
      item["code"] = url + ".dev" + String(localNumber(current_device)) + ".temperature" + String(channel + 1);
      item["type"] = "in.analog";
      item["title"] = current_device->name + " CH" + String(channel + 1);
      item["units"] = "°C";
      if (current_device->temperature_valid[channel])
        item["val"] = String((current_device->temperatures[channel] + current_device->temperature_corrections[channel]) / 10.0f, 1);
      else
        item["val"] = "";
      if (current_device->mqtt_prefix.length())
        item["mqtt"] = "m" + current_device->mqtt_prefix + "/temperature/" + String(channel + 1);
    }
  }
  else if (current_device->device_type == RS485_DEVICE_RELAY) {
    String devBase = url + ".dev" + String(localNumber(current_device));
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
      if (current_device->mqtt_prefix.length())
        input["mqtt"] = "m" + current_device->mqtt_prefix + "/input/" + String(channel + 1);
      JsonObject output = array2.createNestedObject();
      output["code"] = devBase + ".output" + String(channel + 1);
      output["type"] = "out.didgi";
      output["title"] = current_device->name + " OUT" + String(channel + 1);
      output["val"] = (current_device->relay_output_mask & (1U << channel)) ? 255 : 0;
      output["on"] = "1";
      output["off"] = "0";
      if (current_device->mqtt_prefix.length())
        output["mqtt"] = "m" + current_device->mqtt_prefix + "/output/" + String(channel + 1);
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
        if (current_device->mqtt_prefix.length())
          item["mqtt"] = "m" + current_device->mqtt_prefix + "/meter/" + param.key;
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
#if MY_485_CUSTOM_MODBUS_ENABLED
#include "my_485/custom_addresses.h"
#include "my_485/custom_http.h"
#endif

#endif
