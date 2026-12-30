
/**
 * servo module.  Servo motor output (ServoSmooth).
 *
 * https://alexgyver.ru/servosmooth/
 *
 * Parameters:
 *   SERVO_NAME                   — enables this module (required)
 *
 * Dependencies: MQTT_CLIENT, UN_
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "ServoSmooth.h"

class ServoModel : public BaseModule
{
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override
  {
    if (!settingsInvalid) {
      out.add(mqtt_analog);
      out.add(mqtt_d);
    }
  }
#endif
  ServoModel(uint8_t p, String name_ = "Servo pin");
  void loop();
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(const String &, const String &);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  byte publication = 0;
  word publicationValue = 0;
  void configJson();
  int applySettings(JsonDocument&, bool, String* = nullptr);
  bool settingsResponse(const SignalAddress&, const SignalAddress&, const byte*, String&, bool);
  bool parseNumber(const char*, size_t, word, word&);
  bool parseNumber(JsonVariantConst, word, word&);
  void publishValue(bool, word);

  void updateOutPin(String);
  void updateOut();
  void updateOutSt(String);

  String baseJson = "/pages_base/servo.json";
  uint8_t pin;
  int value = 0;
  int st = 0;

  SignalAddress mqtt_analog = "";
  SignalAddress mqtt_d = "";
  byte mode = 0;
  byte invert = 0;
  byte min_val = 0;
  byte max_val = 180;

  word timer = 0;

  Servo servo;

  SignalAddress mqtt;

#ifdef UN_drebizg
  word last_satate_dreb[UN_drebizg];
  byte last_satate_dreb_cnt = 0;
#endif
};

void ServoModel::configJson()
{
  DynamicJsonDocument JSON(4096);
  if (!loadJsonFile(baseJson, JSON) || !JSON.is<JsonObject>() ||
      !JSON["title"].set(name) || !JSON["url"].set("/" + url) ||
      !saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages)) {
    to_debug(3, "Failed to generate Servo page");
  }
}

ServoModel::ServoModel(uint8_t p, String name_)
{
  name = name_;
  pin = p;
  url = "servo-" + String(pin);

  mode = 0;
  invert = 0;
  min_val = 0;
  max_val = 180;

  configJson();

  DynamicJsonDocument root(2048);
  const String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200) {
    mqttRequestTopics();
  } else {
    settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
    if (settingsInvalid) to_debug(3, "Servo read config", "Invalid stored settings");
  }

  if (!settingsInvalid) servo.attach(pin);

  to_debug(2, "Servo init", name_);
}

bool ServoModel::parseNumber(const char* text, size_t size, word limit, word& result) {
  if (!text || !size || strlen(text) != size) return false;
  uint32_t n = 0;
  for (size_t i = 0; i < size; i++) {
    int digit = text[i] - '0';
    if (digit < 0 || digit > 9 || digit > limit || n > (limit - digit) / 10) return false;
    n = n * 10 + digit;
  }
  result = n;
  return true;
}

bool ServoModel::parseNumber(JsonVariantConst value, word limit, word& result) {
  if (value.is<word>()) {
    word n = value.as<word>();
    if (n > limit) return false;
    result = n;
    return true;
  }
  JsonString text = value.as<JsonString>();
  return parseNumber(text.c_str(), text.size(), limit, result);
}

void ServoModel::updateOutPin(String val_s)
{
  word n;
  if (!parseNumber(val_s.c_str(), val_s.length(), UINT16_MAX, n)) return;
  value = n;
  st = 1;
  updateOut();
}

void ServoModel::updateOutSt(String val_s)
{
  word n;
  if (!parseNumber(val_s.c_str(), val_s.length(), UINT16_MAX, n)) return;
  st = n > 0;
  updateOut();
}

// Only ignore the synchronous echo of this exact local publication.
void ServoModel::publishValue(bool analog, word n) {
  byte oldPublication = publication;
  word oldValue = publicationValue;
  publication = analog ? 1 : 2;
  publicationValue = n;
  ModelSetLocalStart(url + (analog ? ".analog" : ".d"), int(n));
  publication = oldPublication;
  publicationValue = oldValue;
}

void ServoModel::updateOut()
{
  timer = 0;
  if (!st)
  {
    servo.detach();
    publishValue(false, 0);
  }
  else
  {
    if (value < min_val) value = min_val;
    if (value > max_val) value = max_val;
    servo.attach(pin);
    servo.write(invert ? 180 - value : value);
    publishValue(true, value);
    publishValue(false, st ? 255 : 0);
  }
}

bool ServoModel::settingsResponse(const SignalAddress& analog, const SignalAddress& digital,
                                  const byte* values, String& out, bool update) {
  DynamicJsonDocument root(3072);
  String a = analog.text(), d = digital.text();
  if (a.length() != analog.length() || d.length() != digital.length() ||
      !root["mqtt_analog"].set(a) || !root["mqtt_d"].set(d)) return false;
  root["mode"] = values[0];
  root["invert"] = values[1];
  root["min_val"] = values[2];
  root["max_val"] = values[3];
  root["addr_analog"] = url + ".analog";
  root["addr_d"] = url + ".d";
  root["id"] = "pin";
  if (update) root["msg"] = "Data updated.";
  size_t size = root.overflowed() ? 0 : measureJson(root);
  return size && serializeJson(root, out) == size && out.length() == size;
}

int ServoModel::applySettings(JsonDocument& root, bool persist, String* out) {
  if (!root.is<JsonObject>() || root.overflowed()) return 400;
  const char* routeKeys[] = {"mqtt_analog", "mqtt_d"};
  SignalAddress* current[] = {&mqtt_analog, &mqtt_d};
  SignalAddress next[2];
  const char* keys[] = {"mode", "invert", "min_val", "max_val"};
  const byte limits[] = {1, 1, 180, 180};
  byte values[] = {mode, invert, min_val, max_val};
  for (byte i = 0; i < 2; i++) {
    if (!root.containsKey(routeKeys[i])) {
      if (persist && !next[i].tryCopy(*current[i])) return 500;
      continue;
    }
    JsonString text = root[routeKeys[i]].as<JsonString>();
    if (text.isNull() || strlen(text.c_str()) != text.size()) return 400;
    const String legacy = (i == 0 ? "/servo_test/analog-" : "/servo_test/didgital-") + String(pin);
    if (legacy == text.c_str()) continue;
    if (!next[i].set(text.c_str())) return 500;
  }
  for (byte i = 0; i < 4; i++) {
    if (!root.containsKey(keys[i])) continue;
    word n;
    if (!parseNumber(root[keys[i]], limits[i], n)) return 400;
    values[i] = n;
  }
  if (values[2] > values[3]) return 400;
  bool routesChanged = next[0] != mqtt_analog || next[1] != mqtt_d;
  bool changed = routesChanged || values[0] != mode || values[1] != invert || values[2] != min_val || values[3] != max_val;
  if (persist) {
    if (routesChanged && ((!next[0].empty() && next[0] == next[1]) ||
        next[0] == "l" + url + ".d" || next[1] == "l" + url + ".analog" ||
        next[0] == "e" + url + ":" + url + ".d" || next[0] == "e/" + url + ":" + url + ".d" ||
        next[1] == "e" + url + ":" + url + ".analog" || next[1] == "e/" + url + ":" + url + ".analog")) return 400;
    if (changed && st) return 409;
    if (!out || !settingsResponse(next[0], next[1], values, *out, changed || recovered)) return 500;
    if (changed || recovered) {
      root.clear();
      for (byte i = 0; i < 2; i++) {
        String text = next[i].text();
        if (text.length() != next[i].length() || !root[String(routeKeys[i])].set(text)) return 500;
      }
      for (byte i = 0; i < 4; i++) if (!root[String(keys[i])].set(values[i])) return 500;
      if (!saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) return 500;
      recovered = false;
    }
  }
  for (byte i = 0; i < 2; i++) *current[i] = std::move(next[i]);
  mode = values[0]; invert = values[1]; min_val = values[2]; max_val = values[3];
  if (persist && routesChanged) mqttRequestTopics();
  return 200;
}

bool ServoModel::config_http(String url_)
{
  if (url_ != "/" + url) return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored Servo settings\"}");
    return true;
  }
  String out;
  int status = 200;
  if (server.method() == HTTP_POST) {
    DynamicJsonDocument root(2048);
    root.to<JsonObject>();
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      if (key != "mqtt_analog" && key != "mqtt_d" && key != "mode" && key != "invert" &&
          key != "min_val" && key != "max_val") continue;
      String value = server.arg(i);
      if (root.containsKey(key) || strlen(value.c_str()) != value.length()) { status = 400; break; }
      if (!root[key].set(value)) { status = 500; break; }
    }
    if (status == 200) status = applySettings(root, true, &out);
  } else {
    byte values[] = {mode, invert, min_val, max_val};
    if (!settingsResponse(mqtt_analog, mqtt_d, values, out, false)) status = 500;
  }
  if (status != 200) server.send(status, "application/json", "{\"err\":\"Servo request failed\"}");
  else server.send(200, "text/html", out);
  return true;
}

void ServoModel::loop()
{
  if (mode == 1 && st && ++timer >= pulse_perion) updateOutSt("0");
}

void ServoModel::dataIn(const String &addr, const String &val_s)
{
  if (!addr.length()) return;
  bool localAnalog = addr == "l" + url + ".analog";
  bool localDigital = addr == "l" + url + ".d";
  if (((localAnalog && publication == 1) || (localDigital && publication == 2)) && val_s == String(publicationValue)) return;
  bool analog = !mqtt_analog.empty() && addr == mqtt_analog;
  bool digital = !mqtt_d.empty() && addr == mqtt_d;
  // Canonical OFF takes precedence over an overlapping legacy analog address.
  if (localDigital || (!localAnalog && digital)) {
    if ((!settingsInvalid && (localDigital || !analog)) || val_s == "0") updateOutSt(val_s);
  } else if (!settingsInvalid && (localAnalog || analog)) updateOutPin(val_s);
}

void ServoModel::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".d";
    data["type"] = "out.didgi";

    if (st)
    {
      data["val"] = 255;
    }
    else
    {
      data["val"] = 0;
    }
    if (!settingsInvalid && mqtt_d.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_d;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".analog";
    data["type"] = "out.analog";
    data["val"] = value;
    data["min"] = min_val;
    data["max"] = max_val;
    if (!settingsInvalid && mqtt_analog.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_analog;
  }
}

void ServoModel_init()
{
  constexpr uint8_t PINS[] = SERVO_PINS;
#ifdef SERVO_NAME
  const String NAME_[] = SERVO_NAME;
#endif

  int cnt = COUNT(PINS);
  for (int i = 0; i < cnt; i++)
  {
#ifdef SERVO_NAME
    addModel(new ServoModel(PINS[i], NAME_[i]));
#else
    addModel(new ServoModel(PINS[i]));
#endif
  }
}
