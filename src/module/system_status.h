#ifndef SYSTEM_STATUS_H
#define SYSTEM_STATUS_H

#include <ArduinoJson.h>
#include "system_metrics.h"
#include "storage_status.h"
#ifdef ESP32
#include <esp_system.h>
#include <esp_chip_info.h>
#include <esp_efuse.h>
#include <esp_ota_ops.h>
#include <esp_image_format.h>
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
    // Размер работающего образа не меняется до перезагрузки. Читаем метаданные один раз.
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running) {
      const esp_partition_pos_t pos = {running->address, running->size};
      esp_image_metadata_t image = {};
      if (esp_image_get_metadata(&pos, &image) == ESP_OK && image.image_len <= running->size)
        sketch_size_bytes = image.image_len;
    }
#endif
  }

#ifdef ESP32
  boolean sensor() override {
    sensor_test(30);
    chip_temperature = temperatureRead();
    ModelSetLocalStart(url + ".chip_temperature", chip_temperature);
#ifdef MQTT_CLIENT
    const String mqtt_base = "mmy_home/status/" + config.my_ip + "/";
    pub_value(mqtt_base + "chip_temperature", chip_temperature);
    pub_value(mqtt_base + "uptime", (unsigned int)(millis() / 1000UL));
#endif
    return true;
  }
#endif

#ifdef ESP8266
  void loopSecond() override {
    const uint32_t now = millis();
    if (now - heapSampleMs < 1000) return;
    heapSampleMs = now;
    sampleHeap(ESP.getFreeHeap());
  }
#endif

#ifdef SYSTEM_MODULE_TIMING
  void loop() override {
    if (moduleTimings) timingTick(millis());
  }
