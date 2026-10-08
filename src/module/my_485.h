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

enum RS485DeviceType : uint8_t {
  RS485_DEVICE_AIR_CONTROL = 0,
  RS485_DEVICE_CURTAIN = 1
};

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
  bool online;
  uint8_t missed_responses;
  String error;
  unsigned long last_poll;
  
  // Указатель на следующее устройство в списке
  RS485Device* next;
  
  RS485Device() : address(0), device_type(RS485_DEVICE_AIR_CONTROL), active(false), last_seen(0),
                  position(-1), target_position(-1), state("unknown"), moving(false), online(false),
                  missed_responses(0), last_poll(0), next(nullptr) {}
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
  void subscribeCurtainCommands(RS485Device* dev);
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
  RS485Device* addDevice(uint8_t address, uint8_t type, String name);
  void removeDevice(uint8_t address);
  void updateDeviceLastSeen(uint8_t address);
  bool controlCurtain(uint8_t address, const String& action, int position = -1);
  bool queueCurtainCommand(uint8_t address, const String& action, int position = -1);
  void processQueuedCommand();
  void pollNextDevice();
  
  // Отправка команд
  void sendCommand(uint8_t device_addr, String cmd);
  void sendCommandBroadcast(String cmd);
  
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
  uint8_t pending_address = 0;
  unsigned long pending_since = 0;
  static const uint8_t MAX_QUEUED_COMMANDS = 4;
  RS485CurtainCommand command_queue[MAX_QUEUED_COMMANDS];
  uint8_t command_queue_head = 0;
  uint8_t command_queue_tail = 0;
  uint8_t command_queue_count = 0;
  
  // Статус
  bool active = false;
  String status_message = "Ready";
};

MY_485_Model::MY_485_Model() {
  name = "MY_485";
  url = "my_485";
  
  configJson();
  load();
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
    detailJson["title"] = "MY_485 Device";
    detailJson["url"] = "/" + url + "_device";

    File detailFile = FileFS.open("/pages/" + url + "_device.json", "w");
    if (!detailFile) {
      to_debug(3, "Failed to open MY_485 device JSON file for writing");
      return false;
    }
    serializeJson(detailJson, detailFile);
    detailFile.close();
  }
  return true;
}

boolean MY_485_Model::load() {
  tryLoad("MY_485 load config", "/config/" + url + ".json", root, 4096);
  
  // serial_port и baudrate теперь из дефайнов в hkl_ea8.h
  loadInt(response_timeout, "response_timeout", root);
  loadInt(polling_interval, "polling_interval", root);
  loadInt(mode, "mode", root);
  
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
          type_value < RS485_DEVICE_AIR_CONTROL || type_value > RS485_DEVICE_CURTAIN) {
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
        dev->uid = device_json["uid"].as<String>();
        dev->firmware = device_json["firmware"].as<String>();
        dev->active = device_json["active"] | false;
      }
    }
  }
  
  return true;
}

