#if defined(RESENDER) || (defined(ENABLE_LOCAL_ADDRESS) && !defined(ESP8266))
#define LOCAL_ADDRESS_ID
#endif
#include "local_route.h"
#include "signal_address.h"
#ifdef LOCAL_ADDRESS_ID
#if defined(ESP32) && defined(RESENDER) && defined(TEST_RULE_SNAPSHOT)
#if TEST_RULE_SNAPSHOT == 2
#include "rule_snapshot.h"
#elif TEST_RULE_SNAPSHOT != 1
#error Invalid TEST_RULE_SNAPSHOT
#endif
#define RULE_SNAPSHOT_TEST
#endif
#endif

class BaseModule
{
public:
  virtual void loop() {}; // для обычных задач
  virtual void loopFast() {};
  virtual void loopSecond() {};
  virtual void haDiscovery(bool remove) {};
#ifdef MQTT_CLIENT
  virtual void collectMqtt(MqttTopicSet &) {}
#endif
  virtual boolean sensor() { return false; }; // для сентсоров если не нужна сверх опреративность
  virtual void render() {};                   // только для отрисовки. выполлняется после всех data и loop
  virtual void menuItem(JsonDocument &root)
  {
    JsonObject data = root.createNestedObject();
    data["title"] = name;
    data["url"] = "/#" + url;
  };
  virtual bool config_http(String url) { return false; };
  virtual bool json(String url) { return false; };
  virtual void val(JsonDocument &root) {};
  virtual bool socketValuesPage(JsonDocument &root, size_t page)
  {
    if (page != 0) return false;
    val(root);
    return true;
  }
#ifdef RULE_SNAPSHOT_TEST
  virtual bool uniqueRuleValues() { return false; }
#endif
#if defined(ENABLE_UNIQUE_VALUE_PAGES) || (defined(MY_485_CUSTOM_MODBUS) && !defined(DISABLE_MY_485_CUSTOM_MODBUS))
  // A page may bypass the duplicate buffer only when its codes are unique
  // within the page, across pages and across modules.
  virtual bool uniqueValuesPage(size_t page) { return false; }
#endif
  virtual const String *valueTableTitle() { return nullptr; }
  virtual String valStr() { return ""; };
  virtual void mqttIn(String, String, byte, String){};

  virtual void dataIn(const String&, const String&){};
  virtual void dataIn(const String&, const String&, const String&, byte){};
#ifdef LOCAL_ADDRESS_ID
  virtual void dataInSignal(const String &addr, const String &value, uint32_t) {
    dataIn(addr, value);
  }
#endif

#ifdef RS485_SHARED_BUS
  virtual bool ownsBusAddress(byte address) { return false; }
  bool otherBusOwner(byte address) {
    if (!address) return false;
    for (BaseModule *model = _firstModel; model; model = model->next())
      if (model != this && model->ownsBusAddress(address)) return true;
    return false;
  }
#else
  bool otherBusOwner(byte) { return false; }
#endif

  virtual void initAddrArhive() {};

  virtual bool canGetLocalValue() { return false; };
  virtual String getLocalValue(String addr) { return ""; };

  String get_name() { return url; };
  String get_url() { return url; };
  BaseModule *next() { return _next; }
  void next(BaseModule *r) { _next = r; }

private:
  BaseModule *_next = nullptr;

protected:
  String name = "NONAME";
  String url = "";
};

void addModel(BaseModule *model)
{
  to_debug(3, "add model", model->get_name());
  if (!_lastModel)
  {
    _firstModel = model;
    _lastModel = model;
  }
  else
  {
    _lastModel->next(model);
    _lastModel = model;
  }
  _lastModel->next(nullptr);
}

#if defined(ESP32) && defined(SYSTEM_STATUS) && defined(ENABLE_MODULE_TIMING) || \
    defined(ESP8266) && defined(SYSTEM_STATUS)
#define SYSTEM_MODULE_TIMING
#include "module_timing.h"
#define TIME_MODULE_CALL(hook, call) do { ModuleCallTimer timer(model, hook); call; } while (0)
#else
#define TIME_MODULE_CALL(hook, call) call
#endif

