DeviceWebSocketsServer webSocket(81);

#if defined(RESENDER) && defined(ENABLE_RESENDER_TRACE) && !defined(DISABLE_WEB_DEBUG)
#define RESENDER_TRACE
#include <module/reSender/trace.h>
#endif

#if defined(ESP32) && defined(TWO_CORE)
struct SocketBroadcast {
  char text[512];
};
#ifdef SYSTEM_STATUS
static uint32_t socketQueueFull;
#endif
constexpr size_t socketQueueDepth = 16;
StaticQueue_t socketQueueState;
uint8_t socketQueueStorage[socketQueueDepth * sizeof(SocketBroadcast)];
QueueHandle_t socketQueue = xQueueCreateStatic(socketQueueDepth, sizeof(SocketBroadcast),
                                              socketQueueStorage, &socketQueueState);
#endif

void queueSocketBroadcast(const String &message) {
#if defined(ESP32) && defined(TWO_CORE)
  SocketBroadcast item{};
  if (!message.length() || message.length() >= sizeof(item.text))
    return;
  message.toCharArray(item.text, sizeof(item.text));
#ifdef SYSTEM_STATUS
  if (!xQueueSend(socketQueue, &item, 0))
    __atomic_add_fetch(&socketQueueFull, 1U, __ATOMIC_RELAXED);
#else
  xQueueSend(socketQueue, &item, 0);
#endif
#else
  webSocket.broadcastTXT(message.c_str(), message.length());
#endif
}

void loopSocketBroadcast() {
#if defined(ESP32) && defined(TWO_CORE)
  static SocketBroadcast item;
  static uint8_t attempts = 0;
  constexpr uint8_t maxAttempts = 4;

  if (attempts == 0 && uxQueueMessagesWaiting(socketQueue) == 0)
    return;
  if (!webSocket.broadcastReady())
    return;
  if (attempts == 0 && !xQueueReceive(socketQueue, &item, 0))
    return;
  const size_t length = strlen(item.text);
  char frame[WEBSOCKETS_MAX_HEADER_SIZE + sizeof(item.text)];
  memcpy(frame + WEBSOCKETS_MAX_HEADER_SIZE, item.text, length);
  if (webSocket.sendBroadcast(frame, length) || ++attempts >= maxAttempts)
    attempts = 0;
#endif
}

void ModelSetLocalStart(String, String);
void ModelSetLocalCommand(String, String);

bool sendInitialSocketValues(uint8_t num);

// Refresh subscribers even when a polled sensor value is unchanged.
void ModelRefreshLocalStart(String adress, String val);

struct local_h {
  String addr;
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
    webSocket.beginInitialSnapshot();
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

