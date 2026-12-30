"""Offline ESP32 hardware status contract: actual handler, stubbed SDK and HTTP.

The host uses wider ArduinoJson slots. Estimate the target's pool use from
populated JSON. No device access or PlatformIO build is performed.
"""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import re

root = Path(__file__).resolve().parents[1]
source = (root / 'src/module/system_status.h').read_text()
capacity = int(re.search(r'#else\s+DynamicJsonDocument reply\((\d+)\);', source)[1])
assert capacity == 2048
source = source.replace(f'DynamicJsonDocument reply({capacity});',
                        f'DynamicJsonDocument reply({capacity * 2});')
source = source.replace('String(', 'testString(').replace('out.reserve(length + 1)',
                                                         'testReserve(out, length + 1)')
source = source.replace('    String out;\n', '    testBudget(reply);\n    String out;\n', 1)

fixture = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <iostream>
#include <string>
using String = std::string;
using boolean = bool;
#define ESP32
#define SYSTEM_STATUS
#define sensor_test(...)
#define portNUM_PROCESSORS 2
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
uint32_t micros() { return 1000000; }
uint32_t millis() { return 1000; }
template<class T> String testString(T v) { return std::to_string(v); }
String testString(float v, int) { return std::to_string(v); }
bool failReserveOnce;
bool testReserve(String& s, size_t n) {
  if (failReserveOnce) { failReserveOnce = false; return false; }
  s.reserve(n); return true;
}
struct BaseModule {
  virtual void loop() {}
  virtual void val(JsonDocument&) {}
  virtual bool config_http(String) { return false; }
  virtual bool sensor() { return false; }
  String name, url;
};
void addModel(BaseModule*) {}
void ModelSetLocalStart(const String&, float) {}
float temperatureRead() { return 48.0; }
struct ESP_t {
  const char* sdk = "IDF-v5.5.2";
  const char* getChipModel() { return "ESP32-D0WDQ6"; }
  uint32_t getChipCores() { return 2; }
  uint64_t getEfuseMac() { return 0x123456789ULL; }
  uint32_t getFreeHeap() { return 60000; }
  uint32_t getPsramSize() { return 4194304; }
  uint32_t getFreePsram() { return 4000000; }
  uint32_t getMinFreePsram() { return 3999000; }
  uint32_t getMaxAllocPsram() { return 3999000; }
  uint32_t getCpuFreqMHz() { return 240; }
  uint32_t getFlashChipSize() { return 4194304; }
  const char* getSdkVersion() { return sdk; }
} ESP;
struct esp_chip_info_t { int revision; };
void esp_chip_info(esp_chip_info_t* p) { p->revision = 301; }
enum {ESP_RST_BROWNOUT = 9};
int esp_reset_reason() { return 1; }
uint32_t heap_caps_get_total_size(int) { return 180000; }
uint32_t heap_caps_get_free_size(int) { return 60000; }
uint32_t heap_caps_get_minimum_free_size(int) { return 50000; }
uint32_t heap_caps_get_largest_free_block(int) { return 40000; }
struct esp_partition_t {
  uint32_t address, size;
  char label[17];
  bool readonly;
};
struct esp_partition_pos_t { uint32_t offset, size; };
struct esp_image_metadata_t { uint32_t image_len; };
constexpr int ESP_OK = 0;
esp_partition_t running = {0x10000, 1310720, "ota_0", false};
esp_partition_t next = {0x150000, 1572864, "ota_1", false};
esp_partition_t activeAlias = {0x10000, 1310720, "active alias", false};
const esp_partition_t *runningPtr = &running, *nextPtr = &next;
uint32_t imageSize = 1000016;
int metadataStatus = ESP_OK, metadataCalls = 0;
const esp_partition_t* esp_ota_get_running_partition() { return runningPtr; }
const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t* start) {
  assert(start && start == runningPtr);
  return nextPtr;
}
int esp_image_get_metadata(const esp_partition_pos_t* pos, esp_image_metadata_t* image) {
  ++metadataCalls;
  assert(runningPtr && pos->offset == runningPtr->address && pos->size == runningPtr->size);
  image->image_len = imageSize;
  return metadataStatus;
}
struct Server {
  int status = 0;
  String data;
  void send(int code, const char*, const String& s) { status = code; data = s; }
} server;
bool networkManager_connected = true;
uint32_t publicationQueueFull = 0, publicationAddressErrors = 0;
uint32_t httpRequests = 17, httpLastUs = 80, httpPeakUs = 200;
#define TWO_CORE
uint32_t socketQueueFull = 0;
#ifdef MQTT_CLIENT
bool mqtt_connect = true;
uint32_t mqttAttempts = 3;
struct { String my_ip; } config;
template <typename T> void pub_value(const String&, T) {}
void appendMqttStats(String&, bool close) { assert(close); }
#endif
// Real storage_status.h reads the cached fields of the storage task.
constexpr int StorageGroups = 5;
struct StorageTotals {
  uint32_t attempts, saved, skipped, errors, shortWrites, renames;
  uint64_t bytes;
};
struct StorageWindow { uint32_t slot, saved; uint64_t bytes; };
static StorageTotals storageTotals[StorageGroups];
static StorageWindow storageHour[12];
static uint32_t storageLast;
static bool storageSaved;
static uint32_t storageInfoTotal = 1024000, storageInfoUsed = 512000, storageInfoCheckedAt = 1;
static bool storageInfoValid = true, storageInfoReady = true;
struct StorageLock {};
uint32_t storageSeconds() { return 1; }
size_t slots(JsonVariantConst value) {
  size_t count = 0;
  if (value.is<JsonObjectConst>())
    for (JsonPairConst kv : value.as<JsonObjectConst>()) count += 1 + slots(kv.value());
  if (value.is<JsonArrayConst>())
    for (JsonVariantConst v : value.as<JsonArrayConst>()) count += 1 + slots(v);
  return count;
}
void testBudget(const JsonDocument& doc) {
  constexpr size_t targetSlot = 16;
  size_t bytes = doc.memoryUsage() - slots(doc.as<JsonVariantConst>()) * (JSON_OBJECT_SIZE(1) - targetSlot);
  assert(!doc.overflowed() && bytes <= TARGET_CAPACITY);
  assert(doc["storage"].size() == 12 && doc["http_requests"] == 17);
  assert(doc.containsKey("publication_queue_full") && doc.containsKey("socket_queue_full"));
  std::cout << "ESP32 reply pool estimate: " << bytes << " / " << TARGET_CAPACITY << " B\n";
}
#include "system_status_host.h"