bool MY_485_Model::save() {
  DynamicJsonDocument root(4096);
  
  // serial_port и baudrate теперь из дефайнов в hkl_ea8.h
  varToDict(response_timeout, "response_timeout", root);
  varToDict(polling_interval, "polling_interval", root);
  varToDict(mode, "mode", root);
  
  // Сохраняем список устройств
  JsonArray devices_arr = root.createNestedArray("devices");
  RS485Device* dev = devices;
  while (dev) {
    JsonObject dev_obj = devices_arr.createNestedObject();
    dev_obj["address"] = dev->address;
    dev_obj["device_type"] = dev->device_type;
    dev_obj["name"] = dev->name;
    dev_obj["uid"] = dev->uid;
    dev_obj["firmware"] = dev->firmware;
    dev_obj["mqtt_prefix"] = dev->mqtt_prefix;
    dev_obj["active"] = dev->active;
    dev = dev->next;
  }
  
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
    if (address_value < 1 || address_value > 254 || type_value < 0 || type_value > 1)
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
    dev->device_type = (uint8_t)type_value;
    if (i < name_count && names[i].length() > 0)
      dev->name = names[i];
    if (i < prefix_count && prefixes[i].length() > 0)
      dev->mqtt_prefix = prefixes[i];
    if (dev->device_type == RS485_DEVICE_CURTAIN) {
      subscribeCurtainCommands(dev);
      publishCurtainDiscovery(dev);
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
#if defined(MY_485_RX_PIN) && defined(MY_485_TX_PIN)
  MY_485_SERIAL.begin(MY_485_BAUDRATE, SERIAL_8N1, MY_485_RX_PIN, MY_485_TX_PIN);
#else
  MY_485_SERIAL.begin(MY_485_BAUDRATE, SERIAL_8N1);
#endif
#ifdef MY_485_DE_PIN
  pinMode(MY_485_DE_PIN, OUTPUT);
  digitalWrite(MY_485_DE_PIN, LOW);
#endif
  active = true;
  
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
  if (address == 0 || address == 255 || type > RS485_DEVICE_CURTAIN ||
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
  } else {
    new_dev->mqtt_prefix = "air_control/" + String(address);
  }
  
  // Добавляем в начало списка
  new_dev->next = devices;
  devices = new_dev;
  device_count++;

  subscribeCurtainCommands(new_dev);
  if (type == RS485_DEVICE_CURTAIN) {
    publishCurtainDiscovery(new_dev);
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
      if (pending_address == address) {
        pending_address = 0;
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

void MY_485_Model::mode_waiting_for_new() {
  static unsigned long last_check = 0;
  unsigned long now = millis();

  if (now - waiting_mode_start >= 90000UL) {
    mode = 0;
    pending_bind_uid = "";
    pending_bind_address = 0;
    status_message = "Bind mode expired";
    save();
    return;
  }

  if (pending_bind_address != 0) {
    if (now - pending_bind_since > (unsigned long)response_timeout) {
      status_message = "Bind address assignment timeout";
      pending_bind_uid = "";
      pending_bind_address = 0;
    }
    return;
  }

  if (millis() - last_check < 2000) {
    return;
  }
  last_check = now;
  
  // Отправляем GET_ID на адрес 0 (broadcast)
  // Устройства без адреса должны ответить
  sendCommandBroadcast("GET_ID");
  
  status_message = "Waiting for new devices...";
}

bool MY_485_Model::validUid(const String& uid) {
  if (uid.length() == 0 || uid.length() > 32) return false;
  for (int i = 0; i < uid.length(); i++) {
    char c = uid[i];
    if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) {
      return false;
    }
  }
  return true;
}

void MY_485_Model::rememberDiscoveredDevice(const String& uid, uint8_t type, const String& firmware) {
  for (uint8_t i = 0; i < discovered_count; i++) {
    if (discovered_devices[i].uid == uid) {
      discovered_devices[i].device_type = type;
      discovered_devices[i].firmware = firmware;
      discovered_devices[i].last_seen = millis();
      return;
    }
  }

  if (discovered_count >= MAX_DISCOVERED_DEVICES) {
    status_message = "Bind device list is full";
    return;
  }

  discovered_devices[discovered_count].uid = uid;
  discovered_devices[discovered_count].device_type = type;
  discovered_devices[discovered_count].firmware = firmware;
  discovered_devices[discovered_count].last_seen = millis();
  discovered_count++;
  status_message = "New RS-485 device found";
}

void MY_485_Model::handleBindResponse(const String& response, uint8_t response_address) {
  String id_value;
  String type_value;
  String uid;
  String firmware;
  int id;

  if (!getResponseField(response, "ID", id_value) ||
      !getResponseField(response, "TYPE", type_value) ||
      !getResponseField(response, "UID", uid) ||
      !getResponseField(response, "FW", firmware) ||
      !parseUInt(id_value, 0, 254, id) || !validUid(uid)) {
    return;
  }

  uint8_t type;
  if (type_value == "curtain") {
    type = RS485_DEVICE_CURTAIN;
  } else if (type_value == "air_control") {
    type = RS485_DEVICE_AIR_CONTROL;
  } else {
    return;
  }

  if (id == 0 && response_address == 0) {
    rememberDiscoveredDevice(uid, type, firmware);
    return;
  }

  if (pending_bind_address == id && response_address == id && pending_bind_uid == uid) {
    RS485Device* dev = addDevice((uint8_t)id, type, type == RS485_DEVICE_CURTAIN
                                                       ? "Curtain " + String(id)
                                                       : "Air Control " + String(id));
    if (dev) {
      dev->uid = uid;
      dev->firmware = firmware;
      save();
      publishCurtainDiscovery(dev);
      status_message = "RS-485 device bound to address " + String(id);
    }
    for (uint8_t i = 0; i < discovered_count; i++) {
      if (discovered_devices[i].uid == uid) {
        for (uint8_t j = i + 1; j < discovered_count; j++) {
          discovered_devices[j - 1] = discovered_devices[j];
        }
        discovered_count--;
        discovered_devices[discovered_count] = RS485DiscoveredDevice();
        break;
      }
    }
    pending_bind_uid = "";
    pending_bind_address = 0;
  }
}

bool MY_485_Model::assignDiscoveredDevice(const String& uid) {
  if (mode != 1 || pending_bind_address != 0 || !validUid(uid)) return false;

  bool discovered = false;
  for (uint8_t i = 0; i < discovered_count; i++) {
    if (discovered_devices[i].uid == uid) {
      discovered = true;
      break;
    }
  }
  if (!discovered) return false;

  uint8_t free_addr;
  if (!assignFreeAddress(&free_addr)) return false;

  pending_bind_uid = uid;
  pending_bind_address = free_addr;
  pending_bind_since = millis();
  sendCommandBroadcast("SET_ID " + String(free_addr) + " UID=" + uid);
  status_message = "Assigning RS-485 address " + String(free_addr);
  return true;
}

void MY_485_Model::sendCommand(uint8_t device_addr, String cmd) {
  if (!active) return;
  
#ifdef MY_485_SERIAL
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
    pending_address = device_addr;
    pending_since = millis();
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
  return "Air Control";
}

bool MY_485_Model::parseCurtainState(RS485Device* dev, const String& response) {
  String position_value;
  String target_value;
  String state_value;
  String moving_value;

  if (!getResponseField(response, "POS", position_value) ||
      !getResponseField(response, "TARGET", target_value) ||
      !getResponseField(response, "STATE", state_value) ||
      !getResponseField(response, "MOVING", moving_value)) {
    return false;
  }

  int position;
  int target_position;
  int moving;
  if (!parseUInt(position_value, 0, 100, position) ||
      !parseUInt(target_value, 0, 100, target_position) ||
      !parseUInt(moving_value, 0, 1, moving)) {
    return false;
  }

  if (state_value != "open" && state_value != "closed" &&
      state_value != "opening" && state_value != "closing" &&
      state_value != "stopped" && state_value != "unknown") {
    return false;
  }

  if ((moving == 1 && state_value != "opening" && state_value != "closing") ||
      (moving == 0 && (state_value == "opening" || state_value == "closing")) ||
      (state_value == "open" && position != 100) ||
      (state_value == "closed" && position != 0)) {
    return false;
  }

  dev->position = position;
  dev->target_position = target_position;
  dev->state = state_value;
  dev->moving = moving == 1;
  dev->error = "";
  publishCurtainState(dev);
  return true;
}

void MY_485_Model::subscribeCurtainCommands(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || dev->mqtt_prefix.length() == 0) return;

  subscribe_value("m" + dev->mqtt_prefix + "/set");
  subscribe_value("m" + dev->mqtt_prefix + "/set_position");
}

void MY_485_Model::publishCurtainAvailability(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || dev->mqtt_prefix.length() == 0) return;
  pub_value("m" + dev->mqtt_prefix + "/availability", dev->online ? "online" : "offline");
}

void MY_485_Model::publishCurtainState(RS485Device* dev) {
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || dev->mqtt_prefix.length() == 0) return;

  StaticJsonDocument<192> state_json;
  if (dev->position >= 0) state_json["position"] = dev->position;
  if (dev->target_position >= 0) state_json["target_position"] = dev->target_position;
  state_json["state"] = dev->state;
  state_json["moving"] = dev->moving;
  state_json["last_seen"] = dev->last_seen;
  if (dev->error.length() > 0) {
    state_json["error"] = dev->error;
  }

  String payload;
  serializeJson(state_json, payload);
  pub_value("m" + dev->mqtt_prefix + "/state", payload);
  if (dev->position >= 0) {
    pub_value("m" + dev->mqtt_prefix + "/position", String(dev->position));
  }
  publishCurtainAvailability(dev);
}

