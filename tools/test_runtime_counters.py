"""Run the firmware counters on the host with a mock socket and clock."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

base = Path(__file__).resolve().parents[1] / 'src/base'


def section(file, start, end):
    text = (base / file).read_text()
    return text[text.index(start):text.index(end, text.index(start))]


source = r'''
#include <cassert>
#include <cstring>
#include <cstdint>
#include <string>
#include <utility>
#include <deque>
#define ESP32
#define TWO_CORE
#define SYSTEM_STATUS
using byte = uint8_t;
struct String : std::string {
  using std::string::string;
  bool concat(char c) { push_back(c); return true; }
  bool concat(const String &s) { append(s); return true; }
  bool concat(const char *s, size_t n) { append(s, n); return true; }
  void setCharAt(size_t i, char c) { at(i) = c; }
  void toCharArray(char *out, size_t size) const { strncpy(out, c_str(), size); }
};
struct PublicationLock {};
static int sent;
void wdtFeed() {}
void pub_value(String, byte, String) { ++sent; }
static uint32_t now;
uint32_t micros() { return now; }
using configMESSAGE_BUFFER_LENGTH_TYPE = uint32_t;
using portMUX_TYPE = bool;
#define portMUX_INITIALIZER_UNLOCKED false
void portENTER_CRITICAL(bool *lock) { assert(!*lock); *lock = true; }
void portEXIT_CRITICAL(bool *lock) { assert(*lock); *lock = false; }
struct StaticMessageBuffer_t {
  std::deque<std::string> items;
  size_t available;
};
using MessageBufferHandle_t = StaticMessageBuffer_t *;
MessageBufferHandle_t xMessageBufferCreateStatic(size_t n, uint8_t *, MessageBufferHandle_t q) {
  q->available = n - 1;
  return q;
}
size_t xMessageBufferSend(MessageBufferHandle_t q, const char *data, size_t n, int wait) {
  assert(!wait);
  if (q->available < n + 4) return 0;
  q->items.emplace_back(data, n);
  q->available -= n + 4;
  return n;
}
bool xMessageBufferIsEmpty(MessageBufferHandle_t q) { return q->items.empty(); }
size_t xMessageBufferSpacesAvailable(MessageBufferHandle_t q) { return q->available; }
size_t xMessageBufferReceive(MessageBufferHandle_t q, char *data, size_t n, int wait) {
  assert(!wait);
  if (q->items.empty() || q->items.front().size() > n) return 0;
  size_t length = q->items.front().size();
  memcpy(data, q->items.front().data(), length);
  q->items.pop_front();
  q->available += length + 4;
  return length;
}
constexpr size_t WEBSOCKETS_MAX_HEADER_SIZE = 14;
struct {
  bool ready = true, success = true;
  std::string last;
  bool broadcastReady() { return ready; }
  bool sendQueuedBroadcast(char *frame, size_t length, uint8_t, uint8_t) {
    last.assign(frame + WEBSOCKETS_MAX_HEADER_SIZE, length);
    memset(frame, 0, length);
    return success;
  }
} webSocket;
#include "local_route.h"
#if defined(ESP32) && defined(TWO_CORE)
''' + section('local_tasks.h', '#ifdef SYSTEM_STATUS\nstatic uint32_t socketQueueFull;', 'void ModelSetLocalStart(') + section(
    'local_tasks.h', '#define SOCKET_VALUE_CACHE_MAX', 'bool initialSocketCodeSeen(') + section(
    'web_server.h', 'static uint32_t httpLastUs', '#endif') + section(
    'base_module.h', '#define PUB_VALUE_T_MAX', '#ifdef MQTT_CLIENT\nvoid mqttRefreshTopics(') + r'''
static uint32_t mqttAttempts;
struct {String mqtt_user, mqtt_pass; bool mqtt_enabled = true;} config;
struct {
  int calls = 0;
  int published = 0;
  bool success = true, lastRetained = false;
  bool publish(const String &, const String &, bool retained, int qos) {
    assert(!qos);
    ++published;
    lastRetained = retained;
    return success;
  }
  void connect(const char*, const char* = nullptr, const char* = nullptr) { ++calls; }
} mqtt;
bool mqtt_connect = false, start_init = false;
uint32_t millis() { return now; }
void updateMQTT(String, String) {}
''' + section('mqtt_client.h', 'struct MqttStats {', 'void updateMQTT(') + section(
    'mqtt_client.h', 'void mqtt_pub(', 'static MqttTopicSet *mqttPendingTopics') + r'''
const char *StringToChar(const String &s) { return s.c_str(); }
void connectBroker() {
  const char *n = "test";
''' + section('mqtt_client.h', '#ifdef ESP32\n  __atomic_add_fetch(&mqttAttempts', '  mqtt_connect = mqtt.connected();') + r'''
}
int main() {
  connectBroker();
  config.mqtt_user = "u";
  connectBroker();
  config.mqtt_pass = "p";
  connectBroker();
  assert(mqttAttempts == 3 && mqtt.calls == 3);
  String topic = "topic", payload = "abc";
  mqtt_pub(topic, payload);
  assert(!mqtt.published && !mqttStats.errors);
  mqtt_connect = true;
  config.mqtt_enabled = false;
  mqtt_pub(topic, payload);
  mqtt_pub_retained(topic, payload);
  messageReceived(topic, payload);
  assert(!mqtt.published && !mqttStats.received);
  config.mqtt_enabled = true;
  mqtt_pub(topic, payload);
  assert(!mqtt.lastRetained);
  now = 999;
  mqtt_pub_retained(topic, payload);
  assert(mqtt.lastRetained);
  now = 1000;
  mqtt_pub(topic, payload);
  mqtt.success = false;
  mqtt_pub(topic, payload);
  messageReceived(topic, payload);
  assert(mqtt.published == 4 && mqttStats.sent == 3 && mqttStats.peak == 2);
  mqttStats.connections = 3;
  String info = "{", status = "{\"mqtt_attempts\":3}";
  appendMqttStats(info);
  appendMqttStats(status, true);
#ifdef OPENTHERM_HA
  assert(info == "{\"mqtt_stats\":[3,1,9,3,1,2,2,0],");
  assert(status == "{\"mqtt_attempts\":3,\"mqtt_stats\":[3,1,9,3,1,2,2,0]}");
#else
  assert(info == "{\"mqtt_stats\":[3,1,9,3,1,2,2],");
  assert(status == "{\"mqtt_attempts\":3,\"mqtt_stats\":[3,1,9,3,1,2,2]}");
#endif
  mqttStats.sentBytes = UINT32_MAX - 2;
  mqtt.success = true;
  mqtt_pub(topic, payload);
  assert(!mqttStats.sentBytes);
  now = UINT32_MAX - 9;
  { HttpRouteTimer timer; now = 5; }
  { HttpRouteTimer timer; now = 7; }
  assert(httpLastUs == 2 && httpPeakUs == 15 && httpRequests == 2);
  assert(sizeof(socketQueueStorage) == 8241);
  assert(queuedSocketMessages() == 0);
  for (int i = 0; i < 19; ++i) queueSocketBroadcast("v");
  assert(queuedSocketMessages() == 19);
  assert(!socketQueueFull && socketQueue->items.size() == 19);
  while (!xMessageBufferIsEmpty(socketQueue)) loopSocketBroadcast();
  assert(queuedSocketMessages() == 0);
  for (uint32_t i = 0; i <= UINT16_MAX; ++i) {
    queueSocketBroadcast("v");
    assert(queuedSocketMessages() == 1);
    loopSocketBroadcast();
    assert(queuedSocketMessages() == 0);
  }
  queueSocketBroadcast("");
  queueSocketBroadcast(String(512, 'v'));
  assert(!socketQueueFull && xMessageBufferIsEmpty(socketQueue));
  ModelSendSocket("a", "old");
  loopSocketBroadcast();
  for (int i = 0; i < 16; ++i) queueSocketBroadcast(String(511, 'a' + i));
  assert(!socketQueueFull && !socketQueue->available);
  ModelSendSocket("b", "new");
  ModelSendSocket("a", "changed");
  assert(socketQueueFull == 2 && socket_value_cache_count == 1);
  webSocket.ready = false;
  loopSocketBroadcast();
  assert(!socketQueue->available);
  webSocket.ready = true;
  webSocket.success = false;
  for (int i = 0; i < 4; ++i) {
    loopSocketBroadcast();
    assert(webSocket.last == String(511, 'a') && socketQueue->available == 515);
    assert(queuedSocketMessages() == 15);
  }
  webSocket.success = true;
  for (int i = 0; i < 2; ++i) {
    ModelSendSocket("b", "new");
    ModelSendSocket("a", "changed");
  }
  for (int i = 1; i < 16; ++i) {
    loopSocketBroadcast();
    assert(webSocket.last == String(511, 'a' + i));
  }
  loopSocketBroadcast();
  assert(webSocket.last == "b#new");
  loopSocketBroadcast();
  assert(webSocket.last == "a#changed" && xMessageBufferIsEmpty(socketQueue));
  ModelSendSocket("a", "changed", true);
  assert(socketQueue->items.size() == 1 && !socketWriter);
  loopSocketBroadcast();
  for (int i = 0; i < 12; ++i) queueSocketBroadcast(String(511, 'x'));
  assert(socketQueue->available == 4 * socketMessageBytes);
  assert(trySendSocket("ot", "1", false, 4));
  assert(!trySendSocket("ot", "2", false, 4));
  assert(socketQueueFull == 2 && !socketWriter);
  loopSocketBroadcast();
  assert(trySendSocket("ot", "2", false, 4));
  assert(socketQueue->items.back() == "ot#2");
  for (int i = 0; i < PUB_VALUE_T_MAX; ++i) pub_value_t("a", i, "v");
  pub_value_t("a", 1, "update");
  assert(!publicationQueueFull && !sent);
  pub_value_t("b", 0, "v");
  assert(publicationQueueFull == 1 && sent == PUB_VALUE_T_MAX);
  pub_value_t_send();
  assert(sent == PUB_VALUE_T_MAX + 1);
}
'''
with TemporaryDirectory() as tmp:
    program = Path(tmp) / 'counters'
    for flags in ([], ['-DOPENTHERM_HA']):
        run(['g++', '-std=c++11', '-I', base, *flags, '-x', 'c++', '-', '-o', program], input=source, text=True, check=True)
        run([program], check=True)
print('HTTP timing, rollover, WebSocket overflow, publication flush and MQTT counters passed')
