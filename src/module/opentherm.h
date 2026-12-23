#ifndef MY_HOME_OPENTHERM_H
#define MY_HOME_OPENTHERM_H

#include <OpenTherm.h>
#include "../base/retained_state.h"
#if defined(ESP32) && defined(ENABLE_OT_STATS)
#include "opentherm_stats.h"
#endif
#include <math.h>
#include <stdlib.h>

// Kind: 0 = unsigned word/flags, 1 = signed f8.8, 2 = signed word.
struct OTReading {
  uint8_t id;
  const char* key;
  uint8_t kind;
  uint16_t raw = 0;
  uint32_t stamp = 0;
  uint32_t retry = 0;
  uint32_t last_pub_ms = 0;
};

class OpenThermModel : public BaseModule {
public:
  OpenThermModel() : bus(OPENTHERM_IN_PIN, OPENTHERM_OUT_PIN) {
    name = "OpenTherm";
    url = "opentherm";
    const char* commands[] = {"ch_enable", "supply_set", "dhw_enable", "dhw_set", "max_modulation"};
    for (const char* command : commands) {
      subscribe_value("lopentherm." + String(command));
      subscribe_value("opentherm." + String(command));
    }
    DynamicJsonDocument stored(512);
    if (loadJsonFile(settings_path, stored)) {
      Settings next;
      if (parseSettings(stored["dhw_enable"] | "", stored["dhw_set"] | "",
                        stored["max_modulation"] | "", next))
        applySettings(next);
    }
#ifdef ESP32
    retained.begin();
#endif
    bus.begin([this](unsigned long frame, OpenThermResponseStatus status) { receive(frame, status); });
  }

  void loopFast() override { bus.process(); }

  void loop() override {
    uint32_t now = millis();
#if defined(ESP32) && defined(ENABLE_OT_STATS)
    if (stats.seen && !stats.fresh(now)) stats.gap();
#endif
    bus.process();
#if defined(ESP32) && defined(ENABLE_OT_STATS)
    publishStats();
#endif
    if (!bus.isReady()) return;
    uint8_t id;
    uint16_t value = 0;
    bool write = false;
    bool scan = false;
    if (!status_sent || now - status_sent >= 1000) {
      id = 0;
      // Heating needs fresh enable AND setpoint commands. DHW remains independent.
      bool heat = heatRequested();
      value = (heat ? 0x100 : 0) | (dhw_enable ? 0x200 : 0);
      status_sent = now ? now : 1;
    } else {
      if (now - last_sent < 150) return;
      uint8_t slot = phase++ % 8;
      if (slot == 0 || slot == 2 || slot == 4 || slot == 6) {
        if (scan_running) {
          id = readings[scan_next].id;
          scan = true;
        } else {
          OTReading& r = readings[cursor];
          cursor = (cursor + 1) % reading_count;
          if (!pollEnabled(r.id) || (r.retry && (int32_t)(now - r.retry) < 0)) return;
          id = r.id;
        }
      } else {
        write = true;
        if (slot == 1) { id = 1; value = uint16_t(supply * 256); }
        else if (slot == 3 && modulation_set) { id = 14; value = uint16_t(modulation * 256); }
        else if (slot == 5 && dhw_set) { id = 56; value = uint16_t(dhw * 256); }
        else return;
        if (write_retry[writeIndex(id)] &&
            (int32_t)(now - write_retry[writeIndex(id)]) < 0) return;
      }
    }
    pending_id = id;
    pending_write = write;
    if (bus.sendRequestAsync(bus.buildRequest(write ? OpenThermMessageType::WRITE_DATA :
        OpenThermMessageType::READ_DATA, static_cast<OpenThermMessageID>(id), value))) {
      last_sent = now;
      pending_scan = scan;
      if (id == 0) status_request = value >> 8;
      if (write) pending_write_value = value;
    }
#if defined(ESP32) && defined(ENABLE_OT_STATS)
    else if (id == 0) stats.gap();
#endif
  }

#ifdef OPENTHERM_HA
  void haDiscovery(bool remove) override {
    haSensor(remove, "connected", "OpenTherm", "connectivity");
    haSensor(remove, "fault", "Boiler fault", "problem");
    haSensor(remove, "flame", "Flame", nullptr);
    haSensor(remove, "ch_active", "Heating", "heat");
    haSensor(remove, "dhw_active", "Hot water", nullptr);
    haSensor(remove, "supply", "Supply temperature", "temperature", "°C");
    haSensor(remove, "dhw_temperature", "Hot water temperature", "temperature", "°C");
    haSensor(remove, "modulation", "Modulation", nullptr, "%");
    ha_state = "";
  }
#endif

