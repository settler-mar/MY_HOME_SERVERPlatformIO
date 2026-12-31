#ifndef MY_485_CUSTOM_ADDRESSES_H
#define MY_485_CUSTOM_ADDRESSES_H
#if MY_485_CUSTOM_MODBUS_ENABLED

namespace {
uint8_t customLocalNumber(const CustomModbusRuntime::Device& dev) {
#ifdef LOCAL_ADDRESS_ID
  return LocalAddress::busSlots.names[dev.slot];
#else
  return dev.address;
#endif
}

String customLocalBase(const CustomModbusRuntime::Device& dev) {
  return "my_485.dev" + String(customLocalNumber(dev));
}

String customMqttRoot() {
  return "my_home/" + getChipId() + "/rs485";
}

String customMqttBase(const CustomModbusRuntime::Device& dev) {
  return customMqttRoot() + "/dev" + String(customLocalNumber(dev));
}

bool customParseValue(const String& val, double& value) {
  String input = val;
  input.trim();
  if (!input.length() || input.length() > 32) return false;
  for (unsigned j = 0; j < input.length(); ++j) {
    const char c = input[j];
    if (!(c >= '0' && c <= '9') && c != '+' && c != '-' && c != '.' && c != 'e' && c != 'E')
      return false;
  }
  char* end;
  value = strtod(input.c_str(), &end);
  return end != input.c_str() && !*end && std::isfinite(value);
}

#ifdef MQTT_CLIENT
String customFormatToken(uint64_t token) {
  if (!token) return "";
  char text[17];
  snprintf(text, sizeof(text), "%08lx%08lx",
           (unsigned long)(token >> 32), (unsigned long)(token & UINT32_MAX));
  return String(text);
}

uint64_t customNewToken() {
#ifdef ESP32
  const uint64_t high = esp_random();
  const uint64_t token = (high << 32) | esp_random();
  return token ? token : 1;
#else
  // Custom Modbus transport is not supported on this platform.
  return 0;
#endif
}
#endif

bool customMqttMode(uint8_t mode) {
  return mode == uint8_t(ModbusMap::PollMode::EveryCycle) ||
         mode == uint8_t(ModbusMap::PollMode::Every20Cycles) ||
         mode == uint8_t(ModbusMap::PollMode::Every60Cycles);
}
}

void MY_485_Model::customRuntimePublish(CustomModbusRuntime::Device& dev, uint8_t index) {
  if (!customLocalNumber(dev)) return;
  const uint8_t channel = dev.map->params[index].channel;
  char value[32] = "unknown";
  if (dev.values[index].valid) {
    snprintf(value, sizeof(value), "%.17g", dev.values[index].value);
    ModelSetLocalStart(customLocalBase(dev) + ".param" + String(channel), String(value));
  }
#ifdef MQTT_CLIENT
  if (customMqttMode(dev.modes[index]))
    pub_value_retained("m" + customMqttBase(dev) + "/param" + String(channel), String(value));
#endif
}

void MY_485_Model::customRuntimeAvailability(CustomModbusRuntime::Device& dev) {
#ifdef MQTT_CLIENT
  if (!customLocalNumber(dev)) return;
  const String base = "m" + customMqttBase(dev);
  pub_value_retained(base + "/availability", dev.online ? "online" : "offline");
  if (!dev.online) {
    for (uint8_t i = 0; i < dev.map->count; ++i)
      if (customMqttMode(dev.modes[i]) && ModbusMap::canRead(dev.map->params[i].access))
        pub_value_retained(base + "/param" + String(dev.map->params[i].channel), "unknown");
  }
#endif
}

bool MY_485_Model::customRuntimeDataIn(const String& addr, const String& val) {
#ifdef MQTT_CLIENT
  if (addr.startsWith("mmy_home/") && addr == "m" + customMqttRoot() + "/write") {
    const String token = customMqttWriteToken();
    if (!token.length() || val.length() > 64 || !val.startsWith(token + ":")) return true;
    // Consume even a rejected command. A retained payload must never retry.
    custom_mqtt_token = customNewToken();
    pub_value_retained("m" + customMqttRoot() + "/write_token", customFormatToken(custom_mqtt_token));
    for (auto* dev = custom_runtime.devices; dev; dev = dev->next) {
      if (!dev->mqttWriteEnabled || !dev->writeEnabled) continue;
      const String prefix = token + ":" + String(customLocalNumber(*dev)) + ":";
      if (!val.startsWith(prefix)) continue;
      for (uint8_t i = 0; i < dev->map->count; ++i) {
        const uint8_t channel = dev->map->params[i].channel;
        const String parameter = prefix + String(channel) + ":";
        if (!val.startsWith(parameter)) continue;
        double value;
        if (customParseValue(val.substring(parameter.length()), value))
          customWrite(dev->address, channel, value, true);
        return true;
      }
    }
    return true;
  }
#endif
  if (!addr.startsWith("lmy_485.dev")) return false;
  for (auto* dev = custom_runtime.devices; dev; dev = dev->next) {
    const String prefix = "l" + customLocalBase(*dev) + ".cmd";
    if (!addr.startsWith(prefix)) continue;
    for (uint8_t i = 0; i < dev->map->count; ++i) {
      const auto& param = dev->map->params[i];
      if (addr != prefix + String(param.channel)) continue;
      double value;
      if (customParseValue(val, value))
        customWrite(dev->address, param.channel, value);
      return true;
    }
    return true;
  }
  return false;
}

