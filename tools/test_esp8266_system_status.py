"""Check ESP8266 status using the production handler and storage counters.

The host substitutes the SDK, Arduino String and the HTTP server. Its ArduinoJson
slots are larger than ESP8266 slots. Estimate the target pool use from the actual
populated tree, including copied strings. This is not a hardware/heap stress test.
"""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import re

root = Path(__file__).resolve().parents[1]
source = (root / 'src/module/system_status.h').read_text()
capacity = int(re.search(r'ESP.getFreeContStack\(\);\s+DynamicJsonDocument reply\((\d+)\);', source)[1])
assert capacity == 1536
# Adapt String construction/reserve to std::string. Enlarge only the host pool;
# the instrumentation below checks the real target capacity and counter guard.
source = source.replace(f'DynamicJsonDocument reply({capacity});',
                        f'DynamicJsonDocument reply({capacity * 2});')
source = source.replace('String(', 'testString(').replace('out.reserve(length + 1)',
                                                         'testReserve(out, length + 1)')
source = source.replace('    addStorageStatus(reply);\n    // These optional',
                        '    addStorageStatus(reply);\n    testCounterBudget(reply);\n    // These optional', 1)
source = source.replace('    String out;\n', '    testBudget(reply);\n    String out;\n', 1)

fixture = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <cstring>
using String = std::string;
using boolean = bool;
#define ESP8266
#define SYSTEM_STATUS
#define HTTP_POST 1
#define HTTP_GET 2
uint64_t clockUs;
uint32_t micros() { return clockUs; }
uint64_t micros64() { return clockUs; }
uint32_t millis() { return clockUs / 1000; }
String testString(uint32_t v) { return std::to_string(v); }
bool failReserveOnce;
bool testReserve(String& s, size_t n) {
  if (failReserveOnce) { failReserveOnce = false; return false; }
  s.reserve(n); return true;
}
struct BaseModule {
  virtual void loop() {}
  virtual void loopSecond() {}
  virtual void val(JsonDocument&) {}
  virtual bool config_http(String) { return false; }
  BaseModule* next() { return nullptr; }
  String get_url() { return url; }
  String name, url;
};
void addModel(BaseModule*) {}
BaseModule *_firstModel;
uint32_t freeHeap = 15000;
uint16_t largest = 9000;
unsigned sampled, scanned, queries;
struct ESP_t {
  uint32_t getFreeHeap() { ++sampled; return freeHeap; }
  void getHeapStats(uint32_t* f, uint16_t* l) { ++scanned; *f = freeHeap; *l = largest; }
  uint32_t getMaxFreeBlockSize() { return largest; }
  uint32_t getFreeContStack() { return 768; }
  String getResetReason() { return "Software Watchdog"; }
  const char* getSdkVersion() { return "ESP8266 SDK"; }
  uint32_t getCpuFreqMHz() { return 80; }
  uint32_t getSketchSize() { return 700000; }
  uint32_t getFreeSketchSpace() { return 900000; }
  uint32_t getFlashChipRealSize() { return 4194304; }
} ESP;
enum {WL_CONNECTED=3};
enum {WIFI_PHY_MODE_11B=1, WIFI_PHY_MODE_11G=2, WIFI_PHY_MODE_11N=3};
struct WiFi_t {
  int connected = WL_CONNECTED;
  int status() { return connected; }
  int RSSI() { return -71; }
  int channel() { return 9; }
  int getPhyMode() { return WIFI_PHY_MODE_11G; }
} WiFi;
struct Socket_t {
  int connectedClients(bool ping) { assert(!ping); return 2; }
} webSocket;
struct FSInfo { uint32_t totalBytes = 1024000, usedBytes = 933888; };
struct FileFS_t { bool info(FSInfo&) { ++queries; return true; } } FileFS;
struct Server {
  int verb = HTTP_GET, status = 0;
  String data;
  int method() { return verb; }
  String arg(const char*) { return ""; }
  void send(int code, const char*, String body) { status = code; data = body; }
} server;
bool networkManager_connected = true;
uint32_t publicationQueueFull = 0, publicationAddressErrors = 2;
uint32_t httpRequests = 42, httpLastUs = 80, httpPeakUs = 200;
#ifdef MQTT_CLIENT
bool mqtt_connect = true;
uint32_t mqttAttempts = 9;
// The MQTT implementation has its own tests. Check that status calls the
// existing formatter with close=true and does not corrupt the JSON object.
void appendMqttStats(String& out, bool close) {
  assert(close);
  out.pop_back();
  out += ",\"mqtt_stats\":[1,2,3,4,5,6,7]}";
}
#endif
#include "storage_stats.h"
#include "module_timing.h"
#define SYSTEM_MODULE_TIMING