  void loopSecond() override {
#ifdef OPENTHERM_HA
    publishHA();
#endif
    if (errors != published_errors && millis() - last_error_pub_ms >= 30000UL)
      publishErrors(millis());
    if (scan_running && !connected()) {
      scan_running = false;
      scan_interrupted = true;
    }
    const bool online = telemetryConnected();
    const bool heat = heatRequested();
    const bool fresh = enable_stamp && supply_stamp && millis() - enable_stamp < 120000 &&
      millis() - supply_stamp < 120000;
    if (!status_published || online != published_online) {
      emit("connected", online ? 1 : 0);
    }
    if (!status_published || heat != published_heat)
      ModelSendSocket(url + ".ch_enable", heat ? "1" : "0");
    if (!status_published || fresh != published_fresh)
      emit("command_fresh", fresh ? 1 : 0);
    const int16_t fault_code = currentFaultCode();
    if (!status_published || online != published_online || fault_code != published_fault_code) {
      ModelSendSocket(url + ".fault_code", faultCodeText(connected(), fault_code));
      published_fault_code = fault_code;
    }
    status_published = true;
    published_online = online;
    published_heat = heat;
    published_fresh = fresh;
  }

  void dataIn(String addr, String val) override {
    if (addr.startsWith("l")) addr.remove(0, 1);
    if (!addr.startsWith("opentherm.")) return;
    addr.remove(0, 10);
    if (addr == "ch_enable" || addr == "dhw_enable") {
      if (val != "0" && val != "1") return;
      if (addr == "ch_enable") {
        ch_enable = val == "1";
        enable_stamp = millis() ? millis() : 1;
      }
      else dhw_enable = val == "1";
      if (addr == "dhw_enable") ModelSendSocket(url + ".dhw_enable", dhw_enable ? "1" : "0");
      return;
    }
    if (val == "-" && (addr == "dhw_set" || addr == "max_modulation")) {
      if (addr == "dhw_set") dhw_set = false;
      else modulation_set = false;
      ModelSendSocket(url + "." + addr, "-");
      ModelSendSocket(url + "." + addr + ".reply", "Уставка не задана");
      return;
    }
    char* end = nullptr;
    float number = strtof(val.c_str(), &end);
    if (end == val.c_str() || *end || !isfinite(number)) return;
    if (addr == "supply_set" && number >= 20 && number <= 80) {
      supply = number; supply_stamp = millis() ? millis() : 1;
      ModelSendSocket(url + ".supply_set", String(supply, 2));
    } else if (addr == "dhw_set" && number >= 30 && number <= 60) {
      dhw = number; dhw_set = true;
      ModelSendSocket(url + ".dhw_set", String(dhw, 2));
    } else if (addr == "max_modulation" && number >= 0 && number <= 100) {
      modulation = number; modulation_set = true;
      ModelSendSocket(url + ".max_modulation", String(modulation, 2));
    }
  }