void MY_485_Model::publishCurtainDiscovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN ||
      dev->mqtt_prefix.length() == 0) return;

  DynamicJsonDocument discovery(1024);
  discovery["name"] = dev->name;
  discovery["command_topic"] = dev->mqtt_prefix + "/set";
  discovery["position_topic"] = dev->mqtt_prefix + "/position";
  discovery["set_position_topic"] = dev->mqtt_prefix + "/set_position";
  discovery["state_topic"] = dev->mqtt_prefix + "/state";
  discovery["value_template"] = "{{ value_json.state }}";
  discovery["json_attributes_topic"] = dev->mqtt_prefix + "/state";
  discovery["availability_topic"] = dev->mqtt_prefix + "/availability";
  discovery["payload_available"] = "online";
  discovery["payload_not_available"] = "offline";
  discovery["payload_open"] = "OPEN";
  discovery["payload_close"] = "CLOSE";
  discovery["payload_stop"] = "STOP";
  discovery["position_open"] = 100;
  discovery["position_closed"] = 0;
  discovery["my_home_code"] = url + ".dev" + String(dev->address) + ".position";
  discovery["my_home_parent"] = url + ".dev" + String(dev->address);
  haDiscoveryRemoveLegacy("cover", "my_home_curtain_" + String(dev->address));
  haDiscoveryPublish("cover", "rs485_curtain_" + String(dev->address), discovery,
                     "rs485_" + String(dev->address), dev->name);
#endif
}

void MY_485_Model::publishAirControlDiscovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || dev->device_type != RS485_DEVICE_AIR_CONTROL ||
      dev->mqtt_prefix.length() == 0) return;

  const String variables[] = {
    "temperature",
    "humidity",
    "pressure",
    "angle",
    "valve_angle",
    "valve_state"
  };
  const String names[] = {
    "Temperature",
    "Humidity",
    "Pressure",
    "Angle",
    "Valve angle",
    "Valve state"
  };
  const String units[] = {
    "°C",
    "%",
    "mmHg",
    "°",
    "°",
    ""
  };
  const String deviceClasses[] = {
    "temperature",
    "humidity",
    "pressure",
    "",
    "",
    ""
  };

  for (byte i = 0; i < COUNT(variables); i++) {
    String objectId = "rs485_air_" + String(dev->address) + "_" + variables[i];
    DynamicJsonDocument discovery(768);
    discovery["name"] = dev->name + " " + names[i];
    discovery["state_topic"] = dev->mqtt_prefix + "/" + variables[i];
    discovery["state_class"] = "measurement";
    if (units[i].length() > 0)
      discovery["unit_of_measurement"] = units[i];
    if (deviceClasses[i].length() > 0)
      discovery["device_class"] = deviceClasses[i];
    discovery["my_home_code"] = url + ".dev" + String(dev->address) + "." + variables[i];
    discovery["my_home_parent"] = url + ".dev" + String(dev->address);
    haDiscoveryPublish("sensor", objectId, discovery,
                       "rs485_" + String(dev->address), dev->name);
  }
#endif
}

void MY_485_Model::removeAirControlDiscovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || dev->device_type != RS485_DEVICE_AIR_CONTROL) return;
  const String variables[] = {
    "temperature",
    "humidity",
    "pressure",
    "angle",
    "valve_angle",
    "valve_state"
  };
  for (byte i = 0; i < COUNT(variables); i++) {
    haDiscoveryRemove("sensor", "rs485_air_" + String(dev->address) + "_" + variables[i]);
  }
#endif
}

void MY_485_Model::publishAllCurtainDiscovery() {
  RS485Device* dev = devices;
  while (dev) {
    if (dev->device_type == RS485_DEVICE_CURTAIN) {
      publishCurtainDiscovery(dev);
      publishCurtainState(dev);
    } else if (dev->device_type == RS485_DEVICE_AIR_CONTROL) {
      publishAirControlDiscovery(dev);
    }
    dev = dev->next;
  }
}