  char frame[WEBSOCKETS_MAX_HEADER_SIZE + sizeof("millis#4294967295")];
  const int length = snprintf(frame + WEBSOCKETS_MAX_HEADER_SIZE,
                              sizeof(frame) - WEBSOCKETS_MAX_HEADER_SIZE,
                              "millis#%lu", static_cast<unsigned long>(now_ms));
  if (!webSocket.sendBroadcast(frame, length))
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

bool socketValueChanged(const String &addr, const String &val) {
  const uint64_t address = socketValueHash(addr);
  const uint64_t value = socketValueHash(val);
  PublicationLock lock;
  for (uint16_t i = 0; i < socket_value_cache_count; i++) {
    SocketValueCacheItem& item = socket_value_cache[i];
    if (item.address != address) continue;
    if (item.value == value) return false;
    item.value = value;
    return true;
  }
  if (socket_value_cache_count < SOCKET_VALUE_CACHE_MAX) {
    socket_value_cache[socket_value_cache_count++] = {address, value};
  } else {
    socket_value_cache[socket_value_cache_next] = {address, value};
    socket_value_cache_next = (socket_value_cache_next + 1) % SOCKET_VALUE_CACHE_MAX;
  }
  return true;
}

void ModelSendSocket(String adress, String val, bool force) {
  if (adress.length() == 0) {
    return;
  }
  if (!socketValueChanged(adress, val) && !force)
    return;
  String d = adress + "#" + val;
  queueSocketBroadcast(d);
}

void ModelSendSocket(String adress, String val) {
  ModelSendSocket(adress, val, false);
}

bool initialSocketCodeSeen(const String &code, String *codes, uint16_t count)
{
  for (uint16_t i = 0; i < count; i++)
    if (codes[i] == code) return true;
  return false;
}

bool sendInitialSocketText(uint8_t num, const String &message)
{
  return message.length() && webSocket.sendTXT(num, message.c_str(), message.length());
}

bool sendInitialSocketTree(uint8_t num, JsonVariantConst value,
                           String *codes, uint16_t &code_count)
{
  if (value.is<JsonObjectConst>())
  {
    JsonObjectConst object = value.as<JsonObjectConst>();
    if (object.containsKey("code") && object.containsKey("val")) {
      String code = object["code"].as<String>();
      if (!initialSocketCodeSeen(code, codes, code_count)) {
        if (!sendInitialSocketText(num, code + "#" + object["val"].as<String>()))
          return false;
        if (code_count < 256) codes[code_count++] = code;
      }
    }
    for (JsonPairConst item : object)
      if (!sendInitialSocketTree(num, item.value(), codes, code_count)) return false;
  }
  else if (value.is<JsonArrayConst>())
    for (JsonVariantConst item : value.as<JsonArrayConst>())
      if (!sendInitialSocketTree(num, item, codes, code_count)) return false;
  return true;
}

bool sendInitialSocketValues(uint8_t num)
{
  ValueCodeBuffer buffer;
  String *sentCodes = buffer.data();
  if (!sentCodes) return false;
  uint16_t sentCodeCount = 0;
#if !defined(ETHERNET_ONLY) && !defined(NETWORK_ETHERNET_ONLY)
#ifdef ETH_PHY_TYPE
  if (config.network_priority != NETWORK_PRIORITY_ETH_ONLY) {
#endif
  sentCodes[sentCodeCount++] = "wifi";
  if (!sendInitialSocketText(num, "wifi#" + config.ssid)) return false;
  sentCodes[sentCodeCount++] = "rssi";
  if (!sendInitialSocketText(num, "rssi#" + config.rssi)) return false;
#ifdef ETH_PHY_TYPE
  }
#endif
#endif
  sentCodes[sentCodeCount++] = "millis";
  if (!sendInitialSocketText(num, "millis#" + String(millis()))) return false;
#ifdef ESP32
#ifdef ETH_PHY_TYPE
  sentCodes[sentCodeCount++] = "network_priority";
  if (!sendInitialSocketText(num, "network_priority#" + networkPriorityToString(config.network_priority))) return false;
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
    for (size_t page = 0;; page++) {
      root.clear();
      if (!model->socketValuesPage(root, page))
        break;
      if (!sendInitialSocketTree(num, root.as<JsonVariantConst>(), sentCodes, sentCodeCount))
        return false;
    }
  }
  return true;
}

void ModelSetLocalStart(String adress, String val, String str_p08, byte j) {
  ModelSendSocket(adress, val);
  DataSetStart("l" + adress, val, "l" + str_p08, j);
}

bool rememberLocalPublication(const String &address, const String &value) {
  PublicationLock lock;
  const int lastSlot = sizeof(local_history) / sizeof(local_history[0]) - 1;
  int remove = local_history_cnt == lastSlot ? 0 : local_history_cnt + 1;
  for (int i = 0; i <= local_history_cnt; i++) {
    if (local_history[i].addr == address) {
      if (local_history[i].val == value)
        return false;
      remove = i;
      break;
    }
  }

  if (remove <= local_history_cnt) {
    for (int i = remove; i < local_history_cnt; i++)
      local_history[i] = std::move(local_history[i + 1]);
  } else {
    local_history_cnt++;
  }
  local_history[local_history_cnt].addr = address;
  local_history[local_history_cnt].val = value;
  return true;
}

void ModelSetLocalStart(String adress, String val) {
  if (!rememberLocalPublication(adress, val))
    return;

  byte j = adress.lastIndexOf(".");
  String str_p08 = "";

  if (j > 0 && adress.length() - 4 < j) { //что б ограничить 2-мя знаками
    str_p08 = adress.substring(0, j);
    j = StringToInt(adress.substring(j + 1));
  }
  else {
    j = -1;
  }
  
  // Serial.print("Start loacal ");
  // Serial.print(adress);
  // Serial.print("  ");
  // Serial.println(val);
  ModelSetLocalStart(adress, val, str_p08, j);
}

// Commands received from the UI must not be suppressed by the publication loop
// history: the displayed state can be stale after a reconnect or hardware fault.
void ModelSetLocalCommand(String adress, String val) {
  byte j = adress.lastIndexOf(".");
  String addr_str08 = "";
  if (j > 0 && adress.length() - 4 < j) {
    addr_str08 = adress.substring(0, j);
    j = StringToInt(adress.substring(j + 1));
  }
  else {
    j = 255;
  }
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