  bool config_http(String path) override {
    if (path != "/opentherm") return false;
    DynamicJsonDocument reply(8192);
    if (server.method() == HTTP_POST && server.hasArg("scan_action")) {
      const String action = server.arg("scan_action");
      if (action == "start") {
        if (scan_running) {
          reply["msg"] = "Проверка уже идёт";
        } else if (!connected()) {
          reply["msg"] = "Нет связи с котлом. Дождитесь ответа на запрос статуса.";
        } else {
          scan_next = 0;
          pending_scan = false;
          scan_interrupted = false;
          scan_running = true;
          reply["reload"] = true;
        }
      } else if (action == "refresh") {
        reply["reload"] = true;
      }
    } else if (server.method() == HTTP_POST && server.hasArg("heating_action")) {
      const String action = server.arg("heating_action");
      float target;
      if (action == "off") {
        dataIn("opentherm.ch_enable", "0");
        reply["msg"] = "Запрос отопления снят";
      } else if (action == "on" && parseOptional(server.arg("supply_set"), 20, 80, target) && target >= 20) {
        dataIn("opentherm.supply_set", String(target, 2));
        dataIn("opentherm.ch_enable", "1");
        reply["msg"] = "Запрос отопления отправлен на срок до 120 секунд";
      } else {
        reply["msg"] = "Укажите температуру подачи от 20 до 80 °C";
      }
    } else if (server.method() == HTTP_POST) {
      Settings next;
      if (!parseSettings(server.arg("dhw_enable"), server.arg("dhw_set"),
                         server.arg("max_modulation"), next)) {
        reply["msg"] = "Проверьте параметры OpenTherm";
      } else {
        DynamicJsonDocument stored(512);
        settingsJson(stored, next);
        if (saveJsonFileAtomic(settings_path, stored)) {
          applySettings(next);
          reply["msg"] = "Настройки OpenTherm сохранены";
        } else {
          reply["msg"] = "Не удалось сохранить настройки OpenTherm";
        }
      }
    }

    settingsJson(reply, settings);
    reply["connected"] = connected() ? "Есть связь" : "Нет связи";
    scanJson(reply);
    reply["supply_set"] = String(supply, 2);
    const bool online = connected();
    reply["heating_state"] = online ? ((slave_status & 2) ? "Активно" : "Неактивно") : "Нет данных";
    reply["dhw_state"] = online ? ((slave_status & 4) ? "Активно" : "Неактивно") : "Нет данных";
    reply["dhw_set_readback"] = readingText(56, " °C");
    reply["modulation_readback"] = readingText(17, " % (текущая)");
    reply["dhw_temperature"] = readingText(26, " °C");
    reply["exhaust_temperature"] = readingText(33, " °C");
    reply["flame_state"] = online ? ((slave_status & 8) ? "Есть пламя" : "Нет пламени") : "Нет данных";
    reply["fault_code"] = faultCodeText(online, currentFaultCode());
    reply["fault_state"] = online ? ((slave_status & 1) ? "Авария" : "Нет аварии") : "Недоступно: нет связи";
    if (!online || (slave_status & 1))
      reply["fault_state"] = reply["fault_state"].as<String>() + ". Код: " + reply["fault_code"].as<String>();
    reply["exchange_errors"] = errors;
    reply["exchange_timeouts"] = timeouts;
    if (status_stamp)
      reply["last_status_age_s"] = (millis() - status_stamp) / 1000UL;
    reply["supply_readback"] = writeText(1, uint16_t(supply * 256), " °C") +
      ". Подача: " + readingText(25, " °C");
    if (dhw_set)
      reply["dhw_set_readback"] = writeText(56, uint16_t(dhw * 256), " °C") +
        ". Уставка котла: " + readingText(56, " °C");
    if (modulation_set)
      reply["modulation_readback"] = writeText(14, uint16_t(modulation * 256), " %") +
        ". Текущая: " + readingText(17, " %");
    String telemetry;
    for (const OTReading& reading : readings) {
      if (!online || !reading.stamp || millis() - reading.stamp >= 120000) continue;
      telemetry += "ID " + String(reading.id) + " · " + reading.key + ": " +
        String(decode(reading), reading.kind == 1 ? 2 : 0) + "<br>";
    }
    reply["telemetry"] = telemetry.length() ? telemetry : String("Нет свежих показаний");
#ifdef ESP32
    const RetainedHeatingState& last = retained.previous();
    if (last.format) {
      JsonObject previous = reply.createNestedObject("previous_boot");
      previous["uptime_s"] = last.uptime_s;
      if (last.flags & 0x10000UL) {
        previous["heating_request"] = (last.flags & 0x100) != 0;
        previous["boiler_status"] = last.flags & 0xff;
      }
      if (last.flags & 0x20000UL) {
        previous["supply_request"] = last.supply_request / 256.0f;
        previous["supply_ack"] = (last.flags & 0x40000UL) != 0;
        if (last.flags & 0x40000UL)
          previous["supply_reply"] = last.supply_reply / 256.0f;
      }
    }
#endif
    reply["rx_pin"] = OPENTHERM_IN_PIN;
    reply["tx_pin"] = OPENTHERM_OUT_PIN;
    String response;
#if defined(ESP32) && defined(ENABLE_OT_STATS)
    if (!serializeStatsReply(reply, response)) {
      server.send(503, "application/json", "{\"error\":\"low_memory\"}");
      return true;
    }
#else
    serializeJson(reply, response);
#endif
    server.send(200, "application/json; charset=utf-8", response);
    return true;
  }