size_t slots(JsonVariantConst value) {
  size_t count = 0;
  if (value.is<JsonObjectConst>())
    for (JsonPairConst kv : value.as<JsonObjectConst>()) count += 1 + slots(kv.value());
  if (value.is<JsonArrayConst>())
    for (JsonVariantConst v : value.as<JsonArrayConst>()) count += 1 + slots(v);
  return count;
}

constexpr size_t targetSlot = 16; // ArduinoJson 6, ESP8266 32-bit ABI.
constexpr size_t targetCapacity = TARGET_CAPACITY;
size_t targetUse(const JsonDocument& doc) {
  return doc.memoryUsage() - slots(doc.as<JsonVariantConst>()) * (JSON_OBJECT_SIZE(1) - targetSlot);
}
void testCounterBudget(const JsonDocument& doc) {
  assert(doc["storage"].size() == 12);
  assert(doc.containsKey("publication_queue_full") && doc.containsKey("http_requests"));
  assert(targetUse(doc) <= targetCapacity);
}
void testBudget(const JsonDocument& doc) {
  const size_t bytes = targetUse(doc);
  assert(!doc.overflowed() && bytes <= targetCapacity);
  std::cout << "ESP8266 reply pool estimate: " << bytes << " / " << targetCapacity << " B\n";
}
#include "system_status_host.h"