void sensorModel(BaseModule *model)
{
  for (; model; model = model->next())
  {
    bool completed;
    TIME_MODULE_CALL(SensorHook, completed = model->sensor());
    if (completed)
    {
      model = model->next();
      break;
    }
  }
  _lastSensor = model ? model : _firstModel;
}

void loopModel(BaseModule *model)
{
  for (; model; model = model->next())
    TIME_MODULE_CALL(NormalHook, model->loop());
}

void loopModelFast(BaseModule *model)
{
  for (; model; model = model->next())
    TIME_MODULE_CALL(FastHook, model->loopFast());
}

void loopSecondModel(BaseModule *model)
{
  for (; model; model = model->next())
    TIME_MODULE_CALL(SecondHook, model->loopSecond());
}

void haDiscoveryModel(BaseModule *model, bool remove)
{
  for (; model; model = model->next())
    model->haDiscovery(remove);
}

void renderModel(BaseModule *model)
{
  for (; model; model = model->next())
    TIME_MODULE_CALL(RenderHook, model->render());
}

#undef TIME_MODULE_CALL

void navModel(BaseModule *model, JsonDocument &root)
{
  for (; model; model = model->next())
    model->menuItem(root);
}

bool httpModel(BaseModule *model, String url)
{
  for (; model; model = model->next())
    if (model->config_http(url))
      return true;
  return false;
}

bool jsonModel(BaseModule *model, String url)
{
  for (; model; model = model->next())
    if (model->json(url))
      return true;
  return false;
}

void valModel(BaseModule *model, JsonDocument &root)
{
  for (; model; model = model->next())
    model->val(root);
}

String valModelStr(BaseModule *model, bool hasArg = false)
{
  String out;
  for (; model; model = model->next())
  {
    if (hasArg and !server.hasArg(model->get_url()))
      continue;

    String group = model->valStr();
    if (group == "")
    {
      DynamicJsonDocument root(webValuesCapacity);
      model->val(root);
      serializeJson(root, group);
      if (group == "" || group == "null")
        continue;
      // Удаляем внешние скобки массива.
      group = group.substring(1, group.length() - 1);
    }
    out += group;
    out += ",";
  }
  return out;
}

class ValueResponseWriter : public Print {
public:
  size_t write(uint8_t byte) override
  {
    if (!open) return 0;
    payload()[used++] = byte;
    if (used == capacity) flush();
    return 1;
  }

  using Print::write;

  size_t write(const uint8_t *data, size_t size)
  {
    size_t remaining = size;
    while (remaining && open)
    {
      const size_t count = min(remaining, capacity - used);
      memcpy(payload() + used, data, count);
      used += count;
      data += count;
      remaining -= count;
      if (used == capacity) flush();
    }
    return size - remaining;
  }

  bool good() const { return open; }

  void flush()
  {
    if (used && open)
    {
#ifdef ESP32
      if (!server.client().connected() || httpLowMemory()) {
        open = false;
        server.client().stop();
        return;
      }
#endif
#if defined(ESP32) && ESP_ARDUINO_VERSION_MAJOR >= 3
      if (!server.sendValuesChunk(payload(), used)) {
        open = false;
        return;
      }
#else
      server.sendContent(reinterpret_cast<const char *>(payload()), used);
#endif
      used = 0;
    }
  }

private:
#if defined(ESP32) && ESP_ARDUINO_VERSION_MAJOR >= 3
  static constexpr size_t capacity = MyHomeWebServer::valuesChunkCapacity;
  uint8_t buffer[capacity + MyHomeWebServer::valuesChunkPrefix + MyHomeWebServer::valuesChunkSuffix];
  uint8_t *payload() { return buffer + MyHomeWebServer::valuesChunkPrefix; }
#else
#ifdef ESP32
  static constexpr size_t capacity = 1024;
#else
  static constexpr size_t capacity = 128;
#endif
  uint8_t buffer[capacity];
  uint8_t *payload() { return buffer; }
#endif
  size_t used = 0;
  bool open = true;
};