  void val(JsonDocument& root) override {
    JsonObject card = root.createNestedObject();
    card["title"] = name;
    card["href"] = "/#" + url;
    JsonArray values = card.createNestedArray("data");
    control(values, "Отопление", "ch_enable", "out.didgi", heatRequested() ? 1 : 0);
    control(values, "ГВС", "dhw_enable", "out.didgi", dhw_enable ? 1 : 0);
    control(values, "Уставка подачи, °C", "supply_set", "out.number", supply, 20, 80, 1, " °C");
    control(values, "Уставка ГВС, °C", "dhw_set", "out.number", dhw_set ? dhw : NAN, 30, 60, 56, " °C");
    control(values, "Предел модуляции, %", "max_modulation", "out.number",
            modulation_set ? modulation : NAN, 0, 100, 14, " %");
    control(values, "Связь", "connected", "in.didgi", telemetryConnected() ? 1 : 0);
    control(values, "Отопление активно", "ch_active", "in.didgi", onlineFlag(2));
    control(values, "ГВС активно", "dhw_active", "in.didgi", onlineFlag(4));
    control(values, "Пламя", "flame", "in.didgi", onlineFlag(8));
    control(values, "Авария", "fault", "in.didgi", onlineFlag(1));
    for (const char* key : {"dhw_min", "dhw_max"}) {
      JsonObject item = values.createNestedObject();
      item["type"] = "in.analog";
      item["code"] = url + "." + key;
      item["unit"] = "°C";
      item["val"] = nullptr;
      if (dhw_bounds_received)
        item["val"] = dhwBound(strcmp(key, "dhw_max") == 0);
    }
    JsonObject fault_code = values.createNestedObject();
    fault_code["title"] = "Код неисправности OpenTherm";
    fault_code["type"] = "in.text";
    fault_code["code"] = url + ".fault_code";
    fault_code["val"] = faultCodeText(connected(), currentFaultCode());
    for (const OTReading& r : readings) {
      if (!connected() || !r.stamp || millis() - r.stamp >= 120000) continue;
      JsonObject item = values.createNestedObject();
      item["type"] = "in.analog";
      item["code"] = url + "." + r.key;
      item["val"] = decode(r);
    }
#if defined(ESP32) && defined(ENABLE_OT_STATS)
    const uint32_t now = millis();
    for (uint8_t i = 0; i < statsCount; ++i) {
      JsonObject item = values.createNestedObject();
      item["title"] = statsTitle[i];
      item["type"] = i == 0 ? "in.didgi" : "in.analog";
      item["code"] = url + "." + statsKey[i];
      item["val"] = statsValue(i, now);
      if (i == 5) item["unit"] = "s";
    }
#endif
  }

  void writeTelemetry(JsonObject item) const {
    item["connected"] = telemetryConnected();
    item["dhw_min"] = nullptr;
    item["dhw_max"] = nullptr;
    if (dhw_bounds_received) {
      item["dhw_min"] = dhwBound(false);
      item["dhw_max"] = dhwBound(true);
    }
    item["ch_active"] = nullptr;
    item["dhw_active"] = nullptr;
    item["flame"] = nullptr;
    item["fault"] = nullptr;
    if (status_stamp) {
      item["ch_active"] = (slave_status & 2) != 0;
      item["dhw_active"] = (slave_status & 4) != 0;
      item["flame"] = (slave_status & 8) != 0;
      item["fault"] = (slave_status & 1) != 0;
    }
  }

  int8_t boilerOn(bool enabled) const {
    if (!telemetryConnected()) return -1;
    return enabled && activity_stamp && millis() - activity_stamp < 30000UL;
  }

private:
#if defined(ESP32) && defined(ENABLE_OT_STATS)
  // Only loopProcessing handles bus.process(), HTTP and the WebSocket snapshot.
  OpenThermStats stats;
  static constexpr uint8_t statsCount = 6;
  static constexpr const char* statsKey[statsCount] = {
    "status_fresh", "observed_starts", "observed_cycles", "short_cycles", "incomplete", "observed_s"
  };
  static constexpr const char* statsTitle[statsCount] = {
    "Свежий статус котла", "Пуски горелки", "Полные циклы горелки",
    "Циклы короче 3 мин", "Неполные фрагменты", "Горение за полные циклы, с"
  };
  uint32_t sentStats[statsCount] = {};

  bool serializeStatsReply(JsonDocument& reply, String& response) const {
    size_t length = measureJson(reply);
    if (!reply.capacity() || reply.overflowed() || !response.reserve(length + 1)) return false;
    // Reserve the original response first. Statistics must not displace settings.
    if (reply.capacity() - reply.memoryUsage() >= JSON_OBJECT_SIZE(18)) {
      writeStats(reply.createNestedObject("burner_stats"));
      const size_t extended = measureJson(reply);
      if (!reply.overflowed() && response.reserve(extended + 1))
        length = extended;
      else
        reply.remove("burner_stats");
    }
    return serializeJson(reply, response) == length;
  }

  uint32_t statsValue(uint8_t index, uint32_t now) const {
    switch (index) {
      case 0: return stats.fresh(now);
      case 1: return stats.starts;
      case 2: return stats.cycles;
      case 3: return stats.short_cycles;
      case 4: return stats.incomplete;
      default: return stats.total_ms / 1000;
    }
  }