int main() {
  SystemStatusModel m;
  DynamicJsonDocument values(512);
  m.val(values);
  assert(values.isNull());
  assert(!m.config_http("/status") && !scanned && !queries);
  clockUs = 999000; m.loopSecond(); assert(!sampled);
  clockUs = 1000000; m.loopSecond(); assert(sampled == 1);
  freeHeap = 12000; clockUs = 1500000; m.loopSecond(); assert(sampled == 1);
  clockUs = 2000000; m.loopSecond(); assert(sampled == 2);
  freeHeap = 13500; largest = 10000;
  processing_us = 350; main_us = 700;
  processingWindow.maximum = 123456; mainWindow.maximum = 1000;
  {
    StorageWrite write(StorageOther);
    write.bytes(12, 12); write.success(); write.renameAttempt();
  }
  server.verb = HTTP_POST;
  assert(!m.config_http("/info") && !scanned);
  assert(m.config_http("/status") && server.status == 200 && scanned == 1 && queries == 1);
  DynamicJsonDocument doc(4096);
  assert(!deserializeJson(doc, server.data));
  assert(doc["chip_cores"] == 1 && doc["chip_model"] == "ESP8266");
  assert(doc["heap"] == "13500" && doc["internal_heap_free"] == 13500);
  assert(doc["internal_heap_min"] == 12000 && doc["internal_heap_min_sampled"] == true);
  assert(doc["internal_heap_largest"] == largest && doc["loop_stack_min"] == 768);
  assert(doc["reset_reason"] == "Software Watchdog" && doc["uptime"] == "2 s");
  assert(doc["network"] == "connected" && doc["loop_processing_us"] == 350 && doc["loop_main_us"] == 700);
  assert(doc["http_requests"] == 42 && doc["http_last_us"] == 80 && doc["http_peak_us"] == 200);
  assert(doc["publication_address_errors"] == 2 && doc["processing_60s"].size() == 4 && doc["main_60s"].size() == 4);
  assert(doc["storage"].size() == 12 && doc["storage"][0] == 1024000 && doc["storage"][1] == 933888);
  assert(doc["storage"][11][1] == 1 && doc["storage"][11][2] == 12);
  assert(doc["module_timing"] == true && doc["cpu_freq_mhz"] == 80);
  assert(doc["sdk_version"] == "ESP8266 SDK");
  assert(doc["sketch_size_bytes"] == 700000 && doc["sketch_free_bytes"] == 900000);
  assert(doc["flash_size_bytes"] == 4194304 && doc["rssi_dbm"] == -71 && doc["web_socket_clients"] == 2);
  assert(doc["wifi_channel"] == 9 && doc["wifi_phy_mode"] == "802.11g");
  assert(doc["wifi_phy_source"] == "configured" && !doc.containsKey("wifi_ap_modes"));
  assert(!doc.containsKey("app_busy_percent"));
  assert(!doc.containsKey("cpu_percent") && !doc.containsKey("internal_heap_total") && !doc.containsKey("chip_temperature"));
  assert(!doc.containsKey("ota_running_size_bytes") && !doc.containsKey("ota_next_size_bytes"));
#ifdef MQTT_CLIENT
  assert(doc["mqtt"] == "connected" && doc["mqtt_attempts"] == 9 && doc["mqtt_stats"].size() == 7);
#else
  assert(doc["mqtt"] == "disabled" && !doc.containsKey("mqtt_attempts"));
#endif
  std::cout << "POST /status response: " << server.data.length() << " B\n";
  networkManager_connected = false; freeHeap = 11000; largest = 8000;
  WiFi.connected = 0;
  appBusy.record(0, 1000000);
  appBusy.record(4000000, 5000000);
  assert(appBusy.percent == 40);
  clockUs = 3000000;
  assert(m.config_http("/status") && scanned == 2 && queries == 1);
  assert(!deserializeJson(doc, server.data));
  assert(doc["internal_heap_min"] == 11000 && doc["network"] == "offline");
  assert(doc["app_busy_percent"] == 40 && !doc.containsKey("rssi_dbm"));
  assert(!doc.containsKey("wifi_channel") && !doc.containsKey("wifi_phy_mode"));
  WiFi.connected = WL_CONNECTED;
  failReserveOnce = true;
  assert(m.config_http("/status") && server.status == 200);
  assert(!deserializeJson(doc, server.data));
  assert(doc["storage"].size() == 12 && doc["http_requests"] == 42);
  assert(!doc.containsKey("app_busy_percent") && !doc.containsKey("cpu_freq_mhz"));
  assert(!doc.containsKey("sdk_version"));
  AppBusySample wrap;
  wrap.record(UINT32_MAX - 999999, 0);
  assert(wrap.percent == -1);
  wrap.record(3000000, 4000000);
  assert(wrap.percent == 40);
  wrap.record(5000000, 65000001);
  assert(wrap.percent == -1);
  wrap.record(70000001, 70000001);
  assert(wrap.percent == 0);
  clockUs = 300000000 + 2000000;
  assert(m.config_http("/status") && queries == 2);
  clockUs = (4294967296ULL + 7500) * 1000ULL;
  assert(m.config_http("/status"));
  assert(!deserializeJson(doc, server.data) && doc["uptime"] == "4294974 s");
  SystemStatusModel first;
  assert(first.config_http("/status"));
  assert(!deserializeJson(doc, server.data) && doc["internal_heap_min"] == 11000);
  std::cout << "PASS status, GET/values unchanged, sampled min, uptime rollover, FS cache\n";
}
'''

with TemporaryDirectory() as tmp:
    folder = Path(tmp)
    (folder / 'system_status_host.h').write_text(source)
    binary = folder / 'test'
    command = ['g++', '-std=c++11', f'-DTARGET_CAPACITY={capacity}', '-I', folder,
               '-iquote', root / 'src/base', '-iquote', root / 'src/module',
               '-I', root / '.pio/libdeps/didgi_clock/ArduinoJson/src',
               '-x', 'c++', '-', '-o', binary]
    for flags in ([], ['-DMQTT_CLIENT']):
        run(command + flags, input=fixture, text=True, check=True)
        run([binary], check=True)
