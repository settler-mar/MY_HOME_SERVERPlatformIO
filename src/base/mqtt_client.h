#include "mqtt_topics.h"

bool mqtt_connect = false;
#if defined(ENABLE_MQTT_SESSION_GENERATION) || (defined(MY_485_CUSTOM_MODBUS) && !defined(DISABLE_MY_485_CUSTOM_MODBUS))
// Session-scoped command protocols invalidate old tokens before reconnect.
static uint32_t mqttSessionGeneration = 0;
uint32_t mqttCurrentSessionGeneration() {
  return __atomic_load_n(&mqttSessionGeneration, __ATOMIC_RELAXED);
}
#endif
static bool mqttReconnect = false;
static uint32_t mqttAttempts;
unsigned long mqtt_last_connect_attempt = 0;
unsigned long mqtt_reconnect_interval = MQTT_RECONNECT_INTERVAL_MS;
#ifndef MQTT_BUFFER_SIZE
#define MQTT_BUFFER_SIZE 128
#endif
MQTTClient mqtt(MQTT_BUFFER_SIZE);

struct MqttStats {
  uint32_t sent, received, sentBytes, receivedBytes, errors, connections, peak;
  uint32_t second, count;
#ifdef OPENTHERM_HA
  uint32_t otSkipped;
#endif
};
static MqttStats mqttStats{};
#ifdef ARDUINO_ARCH_ESP32
static portMUX_TYPE mqttStatsLock = portMUX_INITIALIZER_UNLOCKED;
struct MqttStatsGuard {
  MqttStatsGuard() { portENTER_CRITICAL(&mqttStatsLock); }
  ~MqttStatsGuard() { portEXIT_CRITICAL(&mqttStatsLock); }
};
#else
struct MqttStatsGuard {};
#endif

bool mqttPublish(const String &topic, const String &data, bool retained = false)
{
  if (!config.mqtt_enabled) return false;
  const bool ok = mqtt.publish(topic, data, retained, 0);
  const uint32_t second = millis() / 1000UL;
  MqttStatsGuard guard;
  if (!ok) {
    ++mqttStats.errors;
    return false;
  }
  ++mqttStats.sent;
  mqttStats.sentBytes += data.length();
  if (second != mqttStats.second) {
    mqttStats.second = second;
    mqttStats.count = 0;
  }
  if (++mqttStats.count > mqttStats.peak)
    mqttStats.peak = mqttStats.count;
  return true;
}

// Append before the next /info field or replace the closing brace of /status.
void appendMqttStats(String &out, bool close = false)
{
  MqttStats s;
  {
    MqttStatsGuard guard;
    s = mqttStats;
  }
  char field[112];
  const int size = snprintf(field, sizeof(field),
      "\"mqtt_stats\":[%u,%u,%u,%u,%u,%u,%u"
#ifdef OPENTHERM_HA
      ",%u"
#endif
      "]%c", (unsigned)s.sent, (unsigned)s.received, (unsigned)s.sentBytes,
      (unsigned)s.receivedBytes, (unsigned)s.errors, (unsigned)(s.connections ? s.connections - 1 : 0),
      (unsigned)s.peak,
#ifdef OPENTHERM_HA
      (unsigned)s.otSkipped,
#endif
      close ? '}' : ',');
  const size_t length = out.length();
  if (size > 0 && (size_t)size < sizeof(field) && out.concat(field, size) && close)
    out.setCharAt(length - 1, ',');
}

void updateMQTT(String mqtt_str, String val_s)
{
  String mqtt_str08;
  byte j = splitChannel(mqtt_str, '/', mqtt_str08);
  DataSetStart("m" + mqtt_str, val_s, "m" + mqtt_str08, j);
}

void mqtt_pub(String mqtt_addr, String data)
{
  if (mqtt_addr.length() < 5)
    return;
  if (start_init)
    return;
  // to_debug(2,mqtt_addr,data);
  if (mqtt_connect)
  {
    mqttPublish(mqtt_addr, data);
  }
}

void mqtt_pub_retained(String mqtt_addr, String data)
{
  if (mqtt_addr.length() < 5)
    return;
  if (start_init)
    return;
  if (mqtt_connect)
  {
    mqttPublish(mqtt_addr, data, true);
  }
}

void messageReceived(String &topic, String &payload)
{
  if (!config.mqtt_enabled) return;
  {
    MqttStatsGuard guard;
    ++mqttStats.received;
    mqttStats.receivedBytes += payload.length();
  }
  // to_debug(2,"incoming: "+topic,payload);
  updateMQTT(topic, payload);
}