// One subscription for all custom command inputs, independent of map size.
#ifdef MQTT_CLIENT
void MY_485_Model::customRuntimeCollectMqtt(MqttTopicSet& out) {
  for (auto* dev = custom_runtime.devices; dev; dev = dev->next)
    if (dev->writeEnabled && dev->mqttWriteEnabled) {
      out.addRaw(customMqttRoot() + "/write");
      return;
    }
}
#endif

void MY_485_Model::customRuntimeMqttTick() {
#ifdef MQTT_CLIENT
  if (!mqtt_connect || !config.mqtt_enabled) {
    if (custom_mqtt_generation) customRuntimeRevokeMqtt();
    custom_mqtt_token = 0;
    custom_mqtt_generation = 0;
    return;
  }
  const uint32_t generation = mqttCurrentSessionGeneration();
  // Only scan permissions when the connection or configuration changes.
  if (generation == custom_mqtt_generation && bus_revision == custom_mqtt_revision) return;
  if (custom_mqtt_generation && generation != custom_mqtt_generation) customRuntimeRevokeMqtt();
  custom_mqtt_generation = generation;
  custom_mqtt_revision = bus_revision;
  bool enabled = false;
  for (auto* dev = custom_runtime.devices; dev; dev = dev->next)
    if (dev->writeEnabled && dev->mqttWriteEnabled) { enabled = true; break; }
  custom_mqtt_token = enabled ? customNewToken() : 0;
  pub_value_retained("m" + customMqttRoot() + "/write_token", customFormatToken(custom_mqtt_token));
#endif
}

String MY_485_Model::customMqttWriteToken() {
#ifdef MQTT_CLIENT
  customRuntimeMqttTick();
  if (mqtt_connect && custom_mqtt_generation == mqttCurrentSessionGeneration())
    return customFormatToken(custom_mqtt_token);
#endif
  return "";
}

bool MY_485_Model::customRuntimeSocketValues(JsonDocument& root, uint8_t page) {
  const uint8_t perPage = 8;
  for (auto* dev = custom_runtime.devices; dev; dev = dev->next) {
    const uint8_t pages = (dev->map->count + perPage - 1) / perPage;
    if (page >= pages) { page -= pages; continue; }
    const String base = customLocalBase(*dev);
    JsonObject group = root.createNestedObject();
    group["href"] = "/#my_485_custom_device:id=" + String(dev->address);
    group["title"] = "Modbus · " + String(customLocalNumber(*dev));
    JsonArray data = group.createNestedArray("data");
    const unsigned first = page * perPage;
    for (unsigned i = first; i < first + perPage && i < dev->map->count; ++i) {
      if (!dev->modes[i]) continue;
      const auto& param = dev->map->params[i];
      const String channel = String(param.channel);
      if (ModbusMap::canRead(param.access)) {
        JsonObject item = data.createNestedObject();
        item["code"] = base + ".param" + channel;
        item["title"] = "Parameter " + channel;
        item["type"] = "in.analog";
        if (dev->values[i].valid) item["val"] = dev->values[i].value;
        else item["val"] = nullptr;
#ifdef MQTT_CLIENT
        if (customMqttMode(dev->modes[i]))
          item["mqtt"] = "m" + customMqttBase(*dev) + "/param" + channel;
#endif
      }
      if (dev->writeEnabled && ModbusMap::canWrite(param.access)) {
        JsonObject item = data.createNestedObject();
        item["code"] = base + ".cmd" + channel;
        item["title"] = "Command " + channel;
        item["type"] = "out.text";
        item["val"] = nullptr;
      }
    }
    return true;
  }
  return false;
}

void MY_485_Model::customRuntimeRetire(uint8_t slot, uint8_t number, uint64_t mask) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (slot >= 16 || !number) return;
  custom_ha_remove[slot] |= mask;
  custom_ha_names[slot] = number;
#endif
}

void MY_485_Model::customRuntimeDiscovery(bool remove) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (remove) custom_ha_publish = 0;
  for (auto* dev = custom_runtime.devices; dev; dev = dev->next) {
    if (!remove) {
      custom_ha_publish |= uint16_t(1U << dev->slot);
      continue;
    }
    uint64_t mask = 0;
    for (uint8_t i = 0; i < dev->map->count; ++i)
      if (ModbusMap::canRead(dev->map->params[i].access) && customMqttMode(dev->modes[i]))
        mask |= uint64_t(1) << dev->map->params[i].channel;
    customRuntimeRetire(dev->slot, customLocalNumber(*dev), mask);
  }
  custom_ha_index = 0;
  custom_ha_metadata.reset();
  custom_ha_metadata_id = 0;