#endif

  bool config_http(String url_) override {
#ifdef SYSTEM_MODULE_TIMING
    if (url_ == "/module_timing") {
      timingReply();
      return true;
    }
#endif
    if (url_ != "/" + url)
      return false;
#ifdef ESP8266
    if (server.method() != HTTP_POST) return false;
    uint32_t freeHeap;
    uint16_t largestBlock;
    ESP.getHeapStats(&freeHeap, &largestBlock);
    sampleHeap(freeHeap);
    const uint32_t stackMin = ESP.getFreeContStack();
    DynamicJsonDocument reply(1536);
#else
    DynamicJsonDocument reply(2048);
#endif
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
#ifdef ESP8266
    reply["uptime"] = String((uint32_t)(micros64() / 1000000ULL)) + " s";
    reply["heap"] = String(freeHeap);
#else
    reply["uptime"] = String(millis() / 1000UL) + " s";
    reply["heap"] = String(ESP.getFreeHeap());
#endif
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
    reply["chip_model"] = "ESP8266";
    reply["chip_cores"] = 1;
    reply["internal_heap_free"] = freeHeap;
    reply["internal_heap_min"] = heapMin;
    reply["internal_heap_min_sampled"] = true;
    reply["internal_heap_largest"] = largestBlock;
    reply["loop_stack_min"] = stackMin;
#endif
#ifdef SYSTEM_MODULE_TIMING
    reply["module_timing"] = true;
#endif
#ifndef ESP8266
    addStorageStatus(reply);
#endif
    // Сначала резервируем место для штатной диагностики.
    if (reply.capacity() - reply.memoryUsage() >= JSON_OBJECT_SIZE(9) + 2 * JSON_ARRAY_SIZE(4)) {
      addWindow(reply, "processing_60s", processingWindow);
      addWindow(reply, "main_60s", mainWindow);
      reply["publication_queue_full"] = __atomic_load_n(&publicationQueueFull, __ATOMIC_RELAXED);
      reply["publication_address_errors"] = __atomic_load_n(&publicationAddressErrors, __ATOMIC_RELAXED);
      reply["http_requests"] = httpRequests;
      reply["http_last_us"] = httpLastUs;
      reply["http_peak_us"] = httpPeakUs;
#ifdef MQTT_CLIENT
      reply["mqtt_attempts"] = __atomic_load_n(&mqttAttempts, __ATOMIC_RELAXED);
#endif
#if defined(ESP32) && defined(TWO_CORE)
      reply["socket_queue_full"] = __atomic_load_n(&socketQueueFull, __ATOMIC_RELAXED);
#endif
    }
#ifdef ESP8266
    addStorageStatus(reply);
    // These optional fields must not displace the storage or error counters.
    if (reply.capacity() - reply.memoryUsage() >= JSON_OBJECT_SIZE(6)) {
      reply["cpu_freq_mhz"] = ESP.getCpuFreqMHz();
      const uint32_t sketch = ESP.getSketchSize();
      if (sketch) {
        reply["sketch_size_bytes"] = sketch;
        reply["sketch_free_bytes"] = ESP.getFreeSketchSpace();
      }
      static const uint32_t flashSize = ESP.getFlashChipRealSize();
      if (flashSize) reply["flash_size_bytes"] = flashSize;
      if (WiFi.status() == WL_CONNECTED) reply["rssi_dbm"] = WiFi.RSSI();
      reply["web_socket_clients"] = webSocket.connectedClients(false);
    }
    if (appBusy.percent >= 0 && reply.capacity() - reply.memoryUsage() >= JSON_OBJECT_SIZE(1))
      reply["app_busy_percent"] = appBusy.percent;
#else
    // Hardware fields are optional. Keep the existing counters and storage first.
    if (reply.capacity() - reply.memoryUsage() >= JSON_OBJECT_SIZE(8)) {
      const uint32_t cpu = ESP.getCpuFreqMHz();
      if (cpu) reply["cpu_freq_mhz"] = cpu;
      const uint32_t flash = ESP.getFlashChipSize();
      if (flash) reply["flash_size_bytes"] = flash;
      if (sketch_size_bytes) reply["sketch_size_bytes"] = sketch_size_bytes;
      const esp_partition_t *running = esp_ota_get_running_partition();
      if (running && running->size) {
        reply["ota_running_size_bytes"] = running->size;
        reply["ota_running_label"] = (const char *)running->label;
        const esp_partition_t *next = esp_ota_get_next_update_partition(running);
        if (next && next->address != running->address && next->size && !next->readonly) {
          reply["ota_next_size_bytes"] = next->size;
          reply["ota_next_label"] = (const char *)next->label;
          reply["sketch_free_bytes"] = next->size;
        }
      }
    }
#endif
    if (reply.capacity() - reply.memoryUsage() >= JSON_OBJECT_SIZE(1)) {
      const char *sdk = ESP.getSdkVersion();
      if (sdk && sdk[0]) reply["sdk_version"] = sdk;
    }
#if defined(ESP8266) && !defined(ETHERNET_ONLY)
    if (WiFi.status() == WL_CONNECTED &&
        reply.capacity() - reply.memoryUsage() >= JSON_OBJECT_SIZE(4) + 24) {
      const char *phy = nullptr;
      const int channel = WiFi.channel();
      if (channel > 0) reply["wifi_channel"] = channel;
      switch (WiFi.getPhyMode()) {
        case WIFI_PHY_MODE_11B: phy = "802.11b"; break;
        case WIFI_PHY_MODE_11G: phy = "802.11g"; break;
        case WIFI_PHY_MODE_11N: phy = "802.11n"; break;
        default: break;
      }
      if (phy) reply["wifi_phy_source"] = "configured";
      if (phy) reply["wifi_phy_mode"] = phy;
    }
#endif
    String out;
    size_t length = measureJson(reply);
    if (!out.reserve(length + 1)) {
#ifdef ESP8266
      reply.remove("app_busy_percent");
      reply.remove("rssi_dbm");
      reply.remove("web_socket_clients");
#else
      reply.remove("ota_running_size_bytes");
      reply.remove("ota_running_label");
      reply.remove("ota_next_size_bytes");
      reply.remove("ota_next_label");
#endif
      reply.remove("cpu_freq_mhz");
      reply.remove("sketch_size_bytes");
      reply.remove("sketch_free_bytes");
      reply.remove("flash_size_bytes");
      reply.remove("sdk_version");
#ifdef ESP8266
      reply.remove("wifi_channel");
      reply.remove("wifi_phy_mode");
      reply.remove("wifi_phy_source");
#endif
      length = measureJson(reply);
    }
    if (reply.containsKey("storage") && !out.reserve(length + 1)) {
      reply.remove("storage");
      length = measureJson(reply);
    }
    if (!reply.capacity() || reply.overflowed() || !out.reserve(length + 1) ||
        serializeJson(reply, out) != length) {
      server.send(503, "application/json", "{\"error\":\"low_memory\"}");
      return true;
    }
#if defined(ESP32) && defined(ENABLE_BOOT_STAGE)
    // Меняем закрывающую скобку только после успешного расширения строки.
    char field[sizeof("\"boot_stage\":15}")];
    const int size = snprintf(field, sizeof(field), "\"boot_stage\":%u}", (unsigned)previousBootStage);
    if (size > 0 && (size_t)size < sizeof(field) && out.concat(field, size))
      out.setCharAt(length - 1, ',');
#endif
#ifdef MQTT_CLIENT
    appendMqttStats(out, true);
#endif
    server.send(200, "application/json", out);
    return true;
  }

#ifdef ESP32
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
#endif

private:
#ifdef ESP8266
  uint32_t heapSampleMs = 0;
  uint32_t heapMin = UINT32_MAX;

  void sampleHeap(uint32_t bytes) {
    if (bytes < heapMin) heapMin = bytes;
  }