// ArduinoJson skips numeric validation when a filter excludes the entire table.
template <class Visitor>
static bool validLegacyValues(const String &json, Visitor visit)
{
  const char *p = json.c_str();
  const char *end = p + json.length();
  char closing[ARDUINOJSON_DEFAULT_NESTING_LIMIT];
  const char *row = nullptr;
  size_t rowDepth = 0;
  size_t depth = 0;
  auto spaces = [&]() {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
  };
  auto quoted = [&]() {
    if (*p != '"') return false;
    ++p;
    while (*p != '"') {
      if ((unsigned char)*p < 32) return false;
      if (*p++ != '\\') continue;
      if (*p == 'u') {
        ++p;
        for (uint8_t i = 0; i < 4; ++i) {
          if (!isxdigit((unsigned char)*p)) return false;
          ++p;
        }
      } else {
        if (!*p || !strchr("\"\\/bfnrt", *p)) return false;
        ++p;
      }
    }
    ++p;
    return true;
  };
  auto digits = [&]() {
    const char *start = p;
    while (*p >= '0' && *p <= '9') ++p;
    return p != start;
  };

  if (*p != '[' && *p != '{') return false;
  while (true) {
    spaces();
    if (depth && closing[depth - 1] == '}') {
      if (!quoted()) return false;
      spaces();
      if (*p != ':') return false;
      ++p;
      spaces();
    }
    if (*p == '{' || *p == '[') {
      if (depth == sizeof(closing)) return false;
      if (!row && *p == '{' && depth && closing[depth - 1] == ']') {
        row = p;
        rowDepth = depth;
      }
      closing[depth++] = *p++ == '{' ? '}' : ']';
      spaces();
      if (*p != closing[depth - 1]) continue;
    } else if (*p == '"') {
      if (!quoted()) return false;
    } else if (!strncmp(p, "null", 4) || !strncmp(p, "true", 4)) {
      p += 4;
    } else if (!strncmp(p, "false", 5)) {
      p += 5;
    } else {
      if (*p == '-') ++p;
      if (*p == '0') ++p;
      else if (!digits()) return false;
      if (*p == '.') {
        ++p;
        if (!digits()) return false;
      }
      if (*p == 'e' || *p == 'E') {
        ++p;
        if (*p == '+' || *p == '-') ++p;
        if (!digits()) return false;
      }
    }
    spaces();
    while (depth && *p == closing[depth - 1]) {
      --depth;
      ++p;
      if (row && depth == rowDepth) {
        if (!visit(row, size_t(p - row))) return false;
        row = nullptr;
      }
      spaces();
    }
    if (!depth) return p == end;
    if (*p != ',') return false;
    ++p;
  }
}

