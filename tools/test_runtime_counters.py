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
#define ESP32
#define TWO_CORE
#define SYSTEM_STATUS
using byte = uint8_t;
struct String : std::string {
  using std::string::string;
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
struct SocketBroadcast {char text[512];};
static int socketQueue, socketQueueFull;
bool xQueueSend(int, SocketBroadcast*, int) {return socketQueue++ < 16;}
''' + section('local_tasks.h', 'void queueSocketBroadcast(', 'void loopSocketBroadcast(') + section(
    'web_server.h', 'static uint32_t httpLastUs', '#endif') + section(
    'base_module.h', '#define PUB_VALUE_T_MAX', 'void subscribe_value(') + r'''
static uint32_t mqttAttempts;
struct {String mqtt_user, mqtt_pass;} config;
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
    'mqtt_client.h', 'void mqtt_pub(', 'void mqtt_subscribe(') + r'''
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
  for (int i = 0; i < 16; ++i) queueSocketBroadcast("v");
  assert(!socketQueueFull);
  queueSocketBroadcast("");
  queueSocketBroadcast(String(512, 'v'));
  assert(!socketQueueFull);
  queueSocketBroadcast("v");
  assert(socketQueueFull == 1);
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
        run(['g++', '-std=c++11', *flags, '-x', 'c++', '-', '-o', program], input=source, text=True, check=True)
        run([program], check=True)
print('HTTP timing, rollover, WebSocket overflow, publication flush and MQTT counters passed')
