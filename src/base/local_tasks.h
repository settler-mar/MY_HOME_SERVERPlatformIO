DeviceWebSocketsServer webSocket(81);

#if defined(RESENDER) && defined(ENABLE_RESENDER_TRACE) && !defined(DISABLE_WEB_DEBUG)
#define RESENDER_TRACE
#include <module/reSender/trace.h>
#endif

#if defined(ESP32) && defined(TWO_CORE)
#include <freertos/message_buffer.h>
#ifdef SYSTEM_STATUS
static uint32_t socketQueueFull;
#endif
constexpr size_t socketMessageMax = 511;
constexpr size_t socketMessageBytes = socketMessageMax + sizeof(configMESSAGE_BUFFER_LENGTH_TYPE);
// FreeRTOS оставляет один байт кольцевого буфера свободным.
uint8_t socketQueueStorage[16 * socketMessageBytes + 1];
StaticMessageBuffer_t socketQueueState;
MessageBufferHandle_t socketQueue = xMessageBufferCreateStatic(sizeof(socketQueueStorage),
                                                              socketQueueStorage, &socketQueueState);
static portMUX_TYPE socketWriter = portMUX_INITIALIZER_UNLOCKED;
// Count only complete queue items. The queue cannot hold 65536 messages.
static uint16_t socketMessages = 0;
static_assert(sizeof(socketQueueStorage) < UINT16_MAX, "Socket queue count");

static uint16_t queuedSocketMessages() {
  portENTER_CRITICAL(&socketWriter);
  const uint16_t count = socketMessages;
  portEXIT_CRITICAL(&socketWriter);
  return count;
}

static bool enqueueSocketBroadcast(const char *message, size_t length, uint8_t minMessages) {
  if (!length || length > socketMessageMax)
    return false;
  // Задачи публикации и отладки используют один канал записи.
  portENTER_CRITICAL(&socketWriter);
  if (minMessages && xMessageBufferSpacesAvailable(socketQueue) < minMessages * socketMessageBytes) {
    portEXIT_CRITICAL(&socketWriter);
    return false;
  }
  const size_t sent = xMessageBufferSend(socketQueue, message, length, 0);
  if (sent == length)
    ++socketMessages;
  portEXIT_CRITICAL(&socketWriter);
#ifdef SYSTEM_STATUS
  if (!sent)
    __atomic_add_fetch(&socketQueueFull, 1U, __ATOMIC_RELAXED);
#endif
  return sent == length;
}

bool enqueueSocketBroadcast(const String &message, uint8_t minMessages = 0) {
  return enqueueSocketBroadcast(message.c_str(), message.length(), minMessages);
}
#endif

void queueSocketBroadcast(const String &message) {
#if defined(ESP32) && defined(TWO_CORE)
  enqueueSocketBroadcast(message);
#else
  webSocket.broadcastTXT(message.c_str(), message.length());
#endif
}

void loopSocketBroadcast() {
#if defined(ESP32) && defined(TWO_CORE)
  static char item[socketMessageMax];
  static size_t length = 0;
  static uint8_t attempts = 0;
  constexpr uint8_t maxAttempts = 4;

  if (attempts == 0 && xMessageBufferIsEmpty(socketQueue))
    return;
  if (!webSocket.broadcastReady())
    return;
  if (attempts == 0) {
    length = xMessageBufferReceive(socketQueue, item, sizeof(item), 0);
    if (!length)
      return;
    portENTER_CRITICAL(&socketWriter);
    --socketMessages;
    portEXIT_CRITICAL(&socketWriter);
  }
  char frame[WEBSOCKETS_MAX_HEADER_SIZE + sizeof(item)];
  memcpy(frame + WEBSOCKETS_MAX_HEADER_SIZE, item, length);
  if (webSocket.sendQueuedBroadcast(frame, length, attempts, maxAttempts) || ++attempts >= maxAttempts)
    attempts = 0;
#endif
}

void ModelSetLocalStart(String, String);
void ModelSetLocalCommand(String, String);

bool sendInitialSocketValues(uint8_t num);