  void publishStats() {
    // Send at most one change per pass. Leave queue space for control messages.
    const uint32_t now = millis();
    for (uint8_t i = 0; i < statsCount; ++i) {
      const uint32_t value = statsValue(i, now);
      if (sentStats[i] == value) continue;
#ifdef TWO_CORE
      if (uxQueueSpacesAvailable(socketQueue) < 4) return;
#endif
      ModelSendSocket(url + "." + statsKey[i], String(value));
      sentStats[i] = value;
      return;
    }
  }

  void writeStats(JsonObject item) const {
    const uint32_t now = millis();
    for (uint8_t i = 0; i < statsCount; ++i) item[statsKey[i]] = statsValue(i, now);
    item["ch_cycles"] = stats.ch_cycles;
    item["dhw_cycles"] = stats.dhw_cycles;
    item["mixed_cycles"] = stats.mixed_cycles;
    item["unknown_cycles"] = stats.unknown_cycles;
    if (stats.cycles) {
      item["last_s"] = stats.last_ms / 1000;
      item["min_s"] = stats.min_ms / 1000;
      item["max_s"] = stats.max_ms / 1000;
      item["avg_s"] = stats.total_ms / stats.cycles / 1000;
    }
    if (stats.fresh(now) && stats.burning && stats.complete)
      item["current_s"] = stats.currentMs(now) / 1000;
    if (stats.min_modulation != 0xffff) {
      item["min_modulation"] = stats.min_modulation / 256.0f;
      item["max_modulation"] = stats.max_modulation / 256.0f;
    }
  }
#endif
#ifdef OPENTHERM_HA
  String ha_state;
  uint32_t ha_stamp = 0;

  String haTopic() const {
    return "my_home/" + getChipId() + "/opentherm/state";
  }

  void haSensor(bool remove, const char* key, const char* title, const char* device_class,
                const char* unit = nullptr) {
    String component = unit ? "sensor" : "binary_sensor";
    String oid = String("opentherm_") + key;
    if (remove) {
      haDiscoveryRemove(component, oid);
      return;
    }
    DynamicJsonDocument p(1024);
    p["name"] = title;
    p["state_topic"] = haTopic();
    p["value_template"] = String("{{ value_json.") + key + " | default('None') }}";
    p["expire_after"] = 150;
    if (device_class) p["device_class"] = device_class;
    if (unit) p["unit_of_measurement"] = unit;
    if (strcmp(key, "connected") != 0) {
      p["availability_topic"] = haTopic();
      p["availability_template"] = String("{{ 'online' if value_json.") + key +
        " is defined else 'offline' }}";
    }
    haDiscoveryPublish(component, oid, p);
  }

  void publishHA() {
    if (!mqtt_connect || start_init || !ha_discovery_model || !ha_discovery_model->isEnabled()) {
      ha_state = "";
      return;
    }
    StaticJsonDocument<256> state;
    const bool online = connected();
    state["connected"] = online ? "ON" : "OFF";
    if (online) {
      state["fault"] = slave_status & 1 ? "ON" : "OFF";
      state["ch_active"] = slave_status & 2 ? "ON" : "OFF";
      state["dhw_active"] = slave_status & 4 ? "ON" : "OFF";
      state["flame"] = slave_status & 8 ? "ON" : "OFF";
      for (const OTReading& r : readings) {
        if (r.id != 17 && r.id != 25 && r.id != 26) continue;
        if (r.stamp && millis() - r.stamp < 120000UL) state[r.key] = decode(r);
      }
    }
    String payload;
    serializeJson(state, payload);
    // Refresh before HA expires the state if the controller stops responding.
    if (payload == ha_state && millis() - ha_stamp < 60000UL) {
      MqttStatsGuard guard;
      ++mqttStats.otSkipped;
      return;
    }
    if (mqttPublish(haTopic(), payload)) {
      ha_state = payload;
      ha_stamp = millis();
    }
  }
#endif

  uint32_t exchange_stamp = 0, activity_stamp = 0;
  uint16_t dhw_bounds = 0;
  bool dhw_bounds_received = false;

  bool telemetryConnected() const {
    return exchange_stamp && millis() - exchange_stamp < 10000UL;
  }

  int dhwBound(bool upper) const {
    return int8_t(upper ? dhw_bounds >> 8 : dhw_bounds & 0xff);
  }

