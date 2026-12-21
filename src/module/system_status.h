#ifndef SYSTEM_STATUS_H
#define SYSTEM_STATUS_H

#include <ArduinoJson.h>
#include "system_metrics.h"
#include "storage_status.h"
#ifdef ESP32
#include <esp_system.h>
#include <esp_chip_info.h>
#include <esp_efuse.h>
#endif

class SystemStatusModel : public BaseModule {
public:
  SystemStatusModel() {
    name = "status";
    url = "status";
#ifdef ESP32
    chip_model = ESP.getChipModel();
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    chip_revision = chip_info.revision;
    chip_cores = ESP.getChipCores();
    uint64_t mac = ESP.getEfuseMac();
    char mac_text[17];
    snprintf(mac_text, sizeof(mac_text), "%llX", (unsigned long long)mac);
    efuse_mac = mac_text;
#endif
  }

  boolean sensor() override {
#ifdef ESP32
    sensor_test(30);
    chip_temperature = temperatureRead();
    ModelSetLocalStart(url + ".chip_temperature", chip_temperature);
#ifdef MQTT_CLIENT
    const String mqtt_base = "mmy_home/status/" + config.my_ip + "/";
    pub_value(mqtt_base + "chip_temperature", chip_temperature);
    pub_value(mqtt_base + "uptime", (unsigned int)(millis() / 1000UL));
#endif
#endif
    return true;
  }

  bool config_http(String url_) override {
    if (url_ != "/" + url)
      return false;
    DynamicJsonDocument reply(2048);
    reply["network"] = networkManager_connected ? "connected" : "offline";
#ifdef ESP32
#ifdef ETH_PHY_TYPE
    reply["ethernet_link"] = ETH.linkUp() ? "UP" : "DOWN";
#endif
#endif
#ifdef MQTT_CLIENT
    reply["mqtt"] = mqtt_connect ? "connected" : "offline";
#else
    reply["mqtt"] = "disabled";
#endif
    reply["uptime"] = String(millis() / 1000UL) + " s";
    reply["heap"] = String(ESP.getFreeHeap());
    addDuration(reply, "loop_processing_us", processing_us);
    addDuration(reply, "loop_main_us", main_us);
#ifdef ESP32
    reply["reset_reason"] = String((int)esp_reset_reason());
    reply["chip_temperature"] = String(chip_temperature, 1);
    reply["chip_model"] = chip_model;
    reply["chip_revision"] = chip_revision;
    reply["chip_cores"] = chip_cores;
    reply["efuse_mac"] = efuse_mac;
    reply["brownout_reset"] = esp_reset_reason() == ESP_RST_BROWNOUT ? "yes" : "no";
    const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    reply["internal_heap_total"] = heap_caps_get_total_size(caps);
    reply["internal_heap_free"] = heap_caps_get_free_size(caps);
    reply["internal_heap_min"] = heap_caps_get_minimum_free_size(caps);
    reply["internal_heap_largest"] = heap_caps_get_largest_free_block(caps);
    if (ESP.getPsramSize()) {
      reply["psram_total"] = ESP.getPsramSize();
      reply["psram_free"] = ESP.getFreePsram();
      reply["psram_min"] = ESP.getMinFreePsram();
      reply["psram_largest"] = ESP.getMaxAllocPsram();
    }
    JsonArray cpu = reply.createNestedArray("cpu_percent");
    for (int core = 0; core < portNUM_PROCESSORS; core++) {
#ifdef SYSTEM_CPU_STATS
      if (system_cpu[core].percent >= 0) {
        cpu.add(system_cpu[core].percent);
        continue;
      }
#endif
      cpu.add(nullptr);
    }
#else
    reply["reset_reason"] = ESP.getResetReason();
#endif
    addStorageStatus(reply);
    String out;
    size_t length = measureJson(reply);
    if (reply.containsKey("storage") && !out.reserve(length + 1)) {
      reply.remove("storage");
      length = measureJson(reply);
    }
    if (!reply.capacity() || reply.overflowed() || !out.reserve(length + 1) ||
        serializeJson(reply, out) != length) {
      server.send(503, "application/json", "{\"error\":\"low_memory\"}");
      return true;
    }
    server.send(200, "application/json", out);
    return true;
  }

  void val(JsonDocument &root) override {
    JsonObject data = root.createNestedObject();
    data["href"] = "/#" + url;
    data["title"] = name;
    JsonArray values = data.createNestedArray("data");

    add(values, "network", "Network", networkManager_connected ? "connected" : "offline");
#ifdef ESP32
#ifdef ETH_PHY_TYPE
    add(values, "ethernet_link", "Ethernet link", ETH.linkUp() ? "UP" : "DOWN");
#endif
#endif
#ifdef MQTT_CLIENT
    add(values, "mqtt", "MQTT", mqtt_connect ? "connected" : "offline");
#else
    add(values, "mqtt", "MQTT", "disabled");
#endif
    add(values, "uptime", "Uptime", String(millis() / 1000UL));
    add(values, "heap", "Free heap", String(ESP.getFreeHeap()));
#ifdef ESP32
    add(values, "last_reset", "Last reset", String((int)esp_reset_reason()));
#else
    add(values, "last_reset", "Last reset", ESP.getResetReason());
#endif
    add(values, "online", "Online", networkManager_connected ? "1" : "0");
    add(values, "config_ok", "Config ok", "1");
    add(values, "status", "Status", networkManager_connected ? "online" : "offline");
    add(values, "error", "Error", networkManager_connected ? "" : "network offline");
    add(values, "error_code", "Error code", networkManager_connected ? "ok" : "network_offline");
    add(values, "error_level", "Error level", networkManager_connected ? "0" : "1");
#ifdef ESP32
    add(values, "chip_temperature", "Chip temperature, °C", String(chip_temperature, 1));
    add(values, "brownout_reset", "Last brownout", esp_reset_reason() == ESP_RST_BROWNOUT ? "yes" : "no");
    add(values, "efuse_mac", "eFuse MAC", efuse_mac);
#endif
  }

private:
  void addDuration(JsonDocument &reply, const char *key, const uint32_t &duration) {
    const uint32_t value = __atomic_load_n(&duration, __ATOMIC_RELAXED);
    if (value != UINT32_MAX)
      reply[key] = value;
  }

  void add(JsonArray &values, const String &code, const String &title,
           const String &value) {
    JsonObject item = values.createNestedObject();
    item["code"] = url + "." + code;
    item["local"] = "l" + url + "." + code;
    item["type"] = "in.text";
    item["title"] = title;
    item["val"] = value;
  }

#ifdef ESP32
  unsigned long prev_period = 0;
  float chip_temperature = 0;
  int chip_revision = 0;
  int chip_cores = 0;
  String chip_model;
  String efuse_mac;
#endif
};

void SYSTEM_STATUS_Model_init() {
  addModel(new SystemStatusModel());
}

#endif