void MY_485_Model::removeCurtainDiscovery(RS485Device* dev) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN) return;
  haDiscoveryRemove("cover", "rs485_curtain_" + String(dev->address));
  haDiscoveryRemoveLegacy("cover", "my_home_curtain_" + String(dev->address));
#endif
}

void MY_485_Model::haDiscovery(bool remove) {
  RS485Device* dev = devices;
  while (dev) {
    if (remove) {
      if (dev->device_type == RS485_DEVICE_CURTAIN) {
        removeCurtainDiscovery(dev);
      } else if (dev->device_type == RS485_DEVICE_AIR_CONTROL) {
        removeAirControlDiscovery(dev);
      }
    } else {
      if (dev->device_type == RS485_DEVICE_CURTAIN) {
        publishCurtainDiscovery(dev);
        publishCurtainState(dev);
      } else {
        publishAirControlDiscovery(dev);
      }
    }
    dev = dev->next;
  }
}

bool MY_485_Model::controlCurtain(uint8_t address, const String& action, int position) {
  RS485Device* dev = findDevice(address);
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN || pending_address != 0) {
    return false;
  }

  if (action == "OPEN" || action == "CLOSE" || action == "STOP") {
    sendCommand(address, action);
    return true;
  }

  if (action == "SET_POS" && position >= 0 && position <= 100) {
    sendCommand(address, "SET_POS " + String(position));
    return true;
  }

  return false;
}

bool MY_485_Model::queueCurtainCommand(uint8_t address, const String& action, int position) {
  RS485Device* dev = findDevice(address);
  if (!dev || dev->device_type != RS485_DEVICE_CURTAIN) return false;

  uint8_t queued_action = RS485_CURTAIN_NONE;
  if (action == "OPEN") queued_action = RS485_CURTAIN_OPEN;
  else if (action == "CLOSE") queued_action = RS485_CURTAIN_CLOSE;
  else if (action == "STOP") queued_action = RS485_CURTAIN_STOP;
  else if (action == "SET_POS" && position >= 0 && position <= 100)
    queued_action = RS485_CURTAIN_SET_POSITION;
  if (queued_action == RS485_CURTAIN_NONE || command_queue_count >= MAX_QUEUED_COMMANDS)
    return false;

  RS485CurtainCommand& queued = command_queue[command_queue_tail];
  queued.address = address;
  queued.action = queued_action;
  queued.position = position;
  command_queue_tail = (command_queue_tail + 1) % MAX_QUEUED_COMMANDS;
  command_queue_count++;
  return true;
}

void MY_485_Model::processQueuedCommand() {
  if (command_queue_count == 0 || pending_address != 0) return;

  RS485CurtainCommand queued = command_queue[command_queue_head];
  command_queue[command_queue_head] = RS485CurtainCommand();
  command_queue_head = (command_queue_head + 1) % MAX_QUEUED_COMMANDS;
  command_queue_count--;

  if (queued.action == RS485_CURTAIN_OPEN)
    controlCurtain(queued.address, "OPEN");
  else if (queued.action == RS485_CURTAIN_CLOSE)
    controlCurtain(queued.address, "CLOSE");
  else if (queued.action == RS485_CURTAIN_STOP)
    controlCurtain(queued.address, "STOP");
  else if (queued.action == RS485_CURTAIN_SET_POSITION)
    controlCurtain(queued.address, "SET_POS", queued.position);
}

void MY_485_Model::dataIn(String addr, String val) {
  val.trim();

  RS485Device* dev = devices;
  while (dev) {
    if (dev->device_type == RS485_DEVICE_CURTAIN && dev->mqtt_prefix.length() > 0) {
      String topic_base = "m" + dev->mqtt_prefix;
      if (addr == topic_base + "/set") {
        val.toUpperCase();
        if (!queueCurtainCommand(dev->address, val)) {
          to_debug(2, "MY_485: Invalid curtain MQTT command", val);
        }
        return;
      }

      if (addr == topic_base + "/set_position") {
        int position;
        if (!parseUInt(val, 0, 100, position) ||
            !queueCurtainCommand(dev->address, "SET_POS", position)) {
          to_debug(2, "MY_485: Invalid curtain MQTT position", val);
        }
        return;
      }
    }
    dev = dev->next;
  }
}

void MY_485_Model::processCommand(String cmd) {
  cmd.trim();
  
  // Обработка команд протокола air_control
  // Пример: обработка ответов GET_BME, GET_ANGLE и т.д.
  
  if (cmd.length() == 0) return;
  
  // Извлекаем адрес устройства из ответа (если есть)
  // Формат ответа может быть: "OK: ID=1" или "1:OK: T=25.5 H=60.0 P=760.0mmHg"
  uint8_t device_addr = 0;
  
  // Проверяем, есть ли адрес в начале
  if (cmd[0] >= '0' && cmd[0] <= '9') {
    int addr_end = 1;
    while (addr_end < cmd.length() && cmd[addr_end] >= '0' && cmd[addr_end] <= '9') {
      addr_end++;
    }
    if (addr_end < cmd.length() && cmd[addr_end] == ':') {
      int parsed_address;
      if (!parseUInt(cmd.substring(0, addr_end), 0, 254, parsed_address)) return;
      device_addr = (uint8_t)parsed_address;
      cmd = cmd.substring(addr_end + 1);
      cmd.trim();
    }
  }
  
  if (cmd.startsWith("OK:")) {
    if (device_addr > 0 && pending_address == device_addr) {
      pending_address = 0;
    }
    String data = cmd.substring(3);
    data.trim();
    
    // В bind mode устройство добавляется только после UID-qualified SET_ID
    if (mode == 1 && data.indexOf("ID=") >= 0) {
      handleBindResponse(data, device_addr);
    } else {
      // Обработка данных от устройства
      handleDeviceResponse(data, device_addr);
    }
  } else if (cmd.startsWith("ERR:")) {
    // Ошибка
    to_debug(2, "MY_485 error", cmd);
    if (device_addr > 0) {
      if (pending_address == device_addr) {
        pending_address = 0;
      }
      updateDeviceLastSeen(device_addr);
      RS485Device* dev = findDevice(device_addr);
      if (dev) {
        String error_code;
        dev->error = getResponseField(cmd.substring(4), "CODE", error_code) ? error_code : "UNKNOWN";
        if (dev->device_type == RS485_DEVICE_CURTAIN) {
          publishCurtainState(dev);
        }
      }
    }
  }
}