void query(SystemStatusModel& m, DynamicJsonDocument& doc) {
  assert(m.config_http("/status") && server.status == 200);
  assert(!deserializeJson(doc, server.data));
  assert(doc["chip_cores"] == 2 && doc["storage"].size() == 12);
  assert(doc["publication_queue_full"] == 0 && doc["publication_address_errors"] == 0);
  assert(doc["http_requests"] == 17 && doc["socket_queue_full"] == 0);
}
void absentNext(DynamicJsonDocument& doc) {
  assert(!doc.containsKey("ota_next_size_bytes") && !doc.containsKey("ota_next_label"));
  assert(!doc.containsKey("sketch_free_bytes"));
}
int main() {
  processing_us = 350; main_us = 700;
  processingWindow.maximum = 123456; mainWindow.maximum = 1000;
  SystemStatusModel m;
  assert(metadataCalls == 1);
  DynamicJsonDocument doc(4096);
  query(m, doc);
  assert(doc["sketch_size_bytes"] == 1000016);
  assert(doc["ota_running_size_bytes"] == 1310720 && doc["ota_running_label"] == "ota_0");
  assert(doc["ota_next_size_bytes"] == 1572864 && doc["ota_next_label"] == "ota_1");
  assert(doc["sketch_free_bytes"] == 1572864);
  assert(doc["sdk_version"] == "IDF-v5.5.2" && doc["cpu_freq_mhz"] == 240);
  assert(doc["flash_size_bytes"] == 4194304);
  assert(doc["cpu_percent"].size() == 2 && doc["cpu_percent"][0].isNull());
  assert(metadataCalls == 1);
  // No alternate OTA partition, same active address, or read-only partition.
  nextPtr = nullptr; query(m, doc); absentNext(doc);
  nextPtr = &activeAlias; query(m, doc); absentNext(doc);
  nextPtr = &next; next.readonly = true; query(m, doc); absentNext(doc);
  next.readonly = false; query(m, doc); assert(doc["sketch_free_bytes"] == 1572864);
  assert(metadataCalls == 1);
  // Heap failure drops optional hardware fields, not queue/base diagnostics.
  failReserveOnce = true;
  query(m, doc);
  absentNext(doc);
  assert(!doc.containsKey("ota_running_size_bytes") && !doc.containsKey("sdk_version"));
  assert(!doc.containsKey("sketch_size_bytes") && !doc.containsKey("cpu_freq_mhz"));
  // Invalid metadata leaves the size unknown, even when a slot exists.
  metadataStatus = 1; SystemStatusModel invalid; query(invalid, doc);
  assert(!doc.containsKey("sketch_size_bytes") && doc["ota_running_size_bytes"] == 1310720);
  metadataStatus = ESP_OK; imageSize = running.size + 1;
  SystemStatusModel oversized; query(oversized, doc); assert(!doc.containsKey("sketch_size_bytes"));
  runningPtr = nullptr; SystemStatusModel noRunning; query(noRunning, doc);
  assert(!doc.containsKey("ota_running_size_bytes") && !doc.containsKey("sketch_size_bytes"));
  absentNext(doc);
  ESP.sdk = nullptr; query(noRunning, doc); assert(!doc.containsKey("sdk_version"));
  std::cout << "PASS ESP32 hardware status, absent/readonly/same slot, metadata cache and budget\n";
}
'''

with TemporaryDirectory() as tmp:
    folder = Path(tmp)
    (folder / 'system_status_host.h').write_text(source)
    for header in ('esp_system.h', 'esp_chip_info.h', 'esp_efuse.h', 'esp_ota_ops.h', 'esp_image_format.h'):
        (folder / header).touch()
    binary = folder / 'test'
    command = ['g++', '-std=c++11', f'-DTARGET_CAPACITY={capacity}', '-I', folder,
               '-iquote', root / 'src/base', '-iquote', root / 'src/module',
               '-I', root / '.pio/libdeps/didgi_clock/ArduinoJson/src',
               '-x', 'c++', '-', '-o', binary]
    for flags in ([], ['-DMQTT_CLIENT']):
        run(command + flags, input=fixture, text=True, check=True)
        run([binary], check=True)