// Refresh subscribers even when a polled sensor value is unchanged.
void ModelRefreshLocalStart(String adress, String val);

struct local_h {
  LocalRoute addr;
  String val;
} local_history[6];

int local_history_cnt = -1;

void webSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  //Serial.println("webSocketEvent");
  switch (type) {
  case WStype_DISCONNECTED:
#ifdef RESENDER_TRACE
    ruleTrace.stop(num);
#endif
    to_debug(1, "webSocket", String(num) + " Disconnected!");
    break;
  case WStype_CONNECTED: {
    String ip = stringIP(webSocket.remoteIP(num));
    to_debug(3, "webSocket conected", ip);
#ifdef ESP_auth_def
    byte disconnect = 255;
#ifdef MQTT_CLIENT
    if (ip == config.mqtt_server) {
      disconnect = 0;
    }
#endif
    if (ip == auth_ip) {
      disconnect = 0;
    }  if (disconnect == 255) {
      webSocket.disconnect(num);
      return;
    }
#endif
    to_debug(1, "webSocket", "new connect " + ip);
    // The first websocket packet is the complete current state.  Every item
    // is also present in /values, so HA does not need a second discovery path.
#if defined(ESP32) && defined(TWO_CORE)
    if (!webSocket.broadcastReady()) {
      webSocket.disconnect(num);
      return;
    }
    webSocket.beginInitialSnapshot(num, queuedSocketMessages());
    const bool sent = webSocket.endInitialSnapshot(sendInitialSocketValues(num));
#else
    const bool sent = sendInitialSocketValues(num);
#endif
    if (!sent)
      webSocket.disconnect(num);
  }break;
  case WStype_TEXT:
    String str_p = uint_8_toString(payload);
#ifdef RESENDER_TRACE
    if (str_p.startsWith("?rs ") && str_p.indexOf('#') < 0) {
      traceRequest(num, str_p);
      break;
    }
#endif
    to_debug(1, "webSocket", String(num) + ") get Text: " + str_p);

    int j = str_p.lastIndexOf("#");
    if (j <= 0 || j >= str_p.length() - 1) {
      to_debug(2, "webSocket invalid command", str_p);
      break;
    }

    String v = str_p.substring(j + 1);
    str_p = str_p.substring(0, j);
    ModelSetLocalCommand(str_p, v);
    //j = str_p.lastIndexOf(".");
    //String str_p08="";

    //if(j>0 && str_p.length()-4<j){ //что б ограничить 2-мя знаками
    //    str_p08 = str_p.substring(0, j);
    //    j= StringToInt( str_p.substring(j+1));
    //}else{
    //    j=-1;
    //}  //
    //ModelSetLocal(_firstModel,str_p,v,str_p08,j);
    // send message to client
    // webSocket.sendTXT(num, "message here");

    // send data to all connected clients
    // webSocket.broadcastTXT("message here");
    break;
    /*        case WStype_BIN:
            to_debug( 1, "webSocket", String(num)+"get binary");
            hexdump(payload, length);

            // send message to client
            // webSocket.sendBIN(num, payload, length);
            break;*/
  }
}

void loopSocketUptime() {
  static uint32_t last_send_ms = 0;
  const uint32_t now_ms = millis();
  if (webSocket.connectedClients() == 0) {
    last_send_ms = now_ms;
    return;
  }
  if ((uint32_t)(now_ms - last_send_ms) < 30000UL)
    return;
#if defined(ESP32) && defined(TWO_CORE)
  static uint32_t last_attempt_ms = 0;
  if ((uint32_t)(now_ms - last_attempt_ms) < 250UL)
    return;
  last_attempt_ms = now_ms;
  if (!webSocket.broadcastReady())
    return;

  char message[sizeof("millis#4294967295")];
  const int length = snprintf(message, sizeof(message), "millis#%lu", static_cast<unsigned long>(now_ms));
  // Keep room for a complete application frame after the uptime marker.
  if (!enqueueSocketBroadcast(message, length, 2))
    return;
#else
  String message = "millis#" + String(now_ms);
  webSocket.broadcastTXT(message);
#endif
  last_send_ms = now_ms;
}