void MY_485_Model::handleDeviceResponse(String response, uint8_t device_addr) {
  updateDeviceLastSeen(device_addr);

  RS485Device* dev = findDevice(device_addr);
  if (dev && dev->device_type == RS485_DEVICE_CURTAIN) {
    parseCurtainState(dev, response);
    return;
  }
  
  // Парсим ответ и публикуем данные
  // Пример для GET_BME: "T=25.5 H=60.0 P=760.0mmHg"
  
  // Температура
  if (response.indexOf("T=") >= 0) {
    int t_start = response.indexOf("T=") + 2;
    int t_end = response.indexOf(" ", t_start);
    if (t_end == -1 || t_end > response.length()) {
      t_end = response.indexOf("H=", t_start);
      if (t_end == -1) t_end = response.indexOf("P=", t_start);
    }
    if (t_end > t_start && t_end <= response.length()) {
      String temp_str = response.substring(t_start, t_end);
      temp_str.trim();
      float temp;
      if (parseFloatStrict(temp_str, temp)) {
        publishDeviceData(device_addr, "temperature", String(temp, 1));
      }
    }
  }
  
  // Влажность
  if (response.indexOf("H=") >= 0) {
    int h_start = response.indexOf("H=") + 2;
    int h_end = response.indexOf(" ", h_start);
    if (h_end == -1 || h_end > response.length()) {
      h_end = response.indexOf("P=", h_start);
      if (h_end == -1) h_end = response.indexOf("Gas=", h_start);
    }
    if (h_end > h_start && h_end <= response.length()) {
      String hum_str = response.substring(h_start, h_end);
      hum_str.trim();
      float hum;
      if (parseFloatStrict(hum_str, hum)) {
        publishDeviceData(device_addr, "humidity", String(hum, 1));
      }
    }
  }
  
  // Давление
  if (response.indexOf("P=") >= 0) {
    int p_start = response.indexOf("P=") + 2;
    int p_end = response.indexOf("mmHg", p_start);
    if (p_end == -1) {
      p_end = response.indexOf(" ", p_start);
      if (p_end == -1) p_end = response.indexOf("Gas=", p_start);
    }
    if (p_end > p_start && p_end <= response.length()) {
      String pres_str = response.substring(p_start, p_end);
      pres_str.trim();
      float pres;
      if (parseFloatStrict(pres_str, pres)) {
        publishDeviceData(device_addr, "pressure", String(pres, 1));
      }
    }
  }
  
  // Угол (GET_ANGLE)
  if (response.indexOf("ANGLE=") >= 0) {
    int a_start = response.indexOf("ANGLE=") + 6;
    int a_end = response.indexOf(" ", a_start);
    if (a_end == -1 || a_end > response.length()) a_end = response.length();
    if (a_end > a_start && a_end <= response.length()) {
      String angle_str = response.substring(a_start, a_end);
      angle_str.trim();
      float angle;
      if (parseFloatStrict(angle_str, angle)) {
        publishDeviceData(device_addr, "angle", String(angle, 1));
      }
    }
  }
  
  // Угол клапана (GET_VALVE_ANGLE)
  if (response.indexOf("Valve target angle") >= 0 || response.indexOf("VALVE_ANGLE=") >= 0) {
    int va_start = response.indexOf("ANGLE=");
    if (va_start >= 0) {
      va_start += 6;
      int va_end = response.indexOf(" ", va_start);
      if (va_end == -1 || va_end > response.length()) va_end = response.length();
      if (va_end > va_start && va_end <= response.length()) {
        String valve_angle_str = response.substring(va_start, va_end);
        valve_angle_str.trim();
        float valve_angle;
        if (parseFloatStrict(valve_angle_str, valve_angle)) {
          publishDeviceData(device_addr, "valve_angle", String(valve_angle, 1));
        }
      }
    }
  }
  
  // Состояние клапана (GET_VALVE_STATE)
  if (response.indexOf("STATE=") >= 0) {
    int state_start = response.indexOf("STATE=") + 6;
    int state_end = response.indexOf(" ", state_start);
    if (state_end == -1 || state_end > response.length()) {
      state_end = response.indexOf("(", state_start);
    }
    if (state_end > state_start && state_end <= response.length()) {
      String state_str = response.substring(state_start, state_end);
      state_str.trim();
      publishDeviceData(device_addr, "valve_state", state_str);
    }
  }
  
  // ID устройства (GET_ID)
  if (response.indexOf("ID=") >= 0) {
    int id_start = response.indexOf("ID=") + 3;
    int id_end = response.indexOf(" ", id_start);
    if (id_end == -1 || id_end > response.length()) id_end = response.length();
    if (id_end > id_start && id_end <= response.length()) {
      String id_str = response.substring(id_start, id_end);
      id_str.trim();
      publishDeviceData(device_addr, "device_id", id_str);
    }
  }
}