// Темы собирает processing task. Подписки выполняет network task.
static MqttTopicSet *mqttPendingTopics = nullptr;
static MqttTopicSet mqttTopics;
static bool mqttTopicsDirty = true;
static bool mqttTopicsReady = false;
static bool mqttTopicsSynced = false;
#ifdef ESP32
static portMUX_TYPE mqttTopicsLock = portMUX_INITIALIZER_UNLOCKED;
struct MqttTopicsGuard {
  MqttTopicsGuard() { portENTER_CRITICAL(&mqttTopicsLock); }
  ~MqttTopicsGuard() { portEXIT_CRITICAL(&mqttTopicsLock); }
};
#else
struct MqttTopicsGuard {};
#endif

void mqttRequestTopics() {
  MqttTopicsGuard guard;
  mqttTopicsDirty = true;
}

bool mqttTakeTopicsRequest() {
  MqttTopicsGuard guard;
  const bool dirty = mqttTopicsDirty;
  mqttTopicsDirty = false;
  return dirty;
}

void mqttSubmitTopics(MqttTopicSet *topics) {
  MqttTopicSet *old;
  {
    MqttTopicsGuard guard;
    old = mqttPendingTopics;
    mqttPendingTopics = topics;
  }
  delete old;
}

void mqttReceiveTopics() {
  MqttTopicSet *topics;
  {
    MqttTopicsGuard guard;
    topics = mqttPendingTopics;
    mqttPendingTopics = nullptr;
  }
  if (!topics) return;
  mqttTopics.replace(*topics);
  delete topics;
  mqttTopicsReady = true;
  mqttTopicsSynced = false;
}

void mqttResetTopics() {
  mqttTopics.resetSession();
  mqttTopicsSynced = false;
  subsribe = 0;
}

void mqtt_subscribe()
{
  if (!mqttTopicsReady) return;
  if (!mqttTopicsSynced) {
    const auto result = mqttTopics.syncStep(mqtt);
    if (result == MqttTopicSet::Sync::Failed) {
      // MQTTClient закрывает соединение при отрицательном ACK или ошибке.
      mqtt_connect = false;
      mqttResetTopics();
      mqtt_last_connect_attempt = millis();
      mqtt_reconnect_interval = min(mqtt_reconnect_interval * 2UL,
                                    MQTT_RECONNECT_MAX_INTERVAL_MS);
      {
        MqttStatsGuard guard;
        ++mqttStats.errors;
      }
      to_debug(2, "MQTT subscription failed");
      return;
    }
    mqttTopicsSynced = result == MqttTopicSet::Sync::Complete;
    if (!mqttTopicsSynced) return;
    mqtt_reconnect_interval = MQTT_RECONNECT_INTERVAL_MS;
  }
  if (subsribe) return;
  const String connected = config.mqtt_topic_on_connect.text();
  if (connected.length())
    mqttPublish(connected + "/" + config.name, config.my_ip);
  subsribe = 1;
}

void mqtt_init()
{
#if defined(ENABLE_MQTT_SESSION_GENERATION) || (defined(MY_485_CUSTOM_MODBUS) && !defined(DISABLE_MY_485_CUSTOM_MODBUS))
  __atomic_add_fetch(&mqttSessionGeneration, 1U, __ATOMIC_RELAXED);
#endif
  mqttResetTopics();
  mqtt_last_connect_attempt = millis();

  to_debug(3);

  // MQTT brokers disconnect an existing session when another device uses the
  // same client ID. Keep the configured name for topics/display, but make the
  // broker identity unique per ESP32 chip.
  String mqtt_client_id = config.name != "" ? config.name : String(config.my_ip);
#ifdef ESP32
  mqtt_client_id += "_";
  mqtt_client_id += getChipId();
#endif
  const char *n = StringToChar(mqtt_client_id);
  to_debug(3, "MQTT cient name: ", mqtt_client_id);

  const char *mqtt_server = StringToChar(config.mqtt_server);
  to_debug(3, "MQTT init to server: ", mqtt_server);
  mqtt.begin(mqtt_server, espClient);
#if defined(ESP32)
  // A broker outage must not block the main loop until the task watchdog
  // resets the controller. Keep the TCP connect attempt bounded.
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  espClient.setConnectionTimeout(1000);
#else
  espClient.setTimeout(1000);
#endif
#endif
  mqtt.onMessage(messageReceived);
#ifdef ESP32
  __atomic_add_fetch(&mqttAttempts, 1U, __ATOMIC_RELAXED);
#else
  ++mqttAttempts;
#endif

  if (config.mqtt_user != "")
  {
    const char *mqtt_user = StringToChar(config.mqtt_user);
    if (config.mqtt_pass != "")
    {
      const char *mqtt_pass = StringToChar(config.mqtt_pass);
      mqtt.connect(n, mqtt_user, mqtt_pass);
    }
    else
    {
      mqtt.connect(n, mqtt_user);
    }
  }
  else
  {
    mqtt.connect(n);
  }
  mqtt_connect = mqtt.connected();
  if (mqtt_connect)
  {
    MqttStatsGuard guard;
    ++mqttStats.connections;
  }
  to_debug(3);
}