bool sendValModelResponse(BaseModule *model, bool hasArg, bool &hasValue, JsonDocument &root, ValueCodeBuffer &knownCodes)
{
  ValueResponseWriter writer;
#if defined(RULE_SNAPSHOT_TEST) && TEST_RULE_SNAPSHOT == 2
  RuleSnapshot snapshot;
#endif

  auto emitValue = [&](JsonVariant value, bool unique = false) {
    if (!root.overflowed()) normalizeValueTree(value);
    if (root.overflowed()) return false;
#ifdef RULE_SNAPSHOT_TEST
    if (model->uniqueRuleValues()) {
#if TEST_RULE_SNAPSHOT == 2
      if (!snapshot.check(value)) return false;
#endif
    } else
#endif
      if (!unique && !valueTreeRemoveDuplicateCodes(value, knownCodes)) return false;
    if (value.isNull())
      return true;

    auto emitGroup = [&](JsonVariant group) {
      if (group.isNull() || (group.is<JsonObject>() && group.as<JsonObject>().size() == 0))
        return;
      if (hasValue) writer.write(',');
      serializeJson(group, writer);
      hasValue = true;
    };

    // /values already provides the outer array, so flatten module arrays.
    if (value.is<JsonArray>()) {
      for (JsonVariant group : value.as<JsonArray>())
        emitGroup(group);
    } else {
      emitGroup(value);
    }
    return writer.good();
  };

  for (; model && writer.good(); model = model->next())
  {
    if (hasArg && !server.hasArg(model->get_url()))
      continue;

    // Meter slots and parameters generate distinct codes. Keep one HTTP table.
    if (const String *title = model->valueTableTitle()) {
      root.clear();
      root["title"] = *title;
      root["href"] = "/#" + model->get_url();
      root["tpl"] = "table";
      if (root.overflowed()) return false;
      String header;
      serializeJson(root, header);
      if (header.length() != measureJson(root)) return false;
      if (hasValue) writer.write(',');
      writer.write(reinterpret_cast<const uint8_t *>(header.c_str()), header.length() - 1);
      const char start[] = ",\"data\":[";
      writer.write(reinterpret_cast<const uint8_t *>(start), sizeof(start)-1);
      bool first = true;
      for (size_t page = 0; writer.good(); ++page) {
        root.clear();
        if (!model->socketValuesPage(root, page)) break;
        if (root.overflowed()) return false;
        if (root.isNull()) continue;
        if (!first) writer.write(',');
        serializeJson(root, writer);
        first = false;
      }
      writer.write(']');
      writer.write('}');
      hasValue = true;
      continue;
    }

    String legacy = model->valStr();
    if (legacy != "")
    {
      root.clear();
      DeserializationError error = deserializeJson(root, legacy);
      if (error == DeserializationError::NoMemory) {
        // A legacy table can exceed the page buffer. Process one row at a time.
        const bool array = legacy.startsWith("[") && legacy.endsWith("]");
        const char *data = legacy.c_str() + (array ? 1 : 0);
        const char *end = legacy.c_str() + legacy.length() - (array ? 1 : 0);
        bool comma = hasValue;
        auto copyTo = [&](const char *stop) {
          if (comma) writer.write(',');
          comma = false;
          if (stop == data) return;
          writer.write(reinterpret_cast<const uint8_t *>(data), stop - data);
        };
        if (!validLegacyValues(legacy, [&](const char *row, size_t size) {
          if (deserializeJson(root, row, size)) return false;
          normalizeValueTree(root.as<JsonVariant>());
          if (root.overflowed()) return false;
          if (!valueTreeRemoveDuplicateCodes(root.as<JsonVariant>(), knownCodes)) return false;
          copyTo(row);
          serializeJson(root, writer);
          data = row + size;
          return writer.good();
        })) return false;
        copyTo(end);
        if (end > legacy.c_str() + (array ? 1 : 0)) hasValue = true;
      } else if (error || !emitValue(root.as<JsonVariant>())) {
        return false;
      }
      continue;
    }

    // Stream one module page at a time.  Large modules can split their value
    // tree into pages; empty pages/modules do not affect comma placement.
    for (size_t page = 0; writer.good(); page++) {
      root.clear();
      if (!model->socketValuesPage(root, page))
        break;
#if defined(ENABLE_UNIQUE_VALUE_PAGES) || (defined(MY_485_CUSTOM_MODBUS) && !defined(DISABLE_MY_485_CUSTOM_MODBUS))
      if (!emitValue(root.as<JsonVariant>(), model->uniqueValuesPage(page))) return false;
#else
      if (!emitValue(root.as<JsonVariant>())) return false;
#endif
    }
  }
  writer.flush();
  return writer.good();
}

bool valueTreeRemoveDuplicateCodes(JsonVariant value, ValueCodeBuffer &knownCodes)
{
  if (value.is<JsonObject>())
  {
    JsonObject object = value.as<JsonObject>();
    if (object.containsKey("code") && !knownCodes.add(object["code"].as<const char*>())) {
      if (knownCodes.full) return false;
      object.remove("code");
      object.remove("val");
    }
    for (JsonPair item : object)
      if (!valueTreeRemoveDuplicateCodes(item.value(), knownCodes)) return false;
  }
  else if (value.is<JsonArray>())
  {
    for (JsonVariant item : value.as<JsonArray>())
      if (!valueTreeRemoveDuplicateCodes(item, knownCodes)) return false;
  }
  return true;
}