void MY_485_Model::publishDeviceData(uint8_t device_addr, String variable, String value) {
  RS485Device* dev = findDevice(device_addr);
  if (!dev) return;
  
  // Локальная переменная
  String local_addr = url + ".dev" + String(device_addr) + "." + variable;
  ModelSetLocalStart(local_addr, value);
  
  // MQTT (если настроен)
  if (dev->mqtt_prefix.length() > 0) {
    String mqtt_addr = dev->mqtt_prefix + "/" + variable;
    pub_value("m" + mqtt_addr, value);
  }
}

void MY_485_Model::processIncomingData() {
  if (!active) return;
  
#ifdef MY_485_SERIAL
  // Читаем данные из Serial порта
  uint8_t bytes_processed = 0;
  while (MY_485_SERIAL.available() && bytes_processed < 64) {
    char c = MY_485_SERIAL.read();
    bytes_processed++;
    
    if (c == '\n' || c == '\r') {
      if (!discard_input_line && input_buffer.length() > 0) {
        processCommand(input_buffer);
      }
      input_buffer = "";
      discard_input_line = false;
    } else if (!discard_input_line) {
      if (input_buffer.length() < 192) {
        input_buffer += c;
      } else {
        input_buffer = "";
        discard_input_line = true;
      }
    }
  }
#endif
}

void MY_485_Model::pollNextDevice() {
  unsigned long now = millis();

  if (pending_address != 0) {
    if (now - pending_since <= (unsigned long)response_timeout) return;

    RS485Device* timed_out = findDevice(pending_address);
    if (timed_out) {
      if (timed_out->missed_responses < 255) {
        timed_out->missed_responses++;
      }
      if (timed_out->missed_responses >= 3 && timed_out->online) {
        timed_out->online = false;
        publishCurtainAvailability(timed_out);
      }
    }
    pending_address = 0;
  }

  processQueuedCommand();
  if (pending_address != 0) return;

  RS485Device* selected = nullptr;
  unsigned long selected_overdue = 0;
  RS485Device* dev = devices;
  while (dev) {
    if (dev->active) {
      unsigned long interval = (dev->device_type == RS485_DEVICE_CURTAIN && dev->moving)
                                   ? 500UL
                                   : (unsigned long)polling_interval * 1000UL;
      unsigned long elapsed = now - dev->last_poll;
      if (elapsed >= interval && (!selected || elapsed - interval > selected_overdue)) {
        selected = dev;
        selected_overdue = elapsed - interval;
      }
    }
    dev = dev->next;
  }

  if (!selected) return;

  selected->last_poll = now;
  if (selected->device_type == RS485_DEVICE_CURTAIN) {
    sendCommand(selected->address, "GET_STATE");
  } else {
    sendCommand(selected->address, "GET_DIAG");
  }
}

void MY_485_Model::loop() {
  if (!active) return;
  
  // Обрабатываем входящие данные
  processIncomingData();
  
  // В зависимости от режима
  if (mode == 1) {
    // Режим ожидания новых подключений
    mode_waiting_for_new();
  } else {
    // В линии находится только один запрос; следующий отправляется после ответа/таймаута
    pollNextDevice();
  }
  
  yield();
}

