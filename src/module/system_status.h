#ifndef SYSTEM_STATUS_H
#define SYSTEM_STATUS_H

#include <ArduinoJson.h>
#include <esp_system.h>
#include <esp_chip_info.h>
#ifdef ESP32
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
    reply["reset_reason"] = String((int)esp_reset_reason());
#ifdef ESP32
    reply["chip_temperature"] = String(chip_temperature, 1);
    reply["chip_model"] = chip_model;
    reply["chip_revision"] = chip_revision;
    reply["chip_cores"] = chip_cores;
    reply["efuse_mac"] = efuse_mac;
    reply["brownout_reset"] = esp_reset_reason() == ESP_RST_BROWNOUT ? "yes" : "no";
#endif
    String out;
    serializeJson(reply, out);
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
    add(values, "last_reset", "Last reset", String((int)esp_reset_reason()));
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