  bool heatRequested() const {
    const uint32_t now = millis();
    return ch_enable && enable_stamp && supply_stamp &&
      now - enable_stamp < 120000 && now - supply_stamp < 120000;
  }

  float onlineFlag(uint8_t mask) const {
    if (!status_stamp) return NAN;
    return (slave_status & mask) ? 1 : 0;
  }

  void control(JsonArray values, const char* title, const char* key, const char* type,
               float value, int min = 0, int max = 0, uint8_t id = 0, const char* unit = "") {
    JsonObject item = values.createNestedObject();
    item["title"] = title;
    item["type"] = type;
    item["code"] = url + "." + key;
    if (isfinite(value)) item["val"] = value;
    else item["val"] = nullptr;
    if (id) {
      item["optional"] = id != 1;
      item["min"] = min;
      item["max"] = max;
      item["readback_code"] = url + "." + key + ".reply";
      item["readback"] = isfinite(value) ? writeText(id, uint16_t(value * 256), unit) : "Уставка не задана";
    }
  }

  struct Settings {
    bool dhw_enable = true;
    float dhw_set = -1;
    float max_modulation = -1;
  };

  static constexpr const char* settings_path = "/config/opentherm.json";
  Settings settings;

  static bool parseOptional(String value, float min, float max, float& result) {
    value.trim();
    if (!value.length()) {
      result = -1;
      return true;
    }
    char* end = nullptr;
    result = strtof(value.c_str(), &end);
    return end != value.c_str() && !*end && isfinite(result) && result >= min && result <= max;
  }

  static bool parseSettings(const String& enabled, const String& temperature,
                            const String& limit, Settings& next) {
    if (enabled != "0" && enabled != "1") return false;
    next.dhw_enable = enabled == "1";
    return parseOptional(temperature, 30, 60, next.dhw_set) &&
           parseOptional(limit, 0, 100, next.max_modulation);
  }

  static void settingsJson(JsonDocument& root, const Settings& cfg) {
    root["dhw_enable"] = cfg.dhw_enable ? "1" : "0";
    root["dhw_set"] = cfg.dhw_set < 0 ? String() : String(cfg.dhw_set, 2);
    root["max_modulation"] = cfg.max_modulation < 0 ? String() : String(cfg.max_modulation, 2);
  }

  void applySettings(const Settings& next) {
    settings = next;
    dhw_enable = next.dhw_enable;
    dhw_set = next.dhw_set >= 0;
    modulation_set = next.max_modulation >= 0;
    if (dhw_set) dhw = next.dhw_set;
    if (modulation_set) modulation = next.max_modulation;
    write_retry[1] = 0;
    write_retry[2] = 0;
  }

  OpenTherm bus;
#ifdef ESP32
  RetainedState retained;
#endif
  uint8_t status_request = 0;
  bool status_published = false;
  bool published_online = false, published_heat = false, published_fresh = false;
  OTReading readings[30] = {
    {3,"slave_config",0}, {5,"fault_flags_code",0}, {6,"remote_parameter_flags",0},
    {15,"capacity_min_modulation",0}, {17,"modulation",1}, {18,"pressure",1},
    {19,"dhw_flow",1}, {25,"supply",1}, {26,"dhw_temperature",1},
    {27,"outside",1}, {28,"return",1}, {29,"storage",1}, {33,"exhaust",2},
    {34,"heat_exchanger",1}, {35,"fan_speed",0}, {36,"flame_current",1},
    {48,"dhw_bounds",0}, {49,"supply_bounds",0}, {56,"dhw_setpoint",1},
    {57,"max_supply_setpoint",1}, {115,"diagnostic_code",0},
    {116,"burner_starts",0}, {117,"ch_pump_starts",0}, {118,"dhw_pump_starts",0},
    {119,"dhw_burner_starts",0}, {120,"burner_hours",0}, {121,"ch_pump_hours",0},
    {122,"dhw_pump_hours",0}, {123,"dhw_burner_hours",0}, {125,"slave_version",0}
  };
  static const uint8_t reading_count = 30;
  struct ScanResult {
    const char* label = nullptr;
    uint16_t raw = 0;
    bool supported = false;
  };
  ScanResult scan_results[reading_count];
  uint8_t scan_next = 0;
  bool scan_running = false, scan_interrupted = false, pending_scan = false;

  bool connected() const {
    return status_stamp && millis() - status_stamp < 10000;
  }

  int16_t currentFaultCode() const {
    if (connected()) {
      for (const OTReading& r : readings)
        if (r.id == 5 && r.stamp && millis() - r.stamp < 120000UL)
          return r.raw & 0xff;
    }
    return -1;
  }