// Keep the public values schema canonical even for legacy modules.  The
// websocket registry below is built from this same normalized tree.
void normalizeValueTree(JsonVariant value)
{
  if (value.is<JsonObject>())
  {
    JsonObject object = value.as<JsonObject>();
    if (object.containsKey("type"))
    {
      const char *raw = object["type"].as<const char *>();
      if (!raw || strstr(raw, ".didgi"))
      {
        String type = object["type"].as<String>();
        type.replace(".didgi", ".digital");
        object["type"] = type;
      }
    }
    if (object.containsKey("units") && !object.containsKey("unit"))
      object["unit"] = object["units"];
    if (object.containsKey("units"))
      object.remove("units");
    for (JsonPair item : object)
      normalizeValueTree(item.value());
  }
  else if (value.is<JsonArray>())
  {
    for (JsonVariant item : value.as<JsonArray>())
      normalizeValueTree(item);
  }
}

bool valueTreeHasCode(JsonVariantConst value, const String &code)
{
  if (value.is<JsonObjectConst>())
  {
    JsonObjectConst object = value.as<JsonObjectConst>();
    if (object["code"].as<String>() == code)
      return true;
    for (JsonPairConst item : object)
      if (valueTreeHasCode(item.value(), code)) return true;
  }
  else if (value.is<JsonArrayConst>())
  {
    for (JsonVariantConst item : value.as<JsonArrayConst>())
      if (valueTreeHasCode(item, code)) return true;
  }
  return false;
}

bool valueCodeRegistered(BaseModule *model, const String &code)
{
  if (code == "wifi" || code == "rssi" || code == "millis" || code == "network_priority")
    return true;
  for (; model; model = model->next())
  {
    DynamicJsonDocument root(webValuesCapacity);
    for (size_t page = 0;; page++) {
      root.clear();
      if (!model->socketValuesPage(root, page))
        break;
      normalizeValueTree(root.as<JsonVariant>());
      if (valueTreeHasCode(root.as<JsonVariantConst>(), code)) return true;
    }
  }
  return false;
}

void DataSet(BaseModule *model, const String &addr, const String &val_s, const String &addr08, byte j, uint32_t key)
{
  for (; model; model = model->next())
  {
    if (j != 255)
      model->dataIn(addr, val_s, addr08, j);
#ifdef LOCAL_ADDRESS_ID
    model->dataInSignal(addr, val_s, key);
#else
    model->dataIn(addr, val_s);
#endif
    wdtFeed();
  }
}

void DataSet(BaseModule *model, const String &addr, const String &val_s, const String &addr08, byte j)
{
  DataSet(model, addr, val_s, addr08, j, localRouteId(addr));
}

void DataSetStart(const String &addr, const String &val_s, const String &addr_str08, byte j, uint32_t key)
{
  if (!addr.length())
    return;
  updateLocalStore(addr, val_s, key);
  DataSet(_firstModel, addr, val_s, addr_str08, j, key);
}

void DataSetStart(const String &addr, const String &val_s, const String &addr_str08, byte j)
{
  DataSetStart(addr, val_s, addr_str08, j, localRouteId(addr));
}