void local_pub_reset() {
  PublicationLock lock;
  local_history_cnt = -1;
}

#define SOCKET_VALUE_CACHE_MAX 256
struct SocketValueCacheItem {
  uint64_t address;
  uint64_t value;
};
static SocketValueCacheItem socket_value_cache[SOCKET_VALUE_CACHE_MAX];
static uint16_t socket_value_cache_count = 0;
static uint16_t socket_value_cache_next = 0;

static uint64_t socketValueHash(const String& text) {
  uint64_t hash = 14695981039346656037ULL;
  for (const char* c = text.c_str(); *c; c++) {
    hash ^= static_cast<uint8_t>(*c);
    hash *= 1099511628211ULL;
  }
  return hash;
}

bool trySendSocket(String adress, const String &val, bool force, uint8_t minMessages = 0) {
  if (adress.length() == 0)
    return false;
  const uint64_t address = socketValueHash(adress);
  const uint64_t value = socketValueHash(val);
  PublicationLock lock;
  uint16_t index = 0;
  for (; index < socket_value_cache_count; index++) {
    const SocketValueCacheItem& item = socket_value_cache[index];
    if (item.address != address) continue;
    if (!force && item.value == value) return true;
    break;
  }
  // При отказе формирования кадра или записи в очередь сохранить повтор.
  const size_t length = adress.length() + 1 + val.length();
  if (!adress.concat('#') || !adress.concat(val) || adress.length() != length)
    return false;
#if defined(ESP32) && defined(TWO_CORE)
  if (!enqueueSocketBroadcast(adress, minMessages))
    return false;
#endif
  if (index == socket_value_cache_count) {
    if (socket_value_cache_count < SOCKET_VALUE_CACHE_MAX) {
      socket_value_cache_count++;
    } else {
      index = socket_value_cache_next;
      socket_value_cache_next = (socket_value_cache_next + 1) % SOCKET_VALUE_CACHE_MAX;
    }
  }
  socket_value_cache[index] = {address, value};
#if !defined(ESP32) || !defined(TWO_CORE)
  queueSocketBroadcast(adress);
#endif
  return true;
}

#if defined(TAC11xx_SERIAL) || defined(KWS306L_SERIAL)
// Only the WS copy uses the table code. A local .write. can trigger a command.
static void meterSocketValue(String &address, String &value) {
  const bool kws = address.startsWith("kws306l.");
  if (!kws && !address.startsWith("tac11xx.")) return;
  const bool write = strncmp(address.c_str() + 8, "write.", 6) == 0;
  if (!write && !kws) return;
  const char *slot = address.c_str() + (write ? 14 : 8);
  const char *p = slot;
  while (*p >= '0' && *p <= '9') ++p;
  if (p == slot || *p++ != '.' || *p < '0' || *p > '9' ||
      p[1] < '0' || p[1] > '9' || p[2]) return;
  const int param = (p[0] - '0') * 10 + p[1] - '0';
  if (!write && param >= 30 && param <= 40)
    address = String("kws306l.write.") + slot;
  if (param == (kws ? 30 : 18)) {
    if (value == "1" || value == "1.00" || value == "255.00") value = "255";
    if (value == "0.00") value = "0";
  }
}
#endif

void ModelSendSocket(String adress, String val, bool force) {
#if defined(TAC11xx_SERIAL) || defined(KWS306L_SERIAL)
  meterSocketValue(adress, val);
#endif
  trySendSocket(std::move(adress), val, force);
}

void ModelSendSocket(String adress, String val) {
  ModelSendSocket(std::move(adress), std::move(val), false);
}

bool initialSocketCodeSeen(const char *code, ValueCodeBuffer *codes)
{
  return codes && !codes->add(code);
}

bool sendInitialSocketText(uint8_t num, const String &message)
{
  return message.length() && webSocket.sendTXT(num, message.c_str(), message.length());
}