  static String faultCodeText(bool online, int16_t code) {
    if (!online) return "Недоступен: нет связи";
    if (code < 0) return "Нет свежего ответа ID 5";
    return String(code);
  }

  static bool pollEnabled(uint8_t id) {
#ifdef OPENTHERM_POLL_IDS
    constexpr uint8_t ids[] = {OPENTHERM_POLL_IDS};
    for (uint8_t allowed : ids) if (allowed == id) return true;
    return false;
#else
    return true;
#endif
  }

  void scanJson(JsonDocument& reply) const {
    String progress;
    if (scan_running) progress = "Проверка идёт";
    else if (scan_interrupted) progress = "Прервано: потеряна связь";
    else if (scan_next == reading_count) progress = "Проверка завершена";
    else progress = "Проверка ещё не запускалась";
    progress += " (" + String(scan_next) + "/" + String(reading_count) + ")";
    String lines, ids;
    for (uint8_t i = 0; i < scan_next; ++i) {
      const OTReading& reading = readings[i];
      const ScanResult& result = scan_results[i];
      lines += "ID " + String(reading.id) + " · " + reading.key + " · " + result.label;
      if (result.supported) {
        OTReading sample = reading;
        sample.raw = result.raw;
        lines += ": " + String(decode(sample), reading.kind == 1 ? 2 : 0);
        if (ids.length()) ids += ", ";
        ids += String(reading.id);
      }
      lines += "<br>";
    }
    reply["scan_progress"] = progress;
    reply["scan_results"] = lines.length() ? lines : String("—");
    reply["scan_ids"] = ids.length() ? ids : String("—");
  }

  uint8_t cursor = 0, phase = 0, pending_id = 0, slave_status = 0;
  bool pending_write = false, ch_enable = false, dhw_enable = true;
  bool dhw_set = false, modulation_set = false;
  float supply = 40, dhw = 50, modulation = 100;
  uint32_t status_sent = 0, last_sent = 0, status_stamp = 0;
  uint32_t enable_stamp = 0, supply_stamp = 0, errors = 0;
  uint32_t published_errors = 0, last_error_pub_ms = 0, timeouts = 0;
  int16_t published_fault_code = -1;
  uint32_t write_retry[3] = {};
  struct WriteResult {
    uint32_t stamp = 0;
    uint16_t requested = 0;
    uint16_t echoed = 0;
    bool acknowledged = false;
  };
  WriteResult write_results[3];
  uint16_t pending_write_value = 0;

  static uint8_t writeIndex(uint8_t id) {
    return id == 1 ? 0 : id == 14 ? 1 : 2;
  }

  String writeText(uint8_t id, uint16_t requested, const char* unit) const {
    const WriteResult& result = write_results[writeIndex(id)];
    if (!connected() || !result.stamp || millis() - result.stamp >= 120000 ||
        result.requested != requested) return "Нет свежего подтверждения";
    if (!result.acknowledged) return "Команда не подтверждена";
    return String(result.echoed == requested ? "Подтверждено: " : "Котёл ответил: ") +
      String(result.echoed / 256.0f, 2) + unit;
  }

  float decode(const OTReading& r) const {
    return r.kind == 1 ? int16_t(r.raw) / 256.0f : r.kind == 2 ? int16_t(r.raw) : r.raw;
  }

  String readingText(uint8_t id, const char* unit) const {
    if (connected()) {
      for (const OTReading& reading : readings) {
        if (reading.id == id && reading.stamp && millis() - reading.stamp < 120000)
          return String(decode(reading), reading.kind == 1 ? 2 : 0) + unit;
      }
    }
    return "Нет данных";
  }

  void emit(const String& key, float value) {
    String addr = url + "." + key;
    ModelSetLocalStart(addr, value);
  }

  void publishErrors(uint32_t now) {
    published_errors = errors;
    last_error_pub_ms = now;
    emit("errors", errors);
  }