void pub_value(String addr, byte j, String val, uint32_t key)
{
  const auto type = SignalAddress::route(addr);
  if (type == SignalAddress::Route::Unknown) return;
  addr = addr.substring(1);

#ifdef MQTT_CLIENT
  if (type == SignalAddress::Route::Mqtt)
  {
    mqtt_pub(j == 255 ? addr : addr + "/" + String(j), val);
    return;
  }
#endif

#ifdef NARODMON_CLIENT
  if (type == SignalAddress::Route::Narodmon)
  {
    narodmon_pub(j == 255 ? addr : addr + "/" + String(j), val);
    return;
  }
#endif

#ifdef MODULE2MODULE
  if (type == SignalAddress::Route::Module)
  {
    int i = addr.indexOf(":");
    if (i <= 0 || (size_t)i + 1 >= addr.length())
      return;
    String name = addr.substring(addr[0] == '/' ? 1 : 0, i);
    if (!name.length()) return;
    addr = 'l' + addr.substring(i + 1);
    BaseModule *model = _firstModel;
    while (model)
    {
      if (model->get_name() == name)
      {
        String addr08 = "";
        if (j == 255)
        {
          j = splitChannel(addr, '.', addr08);
        }
        else
        {
          addr08 = addr;
          addr += '.' + String(j);
        }
        if (j == 255)
        {
          model->dataIn(addr, val);
        }
        else
        {
          model->dataIn(addr, val, addr08, j);
        }
        return;
      }
      model = model->next();
    }
    return;
  }
#endif

  if (type == SignalAddress::Route::Local)
  {
    if (j != 255)
    {
      String str_p08 = addr + "." + String(j);
      ModelSetLocalStart(str_p08, val, addr, j);
    }
    else
    {
      if (key) ModelSetLocalStart(std::move(addr), std::move(val), key);
      else ModelSetLocalStart(std::move(addr), std::move(val));
    }
    return;
  }
}

void pub_value(String addr, byte j, String val)
{
  pub_value(std::move(addr), j, std::move(val), 0);
}

void pub_value(String addr, unsigned int val)
{
  pub_value(std::move(addr), 255, String(val));
  /*Serial.print("pub_value ");
  Serial.print(addr);
  Serial.print(" ");
  Serial.println(val);*/
}

void pub_value(String addr, String val)
{
  pub_value(std::move(addr), 255, std::move(val));
}

// Retained MQTT variant: for MQTT (m-prefix) addresses publishes with retain=true so
// HA/other subscribers get the last known value on reconnect. Falls back to pub_value
// for other address types.
void pub_value_retained(String addr, String val)
{
#ifdef MQTT_CLIENT
  if (addr.length() > 1 && addr.charAt(0) == 'm')
  {
    mqtt_pub_retained(addr.substring(1), std::move(val));
    return;
  }
#endif
  pub_value(std::move(addr), 255, std::move(val));
}
void pub_value_retained(String addr, double val) { pub_value_retained(std::move(addr), String(val)); }
void pub_value_retained(String addr, int val)    { pub_value_retained(std::move(addr), String(val)); }
void pub_value_retained(String addr, unsigned int val) { pub_value_retained(std::move(addr), String(val)); }
void pub_value_retained(String addr, unsigned char val) { pub_value_retained(std::move(addr), String(val)); }

void pub_value_t(String addr, unsigned int val)
{
  pub_value_t(std::move(addr), 255, String(val));
}
void pub_value_t(String addr, String val)
{
  pub_value_t(std::move(addr), 255, std::move(val));
}

#if defined(ESP32) && defined(TWO_CORE)
StaticSemaphore_t publicationMutexStorage;
SemaphoreHandle_t publicationMutex = xSemaphoreCreateMutexStatic(&publicationMutexStorage);

class PublicationLock {
public:
  PublicationLock() { xSemaphoreTake(publicationMutex, portMAX_DELAY); }
  ~PublicationLock() { xSemaphoreGive(publicationMutex); }
  PublicationLock(const PublicationLock &) = delete;
  PublicationLock &operator=(const PublicationLock &) = delete;
};
#else
class PublicationLock {};
#endif

#define PUB_VALUE_T_MAX 64
struct DeferredPublication {
  LocalRoute address;
  byte index;
  String value;
};
DeferredPublication deferredPublications[PUB_VALUE_T_MAX];
unsigned int deferredFirst = 0;
unsigned int deferredCount = 0;
#ifdef SYSTEM_STATUS
static uint32_t publicationQueueFull;
static uint32_t publicationAddressErrors;

static void recordPublicationAddressError() {
#ifdef ESP8266
  // The single-core local publication path already owns the state.
  ++publicationAddressErrors;
#else
  __atomic_add_fetch(&publicationAddressErrors, 1U, __ATOMIC_RELAXED);
#endif
}
#endif

void pub_value_t_send();

