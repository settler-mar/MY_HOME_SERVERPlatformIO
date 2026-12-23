class BaseModule
{
public:
  virtual void loop() {}; // для обычных задач
  virtual void loopFast() {};
  virtual void loopSecond() {};
  virtual void haDiscovery(bool remove) {};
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
  virtual String valStr() { return ""; };
  virtual void mqttIn(String, String, byte, String){};

  virtual void dataIn(String, String){};
  virtual void dataIn(String, String, String, byte){};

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

#if defined(ESP32) && defined(SYSTEM_STATUS) && defined(ENABLE_MODULE_TIMING)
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
    buffer[used++] = byte;
    if (used == sizeof(buffer)) flush();
    return 1;
  }

  using Print::write;

  size_t write(const uint8_t *data, size_t size)
  {
    size_t remaining = size;
    while (remaining && open)
    {
      const size_t count = min(remaining, sizeof(buffer) - used);
      memcpy(buffer + used, data, count);
      used += count;
      data += count;
      remaining -= count;
      if (used == sizeof(buffer)) flush();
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
      server.sendContent(reinterpret_cast<const char *>(buffer), used);
      used = 0;
    }
  }

private:
#ifdef ESP32
  uint8_t buffer[1024];
#else
  uint8_t buffer[128];
#endif
  size_t used = 0;
  bool open = true;
};

bool sendValModelResponse(BaseModule *model, bool hasArg, bool &hasValue, JsonDocument &root, String *knownCodes)
{
  uint16_t knownCodeCount = 0;
  ValueResponseWriter writer;

  auto emitValue = [&](JsonVariant value) {
    normalizeValueTree(value);
    valueTreeRemoveDuplicateCodes(value, knownCodes, knownCodeCount);
    if (value.isNull())
      return;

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
  };

  for (; model && writer.good(); model = model->next())
  {
    if (hasArg && !server.hasArg(model->get_url()))
      continue;

    String legacy = model->valStr();
    if (legacy != "")
    {
      root.clear();
      if (deserializeJson(root, legacy))
      {
        // Preserve the legacy response if its JSON cannot be normalized.
        const bool array = legacy.startsWith("[") && legacy.endsWith("]");
        const char *data = legacy.c_str() + (array ? 1 : 0);
        const size_t length = legacy.length() - (array ? 2 : 0);
        if (length && !(length == 4 && memcmp(data, "null", 4) == 0)) {
          if (hasValue) writer.write(',');
          writer.write(reinterpret_cast<const uint8_t *>(data), length);
          hasValue = true;
        }
      } else {
        emitValue(root.as<JsonVariant>());
      }
      continue;
    }

    // Stream one module page at a time.  Large modules can split their value
    // tree into pages; empty pages/modules do not affect comma placement.
    for (size_t page = 0; writer.good(); page++) {
      root.clear();
      if (!model->socketValuesPage(root, page))
        break;
      emitValue(root.as<JsonVariant>());
    }
  }
  writer.flush();
  return writer.good();
}