#endif
#ifdef SYSTEM_MODULE_TIMING
  void timingReply() {
    if (server.method() != HTTP_POST) {
      server.send(405, "application/json", "{}");
      return;
    }
    const uint32_t now = millis();
    timingTick(now);
    const String action = server.arg("action");
    bool running = __atomic_load_n(&timingActive, __ATOMIC_RELAXED);
#ifdef ESP8266
    if (timingLowMemory && (!action.length() || action == "stop")) {
      timingLowMemory = false;
      server.send(503, "application/json", "{}");
      return;
    }
#endif
    if ((running && (action == "start" || action == "clear")) || (!running && action == "stop")) {
      server.send(409, "application/json", "{}");
      return;
    }
    if (action == "start") {
#ifdef ESP8266
      if (!timingStart(_firstModel, now)) {
#else
      if (ESP.getFreeHeap() < 16384 || !timingStart(_firstModel, now)) {
#endif
        server.send(503, "application/json", "{}");
        return;
      }
      running = true;
    } else if (action == "stop") {
      timingStop(now);
      running = false;
    } else if (action == "clear") {
      timingClear();
    } else if (action.length()) {
      server.send(400, "application/json", "{}");
      return;
    }
#ifdef ESP8266
    static const uint8_t kMaxRows = 8;
#else
    static const uint8_t kMaxRows = 40;
#endif
    const size_t capacity = JSON_OBJECT_SIZE(6) + JSON_ARRAY_SIZE(kMaxRows) + kMaxRows * (JSON_OBJECT_SIZE(5) + 64);
#ifdef ESP8266
    const size_t replyCapacity = running || !moduleTimings ? 256 : capacity;
    if (ESP.getFreeHeap() < 10240 + replyCapacity || ESP.getMaxFreeBlockSize() < replyCapacity) {
      server.send(503, "application/json", "{}");
      return;
    }
    DynamicJsonDocument reply(replyCapacity);
#else
    DynamicJsonDocument reply(running || !moduleTimings ? 256 : capacity);
#endif
    reply["state"] = running ? "running" : moduleTimings ? "done" : "idle";
    reply["remaining_ms"] = running ? 30000 - (now - timingStarted) : 0;
    if (!running && moduleTimings)
      reply["window_ms"] = timingFinished - timingStarted;
    JsonArray rows = reply.createNestedArray("rows");
    if (!running && moduleTimings) {
      static const char *names[] = {"loop", "loopFast", "loopSecond", "sensor", "render"};
      // timingCount ограничен 32, хуков 5 — итого до 160 слотов, 1 байт каждый.
      uint8_t order[32 * HookCount];
      uint8_t used = 0;
      uint32_t totalUs = 0;
      for (uint8_t i = 0; i < timingCount * HookCount; ++i) {
        const auto &sample = moduleTimings[i / HookCount].samples[i % HookCount];
        if (!sample.count) continue;
        totalUs += sample.total;
        uint8_t pos = used;
        while (pos) {
          uint8_t prev = order[pos - 1];
          if (moduleTimings[prev / HookCount].samples[prev % HookCount].peak >= sample.peak) break;
          order[pos] = prev;
          --pos;
        }
        order[pos] = i;
        ++used;
      }
      reply["total_us"] = totalUs;
      reply["total_count"] = used;
      const uint8_t cap = used > kMaxRows ? kMaxRows : used;
      for (uint8_t i = 0; i < cap; ++i) {
        const auto &item = moduleTimings[order[i] / HookCount];
        uint8_t hook = order[i] % HookCount;
        const auto &sample = item.samples[hook];
        JsonObject row = rows.createNestedObject();
        row["module"] = item.model->get_url() + " #" + String(order[i] / HookCount + 1);
        row["hook"] = names[hook];
        row["count"] = sample.count;
        row["avg_us"] = sample.total / sample.count;
        row["max_us"] = sample.peak;
      }
    }
    String out;
    const size_t length = measureJson(reply);
#ifdef ESP8266
    if (ESP.getFreeHeap() < 10240 + length + 1 || ESP.getMaxFreeBlockSize() < length + 1) {
      server.send(503, "application/json", "{}");
      return;
    }
#endif
    if (!reply.capacity() || reply.overflowed() || !out.reserve(length + 1) ||
        serializeJson(reply, out) != length) {
      server.send(503, "application/json", "{}");
      return;
    }
    server.send(200, "application/json", out);
  }
#endif
  void addWindow(JsonDocument &reply, const char *key, const LoopWindow &window) {
#ifdef ARDUINO_ARCH_ESP32
    portENTER_CRITICAL(&loopWindowLock);
#endif
    const uint32_t peak = window.maximum, average = window.average;
    const uint32_t slow = window.over50, stalled = window.over250;
#ifdef ARDUINO_ARCH_ESP32
    portEXIT_CRITICAL(&loopWindowLock);
#endif
    if (peak == UINT32_MAX) return;
    JsonArray row = reply.createNestedArray(key);
    row.add(peak);
    row.add(average);
    row.add(slow);
    row.add(stalled);
  }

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
  uint32_t sketch_size_bytes = 0;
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