static void enqueuePublication(const String &addr, byte j, String val, uint32_t key, const SignalAddress *signal)
{
  if (signal ? signal->empty() : !addr.length()) return;
  for (;;) {
    {
      PublicationLock lock;
      for (unsigned int i = 0; i < deferredCount; i++) {
        auto &item = deferredPublications[(deferredFirst + i) % PUB_VALUE_T_MAX];
        if (item.index == j && (signal ? item.address.matches(*signal) : item.address.matches(key, addr))) {
          item.value = std::move(val);
          return;
        }
      }
      if (deferredCount < PUB_VALUE_T_MAX) {
        auto &item = deferredPublications[(deferredFirst + deferredCount) % PUB_VALUE_T_MAX];
        if (!(signal ? item.address.set(*signal) : item.address.set(key, addr))) {
#ifdef SYSTEM_STATUS
          recordPublicationAddressError();
#endif
          return;
        }
        item.index = j;
        item.value = std::move(val);
        deferredCount++;
        return;
      }
#ifdef SYSTEM_STATUS
      // Полная очередь вызывает досрочную отправку без потери записи.
      __atomic_store_n(&publicationQueueFull, publicationQueueFull + 1, __ATOMIC_RELAXED);
#endif
    }
    pub_value_t_send();
  }
}

void pub_value_t(String addr, byte j, String val)
{
  const uint32_t key = localRouteId(addr);
  enqueuePublication(addr, j, std::move(val), key, nullptr);
}

void pub_value_t(String addr, byte j, String val, uint32_t key)
{
  enqueuePublication(addr, j, std::move(val), key, nullptr);
}

void pub_signal_t(const SignalAddress &addr, String val)
{
  if (addr.route() == SignalAddress::Route::Unknown) return;
  if (!addr.localId()) {
    String text = addr.text();
    if (!text.length()) {
#ifdef SYSTEM_STATUS
      recordPublicationAddressError();
#endif
      return;
    }
    pub_value_t(std::move(text), 255, std::move(val));
    return;
  }
  // Полная очередь может вызвать другой модуль: сохраняем ID до вызова.
  const SignalAddress target(addr);
  enqueuePublication(String(), 255, std::move(val), target.localId(), &target);
}

void pub_value_t_send()
{
  for (unsigned int i = 0; i < PUB_VALUE_T_MAX; i++) {
    DeferredPublication item;
    {
      PublicationLock lock;
      if (deferredCount == 0)
        return;
      item = std::move(deferredPublications[deferredFirst]);
      deferredFirst = (deferredFirst + 1) % PUB_VALUE_T_MAX;
      deferredCount--;
    }

    // Publication can call other modules or queue another value.
    wdtFeed();
#ifdef LOCAL_ADDRESS_ID
    const uint32_t key = item.address.localId();
#ifndef COMPARE_LOCAL_ADDRESS
    if (key && item.index == 255) {
      ModelSetLocalStart(key, std::move(item.value));
      continue;
    }
#endif
    pub_value(item.address.take(), item.index, std::move(item.value), key);
#else
    pub_value(item.address.take(), item.index, std::move(item.value));
#endif
  }
}

#ifdef MQTT_CLIENT
void mqttRefreshTopics()
{
  static bool retry = false;
  static uint32_t failedAt;
  if (retry && millis() - failedAt < 1000) return;
  if (!mqttTakeTopicsRequest()) return;
  MqttTopicSet *topics = new (std::nothrow) MqttTopicSet;
  if (topics) {
    for (BaseModule *model = _firstModel; model && topics->good(); model = model->next())
      model->collectMqtt(*topics);
    if (topics->good()) {
      mqttSubmitTopics(topics);
      retry = false;
      return;
    }
  }
  delete topics;
  retry = true;
  failedAt = millis();
  mqttRequestTopics();
  to_debug(2, "MQTT topic collection failed");
}
#endif

void loopInitAddrArhive(BaseModule *model)
{
  for (; model; model = model->next())
    model->initAddrArhive();
}

LocalRoute localAddrBase[localAddrMaxCnt];
String localValueBase[localAddrMaxCnt];
int localValueCnt = 0;

void startInitAddrArhive()
{
  loopInitAddrArhive(_firstModel);
}