void valueTreeRemoveDuplicateCodes(JsonVariant value, String *knownCodes,
                                   uint16_t &knownCodeCount)
{
  if (value.is<JsonObject>())
  {
    JsonObject object = value.as<JsonObject>();
    if (object.containsKey("code"))
    {
      String code = object["code"].as<String>();
      for (uint16_t i = 0; i < knownCodeCount; i++)
        if (knownCodes[i] == code) {
          object.remove("code");
          object.remove("val");
          return;
        }
      if (knownCodeCount < 256)
        knownCodes[knownCodeCount++] = code;
    }
    for (JsonPair item : object)
      valueTreeRemoveDuplicateCodes(item.value(), knownCodes, knownCodeCount);
  }
  else if (value.is<JsonArray>())
    for (JsonVariant item : value.as<JsonArray>())
      valueTreeRemoveDuplicateCodes(item, knownCodes, knownCodeCount);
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

void DataSet(BaseModule *model, const String &addr, const String &val_s, const String &addr08, byte j)
{
  for (; model; model = model->next())
  {
    if (j != 255)
      model->dataIn(addr, val_s, addr08, j);
    model->dataIn(addr, val_s);
    wdtFeed();
  }
}

void DataSetStart(const String &addr, const String &val_s, const String &addr_str08, byte j)
{
  if (!addr.length())
    return;
  updateLocalStore(addr, val_s);
  DataSet(_firstModel, addr, val_s, addr_str08, j);
}

void pub_value(String addr, byte j, String val)
{
  String type = addr.substring(0, 1);
  addr = addr.substring(1);
  if (addr == "")
    return;

  String addrF = (j == 255) ? addr : addr + "/" + String(j);

#ifdef MQTT_CLIENT
  if (type == "m")
  {
    mqtt_pub(addrF, val);
    return;
  }
#endif

#ifdef NARODMON_CLIENT
  if (type == "n")
  {
    narodmon_pub(addrF, val);
    return;
  }
#endif

#ifdef MODULE2MODULE
  if (type == "e")
  {
    byte i = addr.indexOf(":");
    if (i < 5)
      return;
    String name = addr.substring(1, i);
    addr = 'l' + addr.substring(i + 1);
    BaseModule *model = _firstModel;
    while (model)
    {
      if (model->get_name() == name)
      {
        String addr08 = "";
        if (j == 255)
        {
          j = addr.lastIndexOf(".");

          if (j > 0 && addr.length() - 4 < j)
          { // что б ограничить 2-мя знаками
            addr08 = addr.substring(0, j);
            j = StringToInt(addr.substring(j + 1));
          }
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

  if (type == "l")
  {
    if (j != 255)
    {
      String str_p08 = addr + "." + String(j);
      ModelSetLocalStart(addr, val, str_p08, j);
    }
    else
    {
      ModelSetLocalStart(addr, val);
    }
    return;
  }
}

void pub_value(String addr, unsigned int val)
{
  pub_value(addr, 255, String(val));
  /*Serial.print("pub_value ");
  Serial.print(addr);
  Serial.print(" ");
  Serial.println(val);*/
}

void pub_value(String addr, String val)
{
  pub_value(addr, 255, val);
}

// Retained MQTT variant: for MQTT (m-prefix) addresses publishes with retain=true so
// HA/other subscribers get the last known value on reconnect. Falls back to pub_value
// for other address types.
void pub_value_retained(String addr, String val)
{
#ifdef MQTT_CLIENT
  if (addr.length() > 1 && addr.charAt(0) == 'm')
  {
    mqtt_pub_retained(addr.substring(1), val);
    return;
  }
#endif
  pub_value(addr, 255, val);
}
void pub_value_retained(String addr, double val) { pub_value_retained(addr, String(val)); }
void pub_value_retained(String addr, int val)    { pub_value_retained(addr, String(val)); }
void pub_value_retained(String addr, unsigned int val) { pub_value_retained(addr, String(val)); }
void pub_value_retained(String addr, unsigned char val) { pub_value_retained(addr, String(val)); }

void pub_value_t(String addr, unsigned int val)
{
  pub_value_t(addr, 255, String(val));
}
void pub_value_t(String addr, String val)
{
  pub_value_t(addr, 255, val);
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
  String address;
  byte index;
  String value;
};
DeferredPublication deferredPublications[PUB_VALUE_T_MAX];
unsigned int deferredFirst = 0;
unsigned int deferredCount = 0;
#ifdef SYSTEM_STATUS
static uint32_t publicationQueueFull;
#endif

void pub_value_t_send();

void pub_value_t(String addr, byte j, String val)
{
  for (;;) {
    {
      PublicationLock lock;
      for (unsigned int i = 0; i < deferredCount; i++) {
        auto &item = deferredPublications[(deferredFirst + i) % PUB_VALUE_T_MAX];
        if (item.index == j && item.address == addr) {
          item.value = std::move(val);
          return;
        }
      }
      if (deferredCount < PUB_VALUE_T_MAX) {
        auto &item = deferredPublications[(deferredFirst + deferredCount) % PUB_VALUE_T_MAX];
        item.address = std::move(addr);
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
    pub_value(std::move(item.address), item.index, std::move(item.value));
  }
}

void subscribe_value(String addr)
{
  String type = addr.substring(0, 1);
  addr = addr.substring(1);
  if (addr == "")
    return;

#ifdef MQTT_CLIENT
  if (type == "m")
  {
    mqtt_add_out(addr);
    return;
  }
#endif

  if (type == "l")
  {
    return;
  }
}

void loopInitAddrArhive(BaseModule *model)
{
  for (; model; model = model->next())
    model->initAddrArhive();
}

String localAddrBase[localAddrMaxCnt];
String localValueBase[localAddrMaxCnt];
int localValueCnt = 0;

void startInitAddrArhive()
{
  loopInitAddrArhive(_firstModel);
}

int arhiveGetId(String addr)
{
  for (int i = 0; i < localValueCnt; i++)
  {
    if (localAddrBase[i] == addr)
    {
      return i;
    }
  }
  return -1;
}

void addAddrArhive(String addr, bool onLoad, String value)
{
  PublicationLock lock;
  // Serial.print("-- addAddrArhive ");
  // Serial.println(addr);
  if (arhiveGetId(addr) == -1)
  {
    if (localValueCnt == localAddrMaxCnt)
    {
      to_debug(3, "Loacal store full!!!");
      return;
    } // Serial.print("-- add ");
    // Serial.println(addr);
    localAddrBase[localValueCnt] = addr;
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

void updateLocalStore(String addr, String val)
{
  PublicationLock lock;
  int i = arhiveGetId(addr);
  if (i >= 0)
  {
    localValueBase[i] = val;
  }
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
