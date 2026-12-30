
/**
 * tm1637 module.  TM1637 4-digit 7-segment display.
 *
 * Parameters:
 *   TM1637_NAME                  — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <TM1637Display.h>

class TM1637 : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    if (!settingsInvalid) out.add(addr);
  }
#endif
  TM1637(uint8_t pinClk, uint8_t pinDIO, String name_ = "tm1637");
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  TM1637Display tm1637 = TM1637Display();

  void load();
  int applySettings(JsonDocument& root, bool save, String* out = nullptr);
  bool settingsResponse(const SignalAddress& address, byte brightness, bool update, String& out);
  void init();
  void configJson();
  String url;

  SignalAddress addr;
  byte br;
  float level;
};

void TM1637::configJson() {
  DynamicJsonDocument JSON(1280);
  if (!loadJsonFile("/pages_base/tm1637.json", JSON) || !JSON.is<JsonObject>())
    return;
  JSON["title"] = name;
  JSON["url"] = "/" + url;
  saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages);
}

void TM1637::load() {
  br = 0x2F;
  addr.clear();
  level = 0;

  DynamicJsonDocument root(1024);
  const String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200)
    return;
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (settingsInvalid)
    to_debug(3, "Invalid TM1637 settings", "External address disabled");
}

int TM1637::applySettings(JsonDocument& root, bool save, String* out) {
  if (!root.is<JsonObject>()) return 400;
  SignalAddress nextAddr;
  if (root.containsKey("addr")) {
    JsonString text = root["addr"].as<JsonString>();
    if (text.isNull() || strlen(text.c_str()) != text.size()) return 400;
    if (strcmp(text.c_str(), "ltest") && !nextAddr.set(text.c_str())) return 500;
  } else if (save && !nextAddr.tryCopy(addr)) return 500;

  byte nextBr = br;
  if (root.containsKey("br")) {
    JsonString raw = root["br"].as<JsonString>();
    if (!raw.isNull() && strlen(raw.c_str()) != raw.size()) return 400;
    String text = root["br"].as<String>();
    if (!text.length() || text.length() > 3) return 400;
    unsigned n = 0;
    for (size_t i = 0; i < text.length(); i++) {
      if (text[i] < '0' || text[i] > '9') return 400;
      n = n * 10 + text[i] - '0';
    }
    if (n > 255) return 400;
    nextBr = n;
  }

  const bool changed = nextAddr != addr || nextBr != br;
  if (save && (changed || recovered)) {
    root.clear();
    String text = nextAddr.text();
    if (text.length() != nextAddr.length() || !root["addr"].set(text)) return 500;
    root["br"] = nextBr;
  }
  if (save) {
    if (!out || !settingsResponse(nextAddr, nextBr, true, *out)) return 500;
    if ((changed || recovered) &&
        !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered))
      return 500;
    recovered = false;
  }
  if (changed) {
    addr = std::move(nextAddr);
    br = nextBr;
    if (save) init();
  }
  return 200;
}

void TM1637::init() {
  mqttRequestTopics();
  tm1637.setBrightness(br);
  tm1637.showNumberDec(level, false);
}

TM1637::TM1637(uint8_t pinClk, uint8_t pinDIO, String name_) {
  tm1637.begin(pinClk, pinDIO);
  name = name_;
  url = "tm1637-" + String(pinClk);

  configJson();
  load();
  init();
}

bool TM1637::settingsResponse(const SignalAddress& address, byte brightness, bool update, String& out) {
  DynamicJsonDocument response(1280);
  String text = address.text();
  if (text.length() != address.length() || !response["addr"].set(text)) return false;
  response["br"] = brightness;
  response["val"] = level;
  response["local_name"] = url;
  if (update) response["msg"] = "Data updated.";
  size_t expected = response.overflowed() ? 0 : measureJson(response);
  return expected && serializeJson(response, out) == expected && out.length() == expected;
}

bool TM1637::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored TM1637 settings\"}");
    return true;
  }
  String out;
  bool update = server.method() == HTTP_POST && (server.hasArg("addr") || server.hasArg("br"));
  if (update) {
    DynamicJsonDocument root(1024);
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      if (key != "addr" && key != "br") continue;
      String text = server.arg(i);
      if (root.containsKey(key) || text.length() != strlen(text.c_str())) {
        server.send(400, "application/json", "{\"err\":\"Invalid field\"}");
        return true;
      }
      if (!root[key].set(text)) {
        server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
        return true;
      }
    }
    int status = applySettings(root, true, &out);
    if (status != 200) {
      server.send(status, "application/json", "{\"err\":\"Data update failed\"}");
      return true;
    }
  } else if (!settingsResponse(addr, br, false, out)) {
    server.send(500, "application/json", "{\"err\":\"Data read failed\"}");
    return true;
  }
  server.send(200, "text/html", out);
  return true;
}

void TM1637::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "out.analog";
  data["val"] = level;
  if (!settingsInvalid) data["mqtt"] = addr;
}

void TM1637::dataIn(const String &addr_, const String &val) {
  if (addr_ != "l" + url && (settingsInvalid || addr.empty() || addr_ != addr))
    return;
  float val_ = StringToFloat(val);
  if (!isfinite(val_) || double(val_) < INT_MIN || double(val_) > INT_MAX)
    return;
  level = val_;
  tm1637.showNumberDec(level, false);
  ModelSetLocalStart(url, val);
}

void TM1637_Model_init() {
  constexpr uint8_t PINS_[][2] = TM1637_PINS;
#ifdef TM1637_NAME
  const String NAME_[] = TM1637_NAME;
#endif

  int cnt = COUNT(PINS_);
  for (int i = 0; i < cnt; i++) {
#ifdef TM1637_NAME
    addModel(new TM1637(PINS_[i][0], PINS_[i][1], NAME_[i]));
#else
    addModel(new TM1637(PINS_[i][0], PINS_[i][1]));
#endif
  }
}