static bool sendInitialSocketValue(uint8_t num, const char *code, const String &value)
{
  if (!code) return false;
  const size_t length = strlen(code) + 1 + value.length();
  String message;
  if (!message.reserve(length) || !message.concat(code) || !message.concat('#') ||
      !message.concat(value) || message.length() != length)
    return false;
  return sendInitialSocketText(num, message);
}

bool sendInitialSocketTree(uint8_t num, JsonVariantConst value,
                           ValueCodeBuffer *codes)
{
  if (value.is<JsonObjectConst>())
  {
    JsonObjectConst object = value.as<JsonObjectConst>();
    if (object.containsKey("code") && object.containsKey("val")) {
      const char *code = object["code"].as<const char*>();
      if (!code) return false;
      if (!initialSocketCodeSeen(code, codes)) {
        if (!sendInitialSocketValue(num, code, object["val"].as<String>()))
          return false;
      } else if (codes->full) return false;
    }
    for (JsonPairConst item : object)
      if (!sendInitialSocketTree(num, item.value(), codes)) return false;
  }
  else if (value.is<JsonArrayConst>())
    for (JsonVariantConst item : value.as<JsonArrayConst>())
      if (!sendInitialSocketTree(num, item, codes)) return false;
  return true;
}

bool sendInitialSocketValues(uint8_t num)
{
  ValueCodeBuffer buffer;
  if (!buffer.data()) return false;
#if defined(RULE_SNAPSHOT_TEST) && TEST_RULE_SNAPSHOT == 2
  RuleSnapshot snapshot;
#endif
#if !defined(ETHERNET_ONLY) && !defined(NETWORK_ETHERNET_ONLY)
  buffer.add("wifi");
  if (!sendInitialSocketValue(num, "wifi", config.ssid)) return false;
#ifdef ETH_PHY_TYPE
  if (config.network_priority != NETWORK_PRIORITY_ETH_ONLY) {
#endif
  buffer.add("rssi");
  if (!sendInitialSocketValue(num, "rssi", config.rssi)) return false;
#ifdef ETH_PHY_TYPE
  }
#endif
#endif
  buffer.add("millis");
  if (!sendInitialSocketValue(num, "millis", String(millis()))) return false;
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  buffer.add("network_priority");
  if (!sendInitialSocketValue(num, "network_priority", networkPriorityToString(config.network_priority))) return false;
#endif
#endif
#ifdef WEB_VALUES_STATIC_BUFFER
  JsonDocument &root = webValuesBuffer;
#else
  DynamicJsonDocument root(WEB_VALUES_PAGE_CAPACITY);
  if (root.capacity() == 0) return false;
#endif
  for (BaseModule *model = _firstModel; model; model = model->next())
  {
    // Logs contain history without live codes. Do not read LittleFS for WS.
    if (model->get_url() == "logs") continue;
    String legacy = model->valStr();
    if (legacy.length()) {
      root.clear();
      DeserializationError error = deserializeJson(root, legacy);
      if (error == DeserializationError::NoMemory) {
        if (!validLegacyValues(legacy, [&](const char *row, size_t size) {
          return !deserializeJson(root, row, size) &&
                 sendInitialSocketTree(num, root.as<JsonVariantConst>(), &buffer);
        })) return false;
      } else if (error || !sendInitialSocketTree(num, root.as<JsonVariantConst>(), &buffer)) {
        return false;
      }
      continue;
    }
    for (size_t page = 0;; page++) {
      root.clear();
      if (!model->socketValuesPage(root, page))
        break;
      if (root.overflowed()) return false;
      ValueCodeBuffer *codes = model->valueTableTitle() ? nullptr : &buffer;
#if defined(ENABLE_UNIQUE_VALUE_PAGES) || (defined(MY_485_CUSTOM_MODBUS) && !defined(DISABLE_MY_485_CUSTOM_MODBUS))
      if (model->uniqueValuesPage(page)) codes = nullptr;
#endif
#ifdef RULE_SNAPSHOT_TEST
      if (model->uniqueRuleValues()) {
#if TEST_RULE_SNAPSHOT == 2
        if (!snapshot.check(root.as<JsonVariantConst>())) return false;
#endif
        codes = nullptr;
      }
#endif
      if (!sendInitialSocketTree(num, root.as<JsonVariantConst>(), codes))
        return false;
    }
  }
  return true;
}