  void receive(unsigned long frame, OpenThermResponseStatus status) {
    uint32_t now = millis();
    bool valid = status == OpenThermResponseStatus::SUCCESS &&
      uint8_t(bus.getDataID(frame)) == pending_id &&
      bus.getMessageType(frame) == (pending_write ? OpenThermMessageType::WRITE_ACK : OpenThermMessageType::READ_ACK);
    if (pending_scan && scan_running) {
      ScanResult& result = scan_results[scan_next++];
      result.supported = valid;
      result.raw = frame & 0xffff;
      result.label = "Некорректный ответ";
      if (valid) result.label = "Поддерживается";
      else if (status == OpenThermResponseStatus::TIMEOUT) result.label = "Нет ответа";
      else if (!bus.parity(frame) && uint8_t(bus.getDataID(frame)) == pending_id) {
        auto type = bus.getMessageType(frame);
        if (type == OpenThermMessageType::UNKNOWN_DATA_ID) result.label = "Неизвестный ID";
        else if (type == OpenThermMessageType::DATA_INVALID) result.label = "Данные недоступны";
      }
      if (scan_next == reading_count) scan_running = false;
    }
    pending_scan = false;
    if (pending_write) {
      WriteResult& result = write_results[writeIndex(pending_id)];
      const bool reply_changed = !result.stamp || result.requested != pending_write_value ||
        result.acknowledged != valid || (valid && result.echoed != (frame & 0xffff));
      result.stamp = now ? now : 1;
      result.requested = pending_write_value;
      result.echoed = frame & 0xffff;
      result.acknowledged = valid;
#ifdef ESP32
      if (pending_id == 1)
        retained.supply(pending_write_value, valid ? result.echoed : 0, valid);
#endif
      const char* key = pending_id == 1 ? "supply_set.reply" :
        pending_id == 14 ? "max_modulation.reply" : "dhw_set.reply";
      if (reply_changed) {
        if (valid) emit("ack_id", pending_id);
        ModelSendSocket(url + "." + key,
                      writeText(pending_id, pending_write_value, pending_id == 14 ? " %" : " °C"));
      }
    }
    if (!valid) {
#if defined(ESP32) && defined(ENABLE_OT_STATS)
      if (pending_id == 0) stats.gap();
#endif
      ++errors;
      if (status == OpenThermResponseStatus::TIMEOUT) ++timeouts;
      if (errors == 1 || now - last_error_pub_ms >= 30000UL)
        publishErrors(now);
      if (pending_write) write_retry[writeIndex(pending_id)] = now + 60000;
      for (OTReading& r : readings) if (r.id == pending_id) r.retry = now + 60000;
      return;
    }
    exchange_stamp = now ? now : 1;
    uint16_t raw = frame & 0xffff;
    if (pending_id == 0) {
      const bool first_status = !connected();
      const uint8_t changed = slave_status ^ uint8_t(raw);
      if (first_status)
        for (OTReading& r : readings) if (r.id == 5) r.stamp = 0;
      status_stamp = now ? now : 1;
      slave_status = raw & 0xff;
#if defined(ESP32) && defined(ENABLE_OT_STATS)
      stats.status(now, slave_status);
#endif
      if (slave_status & (2 | 8)) activity_stamp = status_stamp;
#ifdef ESP32
      retained.heating(status_request, slave_status);
#endif
      if (first_status || (changed & 0xff)) emit("status", raw & 0xff);
      if (first_status || (changed & 1)) emit("fault", raw & 1 ? 1 : 0);
      if (first_status || (changed & 2)) emit("ch_active", raw & 2 ? 1 : 0);
      if (first_status || (changed & 4)) emit("dhw_active", raw & 4 ? 1 : 0);
      if (first_status || (changed & 8)) emit("flame", raw & 8 ? 1 : 0);
    }
    if (pending_write) return;
#if defined(ESP32) && defined(ENABLE_OT_STATS)
    if (pending_id == 17 && stats.fresh(now)) stats.modulation(raw);
#endif
    if (pending_id == 48 && (!dhw_bounds_received || dhw_bounds != raw)) {
      dhw_bounds = raw;
      dhw_bounds_received = true;
      emit("dhw_min", dhwBound(false));
      emit("dhw_max", dhwBound(true));
    }
    for (OTReading& r : readings) if (r.id == pending_id) {
      const bool changed = !r.stamp || r.raw != raw;
      r.raw = raw; r.stamp = now ? now : 1; r.retry = 0;
      if (changed) {
        emit(r.key, decode(r));
        if (r.id == 15) { emit("capacity_kw", raw >> 8); emit("min_modulation", raw & 0xff); }
        if (r.id == 5) { emit("fault_flags", raw >> 8); emit("oem_fault", raw & 0xff); }
      }
      if (changed || now - r.last_pub_ms >= 30000UL) {
        r.last_pub_ms = now;
        ModelSendSocket(url + "." + r.key + ".updated_ms", String(r.stamp));
      }
    }
  }
};

static OpenThermModel* openThermModel = nullptr;

void writeOpenThermTelemetry(JsonObject item) {
  if (openThermModel) openThermModel->writeTelemetry(item);
}

void OpenThermModel_init() {
  openThermModel = new OpenThermModel();
  addModel(openThermModel);
}

#endif