bool MY_485_Model::config_http_device() {
  DynamicJsonDocument root(4096);
  if (!server.hasArg("id")) {
    root["err"] = "Device address is missing";
    String out;
    serializeJson(root, out);
    server.send(200, "text/html", out);
    return true;
  }

  int addr_value = StringToInt(server.arg("id"));
  uint8_t addr = addr_value >= 1 && addr_value <= 254 ? (uint8_t)addr_value : 0;
  RS485Device* dev = findDevice(addr);
  if (!dev) {
    root["err"] = "RS-485 device not found";
    String out;
    serializeJson(root, out);
    server.send(200, "text/html", out);
    return true;
  }

  if (server.hasArg("command")) {
    byte command = StringToInt(server.arg("command"));

    if (command == 2) {
      removeDevice(addr);
      save();
      root["msg"] = "Device removed";
      root["href"] = "#" + url;
      root["back"] = name;
      String out;
      serializeJson(root, out);
      server.send(200, "text/html", out);
      return true;
    }

    if (command == 4 && server.hasArg("action")) {
      String action = server.arg("action");
      action.toUpperCase();
      int position = server.hasArg("set_position") ? StringToInt(server.arg("set_position")) : -1;

      if (controlCurtain(addr, action, position)) {
        root["msg"] = "Curtain command sent";
      } else {
        root["err"] = "Invalid curtain command or RS-485 bus is busy";
      }
    }

    if (command == 5) {
      int type_value = server.hasArg("device_type") ? StringToInt(server.arg("device_type")) : dev->device_type;
      if (type_value < 0 || type_value > 1) {
        root["err"] = "Unsupported device type";
      } else {
        if (dev->device_type == RS485_DEVICE_CURTAIN && type_value != RS485_DEVICE_CURTAIN)
          removeCurtainDiscovery(dev);
        dev->device_type = (uint8_t)type_value;
        if (server.hasArg("name"))
          dev->name = server.arg("name");
        if (server.hasArg("mqtt_prefix"))
          dev->mqtt_prefix = server.arg("mqtt_prefix");
        if (dev->device_type == RS485_DEVICE_CURTAIN) {
          subscribeCurtainCommands(dev);
          publishCurtainDiscovery(dev);
        }
        save();
        root["msg"] = "Device saved";
      }
    }
  }

  root["id"] = addr;
  root["address"] = addr;
  root["device_type"] = dev->device_type;
  root["device_type_text"] = deviceTypeName(dev->device_type);
  root["name"] = dev->name;
  root["uid"] = dev->uid;
  root["firmware"] = dev->firmware;
  root["mqtt_prefix"] = dev->mqtt_prefix;
  root["active"] = dev->active;
  root["online"] = dev->online;
  root["last_seen"] = (millis() - dev->last_seen) / 1000;
  root["position"] = dev->position;
  root["target_position"] = dev->target_position;
  root["state"] = dev->state;
  root["moving"] = dev->moving;
  root["error"] = dev->error;
  root["href"] = "#" + url;
  root["back"] = name;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

bool MY_485_Model::config_http(String url_) {
  if (url_ == "/" + url + "_device")
    return config_http_device();
  if (url_ != "/" + url)
    return false;
  
  DynamicJsonDocument root(8192);
  
  // Обработка команд
  if (server.hasArg("command")) {
    byte command = StringToInt(server.arg("command"));
    
    if (command == 0) {
      // Переключение режима
      if (server.hasArg("mode")) {
        mode = StringToInt(server.arg("mode")) == 1 ? 1 : 0;
      } else {
        mode = (mode == 0) ? 1 : 0;
      }
      pending_address = 0;
      command_queue_head = 0;
      command_queue_tail = 0;
      command_queue_count = 0;
      if (mode == 1) {
        waiting_mode_start = millis();
        discovered_count = 0;
        pending_bind_uid = "";
        pending_bind_address = 0;
        status_message = "Waiting for new devices...";
      } else {
        status_message = "Normal operation";
      }
      save();
      root["msg"] = mode == 1 ? "Mode: Waiting for new devices" : "Mode: Normal operation";
      root["refresh"] = true;
    }
    else if (command == 1) {
      // Ручное добавление устройства
      if (server.hasArg("address") && server.hasArg("device_type")) {
        int addr_value = StringToInt(server.arg("address"));
        int type_value = StringToInt(server.arg("device_type"));
        if (addr_value < 1 || addr_value > 254 || type_value < 0 || type_value > 1) {
          root["err"] = "Address must be 1-254 and device type must be supported";
        } else {
        uint8_t addr = (uint8_t)addr_value;
        uint8_t type = (uint8_t)type_value;
        String name = server.arg("name");
        if (name.length() == 0) {
          name = "Device " + String(addr);
        }
        
        if (addDevice(addr, type, name)) {
          save();
          root["msg"] = "Device added";
        } else {
          root["err"] = "Device with this address already exists";
        }
        }
      }
    }
    else if (command == 2) {
      // Удаление устройства
      if (server.hasArg("address")) {
        uint8_t addr = StringToInt(server.arg("address"));
        removeDevice(addr);
        save();
        root["msg"] = "Device removed";
      }
    }
    else if (command == 3) {
      // Ручное добавление устройства из формы
      if (server.hasArg("address") && server.hasArg("device_type")) {
        int addr_value = StringToInt(server.arg("address"));
        int type_value = StringToInt(server.arg("device_type"));
        if (addr_value < 1 || addr_value > 254 || type_value < 0 || type_value > 1) {
          root["err"] = "Address must be 1-254 and device type must be supported";
        } else {
        uint8_t addr = (uint8_t)addr_value;
        uint8_t type = (uint8_t)type_value;
        String name_str = server.arg("name");
        if (name_str.length() == 0) {
          name_str = "Device " + String(addr);
        }
        
        if (addDevice(addr, type, name_str)) {
          save();
          root["msg"] = "Device added";
        } else {
          root["err"] = "Device with this address already exists";
        }
        }
      }
    }
    else if (command == 4) {
      // Управление шторой
      if (server.hasArg("address") && server.hasArg("action")) {
        int addr_value = StringToInt(server.arg("address"));
        uint8_t addr = addr_value >= 1 && addr_value <= 254 ? (uint8_t)addr_value : 0;
        String action = server.arg("action");
        action.toUpperCase();
        int position = server.hasArg("set_position") ? StringToInt(server.arg("set_position")) : -1;

        if (controlCurtain(addr, action, position)) {
          root["msg"] = "Curtain command sent";
        } else {
          root["err"] = "Invalid curtain command or RS-485 bus is busy";
        }
      }
    }
    else if (command == 6) {
      if (server.hasArg("uid") && assignDiscoveredDevice(server.arg("uid"))) {
        root["msg"] = "RS-485 address assignment started";
      } else {
        root["err"] = "Device UID not found or bind is busy";
      }
    }
  }
  
  // Сохранение параметров
  if (server.hasArg("save_settings")) {
    int new_response_timeout = StringToInt(server.arg("response_timeout"));
    int new_polling_interval = StringToInt(server.arg("polling_interval"));
    if (new_response_timeout >= 100 && new_response_timeout <= 10000) {
      response_timeout = new_response_timeout;
    }
    if (new_polling_interval >= 1 && new_polling_interval <= 3600) {
      polling_interval = new_polling_interval;
    }

    save();
    
    root["msg"] = "Settings saved";
  }
  if (server.hasArg("save_devices")) {
    if (saveDevicesFromHttp()) {
      root["msg"] = "Device list saved";
    } else {
      root["err"] = "Invalid or duplicate RS-485 device address";
    }
  }
  
  // Возврат данных
  root["mode"] = mode;
  root["mode_text"] = mode == 0 ? "Normal operation" : "Waiting for new devices";
#ifdef MY_485_SERIAL
  root["serial_port"] = "MY_485_SERIAL (defined in hkl_ea8.h)";
  root["baudrate"] = MY_485_BAUDRATE;
#else
  root["serial_port"] = "Not configured";
  root["baudrate"] = "Not configured";
#endif
  root["response_timeout"] = response_timeout;
  root["polling_interval"] = polling_interval;
  root["status_message"] = status_message;
  root["device_count"] = device_count;

  JsonArray device_addresses = root.createNestedArray("device");
  JsonArray device_types = root.createNestedArray("device_device_type");
  JsonArray device_names = root.createNestedArray("device_name");
  JsonArray device_prefixes = root.createNestedArray("device_mqtt_prefix");
  JsonArray device_hrefs = root.createNestedArray("device_href");
  JsonArray device_href_names = root.createNestedArray("device_href_name");
  RS485Device* config_dev = devices;
  while (config_dev) {
    device_addresses.add(config_dev->address);
    device_types.add(config_dev->device_type);
    device_names.add(config_dev->name);
    device_prefixes.add(config_dev->mqtt_prefix);
    device_hrefs.add("#" + url + "_device:id=" + String(config_dev->address));
    device_href_names.add("open");
    config_dev = config_dev->next;
  }
  
  // Список устройств
  JsonArray devices_arr = root.createNestedArray("devices");
  RS485Device* current_dev = devices;
  while (current_dev) {
    JsonObject dev_obj = devices_arr.createNestedObject();
    dev_obj["address"] = current_dev->address;
    dev_obj["device_type"] = current_dev->device_type;
    dev_obj["device_type_text"] = deviceTypeName(current_dev->device_type);
    dev_obj["name"] = current_dev->name;
    dev_obj["uid"] = current_dev->uid;
    dev_obj["firmware"] = current_dev->firmware;
    dev_obj["mqtt_prefix"] = current_dev->mqtt_prefix;
    dev_obj["active"] = current_dev->active;
    dev_obj["last_seen"] = (millis() - current_dev->last_seen) / 1000;  // секунд назад
    dev_obj["href"] = "#" + url + "_device:id=" + String(current_dev->address);
    dev_obj["href_name"] = "open";
    if (current_dev->device_type == RS485_DEVICE_CURTAIN) {
      dev_obj["position"] = current_dev->position;
      dev_obj["target_position"] = current_dev->target_position;
      dev_obj["state"] = current_dev->state;
      dev_obj["moving"] = current_dev->moving;
      dev_obj["online"] = current_dev->online;
      dev_obj["error"] = current_dev->error;
    }
    current_dev = current_dev->next;
  }

  JsonArray discovered_arr = root.createNestedArray("discovered_devices");
  for (uint8_t i = 0; i < discovered_count; i++) {
    JsonObject discovered = discovered_arr.createNestedObject();
    discovered["uid"] = discovered_devices[i].uid;
    discovered["device_type"] = discovered_devices[i].device_type;
    discovered["firmware"] = discovered_devices[i].firmware;
    discovered["last_seen"] = (millis() - discovered_devices[i].last_seen) / 1000;
  }
  root["pending_bind_uid"] = pending_bind_uid;
  root["pending_bind_address"] = pending_bind_address;
  
  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void MY_485_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  
  JsonArray array2 = data.createNestedArray("data");
  
  {
    JsonObject item = array2.createNestedObject();
    item["code"] = url + ".status";
    item["type"] = "out.text";
    item["val"] = status_message;
  }
  
  {
    JsonObject item = array2.createNestedObject();
    item["code"] = url + ".mode";
    item["type"] = "out.text";
    item["val"] = mode == 0 ? "Normal" : "Waiting";
  }
  
  {
    JsonObject item = array2.createNestedObject();
    item["code"] = url + ".device_count";
    item["type"] = "out.text";
    item["val"] = device_count;
  }
  
  // Добавляем данные от каждого устройства
  RS485Device* current_device = devices;
  while (current_device) {
    // Пример для air_control устройств (тип 0)
    if (current_device->device_type == RS485_DEVICE_AIR_CONTROL) {
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".temperature";
        item["type"] = "out.text";
        item["val"] = "-";
        item["mqtt"] = current_device->mqtt_prefix + "/temperature";
      }
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".humidity";
        item["type"] = "out.text";
        item["val"] = "-";
        item["mqtt"] = current_device->mqtt_prefix + "/humidity";
      }
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".pressure";
        item["type"] = "out.text";
        item["val"] = "-";
        item["mqtt"] = current_device->mqtt_prefix + "/pressure";
      }
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".angle";
        item["type"] = "out.text";
        item["val"] = "-";
        item["mqtt"] = current_device->mqtt_prefix + "/angle";
      }
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".valve_angle";
        item["type"] = "out.text";
        item["val"] = "-";
        item["mqtt"] = current_device->mqtt_prefix + "/valve_angle";
      }
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".valve_state";
        item["type"] = "out.text";
        item["val"] = "-";
        item["mqtt"] = current_device->mqtt_prefix + "/valve_state";
      }
    }
    else if (current_device->device_type == RS485_DEVICE_CURTAIN) {
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".position";
        item["type"] = "out.text";
        item["val"] = current_device->position;
      }
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".target_position";
        item["type"] = "out.text";
        item["val"] = current_device->target_position;
      }
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".state";
        item["type"] = "out.text";
        item["val"] = current_device->state;
      }
      {
        JsonObject item = array2.createNestedObject();
        item["code"] = url + ".dev" + String(current_device->address) + ".online";
        item["type"] = "out.text";
        item["val"] = current_device->online;
      }
    }
    current_device = current_device->next;
  }
}

void MY_485_Model_init() {
  addModel(new MY_485_Model());
}

#endif