void ModelSetLocalStart(String adress, String val, String str_p08, byte j) {
  ModelSendSocket(adress, val);
  DataSetStart("l" + adress, val, "l" + str_p08, j);
}

bool rememberLocalPublication(const String &address, const String &value, uint32_t key) {
  PublicationLock lock;
  const int lastSlot = sizeof(local_history) / sizeof(local_history[0]) - 1;
  int remove = local_history_cnt == lastSlot ? 0 : local_history_cnt + 1;
  for (int i = 0; i <= local_history_cnt; i++) {
    if (local_history[i].addr.matches(key, address, false)) {
      if (local_history[i].val == value)
        return false;
      remove = i;
      break;
    }
  }

  LocalRoute target;
  if (!target.set(key, address, false)) {
#ifdef SYSTEM_STATUS
    recordPublicationAddressError();
#endif
    return false;
  }
  if (remove <= local_history_cnt) {
    for (int i = remove; i < local_history_cnt; i++)
      local_history[i] = std::move(local_history[i + 1]);
  } else {
    local_history_cnt++;
  }
  local_history[local_history_cnt].addr = std::move(target);
  local_history[local_history_cnt].val = value;
  return true;
}

bool rememberLocalPublication(const String &address, const String &value) {
  return rememberLocalPublication(address, value, localRouteId(address, false));
}

void ModelSetLocalStart(String adress, String val) {
  const uint32_t key = localRouteId(adress, false);
  ModelSetLocalStart(std::move(adress), std::move(val), key);
}

void ModelSetLocalStart(String adress, String val, uint32_t key) {
  if (!rememberLocalPublication(adress, val, key))
    return;

  String str_p08;
  byte j = splitChannel(adress, '.', str_p08);
  ModelSendSocket(adress, val);
  DataSetStart("l" + adress, val, "l" + str_p08, j, key);
}

#if defined(LOCAL_ADDRESS_ID) && !defined(COMPARE_LOCAL_ADDRESS)
void ModelSetLocalStart(uint32_t key, String val) {
  {
    PublicationLock lock;
    for (int i = 0; i <= local_history_cnt; i++) {
      const uint32_t previous = local_history[i].addr.localId();
      // Неизвестный адрес требует обычной проверки по тексту.
      if (!previous) break;
      if (previous == key) {
        if (local_history[i].val == val) return;
        break;
      }
    }
  }
  char code[40];
  if (!LocalAddress::addressToCode(key, code, sizeof(code))) code[0] = 0;
  String adress(code);
  if (!code[0] || adress.length() != strlen(code)) {
#ifdef SYSTEM_STATUS
    recordPublicationAddressError();
#endif
    return;
  }
  ModelSetLocalStart(std::move(adress), std::move(val), key);
}
#endif

// Commands received from the UI must not be suppressed by the publication loop
// history: the displayed state can be stale after a reconnect or hardware fault.
void ModelSetLocalCommand(String adress, String val) {
  String addr_str08;
  byte j = splitChannel(adress, '.', addr_str08);
  DataSetStart("l" + adress, val, "l" + addr_str08, j);
  ModelSendSocket(adress, val, true);
}

void ModelRefreshLocalStart(String adress, String val) {
  DataSetStart("l" + adress, val, "", 255);
}

void ModelSetLocalStart(String adress, int val) {
  //Serial.println("webSocketEvent local pub float");
  ModelSetLocalStart(adress, String(val));
}

void ModelSetLocalStart(String adress, uint32_t val) {
  //Serial.println("webSocketEvent local pub float");
  ModelSetLocalStart(adress, String(val));
}

void ModelSetLocalStart(String adress, float val) {
  //Serial.println("webSocketEvent local pub float");
  ModelSetLocalStart(adress, String(val));
}