int arhiveGetId(const String &addr, uint32_t key)
{
  for (int i = 0; i < localValueCnt; i++)
  {
    if (localAddrBase[i].matches(key, addr))
    {
      return i;
    }
  }
  return -1;
}

int arhiveGetId(const String &addr) {
  return arhiveGetId(addr, localRouteId(addr));
}

void addAddrArhive(String addr, bool onLoad, String value)
{
  PublicationLock lock;
  // Serial.print("-- addAddrArhive ");
  // Serial.println(addr);
  const uint32_t key = localRouteId(addr);
  if (arhiveGetId(addr, key) == -1)
  {
    if (localValueCnt == localAddrMaxCnt)
    {
      to_debug(3, "Loacal store full!!!");
      return;
    } // Serial.print("-- add ");
    // Serial.println(addr);
    if (!localAddrBase[localValueCnt].set(key, addr)) return;
    localValueBase[localValueCnt] = value;
    localValueCnt++;
  }
}

String getAddrArhive(String addr)
{
  PublicationLock lock;
  int i = arhiveGetId(addr);
  if (i < 0)
  {
    return "-";
  }
  return localValueBase[i];
}

void updateLocalStore(const String &addr, const String &val, uint32_t key)
{
  PublicationLock lock;
  int i = arhiveGetId(addr, key);
  if (i >= 0)
    localValueBase[i] = val;
}

void updateLocalStore(String addr, String val)
{
  updateLocalStore(addr, val, localRouteId(addr));
}

/*
void startInitAddrArhive(){
  #ifdef ESP32
    File dir = FileFS.open("/tmp");
  #else
    Dir dir = FileFS.openDir("/tmp/");
  #endif
  while_dir(){
    #ifdef ESP32
      FileFS.remove("/tmp/" + (String)file.name());
    #else
      FileFS.remove(dir.fileName());
    #endif
    #ifdef ESP32
      file = dir.openNextFile();
    #endif
  }

  loopInitAddrArhive(_firstModel);

  #ifdef ESP32
    dir = FileFS.open("/addr");
  #else
    dir = FileFS.openDir("/addr/");
  #endif
  while_dir_(){
    #ifdef ESP32
      FileFS.rename("/addr/" + (String)file.name(), "/tmp/" + (String)file.name());
    #else
      String file_name = dir.fileName();
      file_name.replace("/addr/","/tmp/");
      FileFS.rename(dir.fileName(),file_name);
    #endif
    #ifdef ESP32
      file = dir.openNextFile();
    #endif
  }

  Serial.println("Saved addr:");
  String out=config.name+"\n";
  #ifdef ESP32
    dir = FileFS.open("/tmp");
  #else
    dir = FileFS.openDir("/tmp");
  #endif
  while_dir_(){
    #ifdef ESP32
      String filename = (String)dir.name();
      FileFS.rename("/tmp/" + (String)file.name(), "/addr/" + (String)file.name());
    #else
      String filename = dir.fileName();
      filename.replace("/tmp/","/addr/");
      FileFS.rename(dir.fileName(), filename);
    #endif
    Serial.print("* ");
    Serial.println(filename);
    #ifdef ESP32
      file = dir.openNextFile();
    #endif
  }
}

void addAddrArhive(String addr,bool onLoad, String value){
  String p = "/addr/";
  if(onLoad){
    if(FileFS.exists("/addr/"+addr)){
      FileFS.rename("/addr/"+addr, "/tmp/"+addr);
      return;
    }
    p = "/tmp/";
  }if(!FileFS.exists(p+addr)){
    File file = FileFS.open(p+addr, "w");
    file.print(value);
    file.close();
  }
}

String getAddrArhive(String addr){
  if(!FileFS.exists("/addr/"+addr)){
    return "-";
  }String data="";
  File f = FileFS.open("/addr/"+addr, "r");
  while (f.available()){
    data += char(f.read());
  }f.close();
  return data;
}
/**/

float getAddrArhiveF(String addr)
{
  String v = getAddrArhive(addr);
  return StringToFloat(v);
}