#endif
}

void MY_485_Model::customRuntimeDiscoveryTick() {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!mqtt_connect || !config.mqtt_enabled || start_init ||
      int32_t(millis() - custom_ha_next) < 0) return;
  // One channel per pass. Remove an old configuration before publishing a replacement.
  for (uint8_t slot = 0; slot < 16; ++slot) {
    uint64_t& mask = custom_ha_remove[slot];
    if (!mask) continue;
    for (uint8_t channel = 1; channel <= 63; ++channel) {
      const uint64_t bit = uint64_t(1) << channel;
      if (!(mask & bit)) continue;
      const String number = String(custom_ha_names[slot]);
      const String suffix = String(channel);
      const bool removed = haDiscoveryRemoveChecked("sensor", "rs485_custom_" + number + "_" + suffix);
      const bool cleared = removed && mqttPublish(customMqttRoot() + "/dev" + number + "/param" + suffix, "", true);
      custom_ha_next = millis() + (cleared ? 50 : 1000);
      if (!cleared) return;
      mask &= ~bit;
      if (!mask) {
        bool present = false;
        for (auto* dev = custom_runtime.devices; dev; dev = dev->next)
          if (dev->slot == slot) { present = true; break; }
        if (!present)
          pub_value_retained("m" + customMqttRoot() + "/dev" + number + "/availability", "offline");
      }
      return;
    }
  }
  while (custom_ha_publish) {
    uint8_t slot = 0;
    while (!(custom_ha_publish & (1U << slot))) ++slot;
    auto* dev = custom_runtime.devices;
    while (dev && dev->slot != slot) dev = dev->next;
    if (!dev || custom_ha_index >= dev->map->count) {
      custom_ha_publish &= ~(1U << slot);
      custom_ha_index = 0;
      continue;
    }
    const uint8_t i = custom_ha_index++;
    const auto& param = dev->map->params[i];
    if (!ModbusMap::canRead(param.access) || !customMqttMode(dev->modes[i])) continue;
    const String number = String(customLocalNumber(*dev));
    const String id = "rs485_custom_" + number;
    const String base = customLocalBase(*dev);
    const String mqtt = customMqttBase(*dev);
    const String channel = String(param.channel);
    // Load names and units only for the discovery pass. Keep the polling map compact.
    if (custom_ha_metadata_id != dev->map->id) {
      custom_ha_metadata_id = dev->map->id;
      custom_ha_metadata.reset(new (std::nothrow) DynamicJsonDocument(
        JSON_OBJECT_SIZE(2) + JSON_ARRAY_SIZE(dev->map->count) +
        dev->map->count * (JSON_OBJECT_SIZE(3) + 90) + 128));
      if (custom_ha_metadata) {
        StaticJsonDocument<256> filter;
        filter["name"] = true;
        filter["parameters"][0]["channel"] = true;
        filter["parameters"][0]["name"] = true;
        filter["parameters"][0]["unit"] = true;
        File file = FileFS.open("/config/cm_map_" + String(dev->map->id) + ".json", "r");
        if (!file || deserializeJson(*custom_ha_metadata, file, DeserializationOption::Filter(filter)))
          custom_ha_metadata.reset();
      }
    }
    DynamicJsonDocument discovery(896);
    discovery["name"] = "Parameter " + channel;
    String deviceName = "Modbus " + number;
    if (custom_ha_metadata) {
      JsonVariantConst metadata = custom_ha_metadata->as<JsonVariantConst>();
      const char* mapName = metadata["name"] | "";
      if (*mapName && strlen(mapName) <= 64) deviceName = String(mapName) + " · " + number;
      for (JsonVariantConst row : metadata["parameters"].as<JsonArrayConst>()) {
        if (row["channel"] != param.channel) continue;
        const char* label = row["name"] | "";
        const char* unit = row["unit"] | "";
        if (*label && strlen(label) <= 64) discovery["name"] = label;
        if (*unit && strlen(unit) <= 16) discovery["unit_of_measurement"] = unit;
        break;
      }
    }
    discovery["state_topic"] = mqtt + "/param" + channel;
    discovery["availability_topic"] = mqtt + "/availability";
    discovery["my_home_code"] = base + ".param" + channel;
    discovery["my_home_parent"] = base;
    haDiscoveryPublish("sensor", id + "_" + channel, discovery, id, deviceName);
    char value[32] = "unknown";
    if (dev->values[i].valid) snprintf(value, sizeof(value), "%.17g", dev->values[i].value);
    pub_value_retained("m" + mqtt + "/param" + channel, String(value));
    pub_value_retained("m" + mqtt + "/availability", dev->online ? "online" : "offline");
    custom_ha_next = millis() + 50;
    return;
  }
  custom_ha_metadata.reset();
  custom_ha_metadata_id = 0;
#endif
}
#endif
#endif
