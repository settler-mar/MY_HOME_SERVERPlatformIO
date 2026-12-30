
/**
 * one-wire module.
 *
 * Dependencies: ONE_WIRE_NAME
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <memory>
#include <new>

class oneWireModel : public BaseModule {
public:
  oneWireModel(uint8_t pin_, String name_ = "1-WIRE");
  void loop();
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    for (auto *ow = _firstOWModel; ow; ow = ow->next())
      if (ow->available()) ow->collectMqtt(out);
  }
#endif
  void startDevices() {
    for (auto *ow = _firstOWModel; ow; ow = ow->next())
      if (ow->available()) ow->startDevice();
  }
  bool config_http(String url);
  void val(JsonDocument& root);
  void addrIn(String, String, String, byte);
  void mqttIn(String, String, byte, String);

private:
  void loop(OWModule*);
  void val(JsonDocument&, OWModule*);
  void addrIn(OWModule*, String, String, String, byte);
  void mqttIn(OWModule*, String, String, byte, String);

  bool deviceTest(byte*);
  boolean configJson(String, String);
  boolean configJson(String);
  void init();
  void addOW_device(OWModule*, bool);
  bool incomplete = false;
  void addOW(byte* addr, JsonVariant& config);
  OWModule* createOW(byte* addr, JsonVariant& config);
  static const char* familyPage(byte family);
  static bool readLine(File& file, String& line);
  static bool readRom(JsonVariantConst row, byte* addr);
  static bool parseRom(const String& text, byte* addr);
  bool loadRow(byte* addr, DynamicJsonDocument& row, String& original);
  bool transferParams(File& source, File& target, byte* addr, const String& original,
                      const String& replacement, bool verify);
  bool saveParams(byte* addr, const String& original, const String& replacement);

  void calculate_temp();

  void config_http_main();
  int configureDevice(const String& url);
  void dsItem(byte*, JsonVariant&);
  OneWire ds;

  String baseJson = "/pages_base/";
  uint8_t pin;
  String ow_id;

  OWModule* _firstOWModel = nullptr;
  OWModule* _lastOWModel = nullptr;
  OWModule* find(byte*, OWModule*);

  SignalAddress mqtt;
};

OWModule* oneWireModel::find(byte* addr, OWModule* ow) {
  if (!ow)
    return ow;
  if (ow->is_this(addr))
    return ow;
  return find(addr, ow->next());
}

const char* oneWireModel::familyPage(byte family) {
  switch (family) {
  case 0x10:
  case 0x28:
  case 0x22: return "/ds1820";
  case 0x12: return "/ds2406";
  case 0x29: return "/ds2408";
  case 0x85: return "/ds2413";
  case 0x20: return "/ds2450";
  default: return nullptr;
  }
}

bool oneWireModel::parseRom(const String& text, byte* addr) {
  if (text.length() != 23) return false;
  for (byte i = 0; i < 8; i++) {
    if (i && text[i * 3 - 1] != '-') return false;
    addr[i] = 0;
    for (byte j = 0; j < 2; j++) {
      char c = text[i * 3 + j];
      byte n;
      if (c >= '0' && c <= '9') n = c - '0';
      else if (c >= 'a' && c <= 'f') n = c - 'a' + 10;
      else if (c >= 'A' && c <= 'F') n = c - 'A' + 10;
      else return false;
      addr[i] = (addr[i] << 4) | n;
    }
  }
  return OneWire::crc8(addr, 7) == addr[7];
}

bool oneWireModel::readRom(JsonVariantConst row, byte* addr) {
  if (!row.is<JsonObjectConst>() || !row["addr"].is<JsonArrayConst>() || row["addr"].size() != 8)
    return false;
  for (byte i = 0; i < 8; i++) {
    if (!row["addr"][i].is<byte>()) return false;
    addr[i] = row["addr"][i].as<byte>();
  }
  return OneWire::crc8(addr, 7) == addr[7];
}

// Retain the exact original line, including its line ending.
bool oneWireModel::readLine(File& file, String& line) {
  line = "";
  char buffer[64];
  size_t used = 0, total = 0;
  while (file.available()) {
    int value = file.read();
    if (value < 0 || ++total > 4096) return false;
    buffer[used++] = value;
    if (used == sizeof(buffer) || value == '\n') {
      if (!line.concat(buffer, used)) return false;
      used = 0;
    }
    if (value == '\n') break;
  }
  return (!used || line.concat(buffer, used)) && line.length() == total && total != 0;
}

bool oneWireModel::loadRow(byte* addr, DynamicJsonDocument& row, String& original) {
  const String path = "/config/" + url + ".jsonl";
  if (!FileFS.exists(path)) return true;
  File file = FileFS.open(path, "r");
  if (!file) return false;
  DynamicJsonDocument current(2048);
  String line;
  while (file.available()) {
    byte rom[8];
    if (!readLine(file, line) || !SignalStore::read(current, line) ||
        !readRom(current.as<JsonVariantConst>(), rom) || !familyPage(rom[0])) return false;
    if (memcmp(addr, rom, 8)) continue;
    if (original.length()) return false;
    original = line;
    if (original != line || !row.set(current)) return false;
  }
  return true;
}

// Compare the full replacement stream on the second pass, not just the ROM.
static bool owWriteLine(File& file, const String& line, bool verify) {
  if (!verify)
    return file.write((const uint8_t*)line.c_str(), line.length()) == line.length();
  char buffer[64];
  for (size_t i = 0; i < line.length();) {
    size_t count = line.length() - i;
    if (count > sizeof(buffer)) count = sizeof(buffer);
    if (file.readBytes(buffer, count) != count || memcmp(line.c_str() + i, buffer, count)) return false;
    i += count;
  }
  return true;
}

bool oneWireModel::transferParams(File& source, File& target, byte* addr,
                                  const String& original, const String& replacement, bool verify) {
  DynamicJsonDocument row(2048);
  String line;
  bool found = false, newline = true;
  while (source && source.available()) {
    byte rom[8];
    if (!readLine(source, line) || !SignalStore::read(row, line) ||
        !readRom(row.as<JsonVariantConst>(), rom) || !familyPage(rom[0])) return false;
    const bool same = !memcmp(rom, addr, 8);
    if (same) {
      if (found || !original.length() || line != original) return false;
      found = true;
    }
    const String& out = same ? replacement : line;
    if (!owWriteLine(target, out, verify)) return false;
    newline = out[out.length() - 1] == '\n';
  }
  if (original.length()) {
    if (!found) return false;
  } else {
    if (!newline && !owWriteLine(target, "\n", verify)) return false;
    if (!owWriteLine(target, replacement, verify)) return false;
  }
  return !verify || !target.available();
}

bool oneWireModel::saveParams(byte* addr, const String& original, const String& replacement) {
  const String path = "/config/" + url + ".jsonl";
  const String temp = path + ".tmp";
  if (temp.length() != path.length() + 4) return false;
  const bool existed = FileFS.exists(path);
  File source = FileFS.open(path, "r");
  if (existed && !source) return false;
  File target = FileFS.open(temp, "w");
  if (!target) return false;
  bool ok = transferParams(source, target, addr, original, replacement, false);
  target.flush();
  target.close();
  source.close();
  if (ok) {
    source = FileFS.open(path, "r");
    target = FileFS.open(temp, "r");
    ok = (!existed || source) && target && FileFS.exists(path) == existed &&
         transferParams(source, target, addr, original, replacement, true);
    source.close();
    target.close();
  }
  if (ok && FileFS.rename(temp, path)) return true;
  FileFS.remove(temp);
  return false;
}

void oneWireModel::addOW_device(OWModule* model, bool connected) {
  model->registerPort(connected);
  if (model->ambiguous()) to_debug(3, "OneWire port conflict", url);
  if (!_lastOWModel) {
    _firstOWModel = model;
    _lastOWModel = model;
  }
  else {
    _lastOWModel->next(model);
    _lastOWModel = model;
  }
  mqttRequestTopics();
}

bool oneWireModel::deviceTest(byte* addr_) {
  byte addr[8];
  ds.reset_search();
  unsigned matches = 0;
  while (ds.search(addr))
    if (!memcmp(addr, addr_, 8)) ++matches;
  ds.reset_search();
  return matches == 1;
}

OWModule* oneWireModel::createOW(byte* addr, JsonVariant& config_) {
  switch (addr[0]) {
  case 0x10:
  case 0x28:
  case 0x22: return new (std::nothrow) ds18b20(ds, addr, config_);
  case 0x85:
  case 0x29:
  case 0x12: return new (std::nothrow) ds2408(ds, addr, config_);
  case 0x20: return new (std::nothrow) ds2450(ds, addr, config_);
  default: return nullptr;
  }
}

void oneWireModel::addOW(byte* addr, JsonVariant& config_) {
  const bool connected = deviceTest(addr);
  auto *model = createOW(addr, config_);
  if (!model || !model->validSettings()) {
    delete model;
    incomplete = true;
    return;
  }
  if (!connected) incomplete = true;
  addOW_device(model, connected);
}

boolean oneWireModel::configJson(String file, String url) {
  DynamicJsonDocument root(4096);
  if (!loadJsonFile(baseJson + file + ".json", root) || !root.is<JsonObject>() ||
      !root["title"].set(name) || !root["url"].set("/" + url) ||
      !saveJsonFileAtomic("/pages/" + url + ".json", root, StoragePages)) {
    to_debug(3, "Failed to write OneWire page", url);
    return false;
  }
  return true;
}

boolean oneWireModel::configJson(String file) {
  return configJson(file, file);
}

void oneWireModel::init() {
  configJson("one-wire", "one-wire-" + String(pin));
  configJson("ds1820");
  configJson("ds2406");
  configJson("ds2408");
  configJson("ds2413");
  configJson("ds2450");

  DynamicJsonDocument root(2048);
  File configFile = FileFS.open("/config/" + url + ".jsonl", "r");
  if (!configFile) {
    incomplete = FileFS.exists("/config/" + url + ".jsonl");
    to_debug(3, "Failed to open ds file for reading");
    return;
  }

  while (configFile.available()) {
    String line;
    byte addr[8];
    if (!readLine(configFile, line)) {
      incomplete = true;
      break;
    }
    if (!SignalStore::read(root, line) || !readRom(root.as<JsonVariantConst>(), addr) ||
        !familyPage(addr[0])) {
      incomplete = true;
      to_debug(3, "Failed to read OneWire config");
      continue;
    }
    JsonVariant row = root.as<JsonVariant>();
    addOW(addr, row);
  }
  configFile.close();
}

oneWireModel::oneWireModel(uint8_t pin_, String name_) : ds(pin_) {
  name = name_;
  pin = pin_;
  url = "one-wire-" + String(pin);
  ow_id = "&pin=" + String(pin);
  init();
}

void oneWireModel::dsItem(byte* addr, JsonVariant& itemJson) {
  auto *owner = find(addr, _firstOWModel);
  if (owner && owner->ambiguous()) itemJson["err"] = "OneWire port conflict.";
  String code = PrintBytes(addr, 8);
  String href;
  itemJson["code"] = code;
  itemJson["code_sm"] = PrintBytes(addr, 6, 8);
  ;
  switch (addr[0]) {
  case 0x01:
    itemJson["href"] = false;
    itemJson["type"] = "DS1990";
    return;
  case 0x10:
    href = "#ds1820:code=";
    href += code + ow_id;
    itemJson["href"] = href;
    itemJson["type"] = "DS18S20";
    return;
  case 0x12:
    href = "#ds2406:code=";
    href += code + ow_id;
    itemJson["href"] = href;
    itemJson["type"] = "DS2406";
    return;
  case 0x28:
    href = "#ds1820:code=";
    href += code + ow_id;
    itemJson["href"] = href;
    itemJson["type"] = "DS18B20";
    return;
  case 0x22:
    href = "#ds1820:code=";
    href += code + ow_id;
    itemJson["href"] = href;
    itemJson["type"] = "DS1822";
    return;
  case 0x29:
    href = "#ds2408:code=";
    href += code + ow_id;
    itemJson["href"] = href;
    itemJson["type"] = "DS2408";
    return;
  case 0x85:
    href = "#ds2413:code=";
    href += code + ow_id;
    itemJson["href"] = href;
    itemJson["type"] = "DS2413";
    return;
  case 0x26:
    itemJson["href"] = false;
    itemJson["type"] = "DS2438";
    return;
  case 0x20:
    href = "#ds2450:code=";
    href += code + ow_id;
    itemJson["href"] = href;
    itemJson["type"] = "DS2450";
    return;
  default:
    itemJson["href"] = false;
    itemJson["type"] = "DS****";
  }return;
}

void oneWireModel::config_http_main() {
  byte addr[8];
  String href;
  boolean has_ws = false;

  DynamicJsonDocument outArray(2048);
  //Serial.println("config_http_main");

  ds.reset_search();
  while (ds.search(addr)) {
    if (OneWire::crc8(addr, 7) != addr[7]) {
      Serial.print("CRC is not valid!\n");
    }
    else {
      has_ws = true;
      String t = String(PrintBytes(addr, 8));
      to_debug(3, t);
      JsonVariant itemJson = outArray.createNestedObject();
      dsItem(addr, itemJson);
    }
  }
  ds.reset_search();
  if (!has_ws) {
    server.send(200, "text/html", "[]");
    return;
  }
  String out;
  const size_t expected = measureJson(outArray);
  if (outArray.overflowed() || serializeJson(outArray, out) != expected || out.length() != expected) {
    server.send(500, "application/json", "{\"err\":\"OneWire discovery response incomplete.\"}");
    return;
  }
  server.send(200, "text/html", out);
}

bool oneWireModel::config_http(String url_) {
  if (url_ == "/" + url) {
    if (server.method() == HTTP_GET) config_http_main();
    else server.send(405, "application/json", "{\"err\":\"Use GET for discovery.\"}");
    return true;
  }

  if (url_ != "/ds1820" && url_ != "/ds2406" && url_ != "/ds2408" &&
      url_ != "/ds2413" && url_ != "/ds2450") return false;
  if (!server.hasArg("pin") || server.arg("pin") != String(pin)) return false;
  const int status = configureDevice(url_);
  if (status != 200)
    server.send(status, "application/json", "{\"err\":\"OneWire request failed.\"}");
  return true;
}

int oneWireModel::configureDevice(const String& url_) {
  String text;
  bool present;
  byte addr[8];
  if (!owArg("pin", text, present) || !present ||
      !owArg("code", text, present) || !present || !parseRom(text, addr)) return 400;
  const char* family = familyPage(addr[0]);
  if (!family || url_ != family) return 400;
  if (incomplete || !deviceTest(addr)) return 409;
  OWModule* el = find(addr, _firstOWModel);
  if (el && !el->available()) return 409;
  const bool registration = !el;
  const bool update = server.method() == HTTP_POST;
  if (!update && server.method() != HTTP_GET) return 405;
  if (update) {
    if (!owArg("id", text, present) || !present || (text != "0" && text != "1")) return 400;
    if ((text == "0") != registration) return 409;
  }

  std::unique_ptr<OWModule> pending;
  DynamicJsonDocument stored(update || registration ? 2048 : 0);
  String original;
  if (registration) {
    JsonVariant defaults = stored.to<JsonVariant>();
    defaults.to<JsonObject>();
    // A new device has no assigned external route.
    defaults["mqtt"] = "";
    pending.reset(createOW(addr, defaults));
    if (!pending || !pending->validSettings()) return 500;
    if (!pending->portAvailable()) return 409;
    el = pending.get();
  }

  DynamicJsonDocument reply(2048);
  JsonVariant result = reply.to<JsonVariant>();
  result.to<JsonObject>();
  dsItem(addr, result);
  result["pin"] = pin;
  result["id"] = registration && !update ? 0 : 1;
  if (!el->configParams(result)) return 500;

  if (update) {
    stored.clear();
    if (!loadRow(addr, stored, original) || (original.length() == 0) != registration) return 409;
    if (registration) stored.to<JsonObject>();
    JsonVariant row = stored.as<JsonVariant>();
    // A stale or truncated publication route must not be replaced by a settings save.
    if (row.containsKey("mqtt")) {
      JsonString old = row["mqtt"].as<JsonString>();
      JsonString current = result["mqtt"].as<JsonString>();
      if (!old.c_str() || !current.c_str() || old.size() != current.size() ||
          memcmp(old.c_str(), current.c_str(), old.size())) return 409;
    }
    el->getAddr(row);
    if (!el->configParams(row, 0)) return 500;
    if (!owArg("mqtt", text, present) || (present && text != row["mqtt"].as<String>())) return 400;
    bool changed = registration;
    const bool allInputs = row["role"] == 255;
    if (!el->stageParams(row, result, changed)) return 400;
    if (stored.overflowed() || reply.overflowed()) return 500;

    String out;
    const size_t expected = measureJson(reply);
    if (serializeJson(reply, out) != expected || out.length() != expected) return 500;
    if (changed) {
      String replacement;
      if (!SignalStore::prepare(stored, replacement) || replacement.length() > 4094 ||
          !replacement.concat("\r\n", 2)) return 500;
      if (!saveParams(addr, original, replacement)) return 500;
      el->applyParams(row);
      if (registration) {
        addOW_device(pending.release(), true);
        el->startDevice();
      } else if (allInputs != (row["role"] == 255)) mqttRequestTopics();
    }
    server.send(200, "text/html", out);
    return 200;
  }
  String out;
  const size_t expected = measureJson(reply);
  if (reply.overflowed() || serializeJson(reply, out) != expected || out.length() != expected) return 500;
  server.send(200, "text/html", out);
  return 200;
}

void oneWireModel::addrIn(String addr, String val, String addr08, byte j) {
  addrIn(_firstOWModel, addr, val, addr08, j);
}

void oneWireModel::addrIn(OWModule* ow, String addr, String val, String addr08, byte j) {
  if (!ow)
    return;
  if (ow->available()) ow->addrIn(addr, val, addr08, j);

  addrIn(ow->next(), addr, val, addr08, j);
}

void oneWireModel::mqttIn(String mqtt_full, String mqtt08, byte j, String val_s) {
  mqttIn(_firstOWModel, mqtt_full, mqtt08, j, val_s);
}
void oneWireModel::mqttIn(OWModule* ow, String mqtt_full, String mqtt08, byte j, String val_s) {
  if (!ow)
    return;
  if (ow->available()) ow->mqttIn(mqtt_full, mqtt08, j, val_s);

  mqttIn(ow->next(), mqtt_full, mqtt08, j, val_s);
}

void oneWireModel::calculate_temp() {
  ds.reset();
  ds.write(0xCC); //обращаюсь ко всем
  ds.write(0x44); // start conversion, with parasite power on at the end
  delay(200);
}

void oneWireModel::loop(OWModule* ow) {
  if (!ow)
    return;
  if (ow->available()) ow->loop();
  loop(ow->next());
}

void oneWireModel::loop() {
  const uint32_t temp_period = t_sec % (3 * T_PERIOD);
  if (temp_period == 0)
    calculate_temp();
  loop(_firstOWModel);
}

void oneWireModel::val(JsonDocument& array, OWModule* ow) {
  if (!ow)
    return;

  if (!ow->available()) {
    val(array, ow->next());
    return;
  }
  JsonVariant data = array.createNestedObject();
  dsItem(ow->getAddr(), data);

  data["title"] = data["type"].as<String>() + " (" + data["code_sm"].as<String>() + ")";
  data.remove("code");
  data.remove("type");
  data.remove("code_sm");
  ow->val(data);
  val(array, ow->next());
}

void oneWireModel::val(JsonDocument& root) {
  val(root, _firstOWModel);
}

void oneWireModel_init() {
  constexpr uint8_t OW_PINS[] = ONE_WIRE_PORT;
#ifdef ONE_WIRE_NAME
  const String NAME_[] = ONE_WIRE_NAME;
#endif

  constexpr int cnt = COUNT(OW_PINS);
  oneWireModel *buses[cnt];
  for (int i = 0; i < cnt; i++) {
#ifdef ONE_WIRE_NAME
    buses[i] = new oneWireModel(OW_PINS[i], NAME_[i]);
#else
    buses[i] = new oneWireModel(OW_PINS[i]);
#endif
    addModel(buses[i]);
  }
  for (auto *bus : buses) bus->startDevices();
}
