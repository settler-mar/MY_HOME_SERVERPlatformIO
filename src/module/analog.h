
/**
 * analog module.  Direct ESP ADC input (one or more pins).
 *
 * Parameters:
 *   ANALOG_NAME                  — enables this module (required)
 *   ANALOG_RESOLUTION            — flag (optional)
 *
 * Dependencies: ESP32
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#ifndef ANALOG_RESOLUTION
#ifdef ESP32
  #define ANALOG_RESOLUTION 12
  #define ANALOG_MAX 4095
#else
  #define ANALOG_RESOLUTION 10
  #define ANALOG_MAX 1023
#endif
#endif

class AnalogModel : public BaseModule {
public:
  AnalogModel(uint8_t p, String name_ = "Analog pin");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  unsigned long prev_period = 0;
  bool load();
  bool save();
  bool configJson();
  uint8_t pin;
  float adc = 0;
  float val_u = 0;

  SignalAddress mqtt;
  boolean active;
  int interval = 10;
};

bool AnalogModel::configJson() {
  tryLoad("ANALOG page", "/pages_base/blank.json", JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Analog resolution";
    data["name"] = "resolution";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Analog max";
    data["name"] = "max";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Value raw";
    data["name"] = "adc";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Value";
    data["name"] = "val";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Local adress";
    data["name"] = "local_name";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Интервал обновления (в секундах. Минимум 3.)";
    data["name"] = "interval";
  }

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

bool AnalogModel::load() {
  tryLoad("ANALOG load config", "/config/" + url + ".json", root, 1024);

  loadStr(mqtt, "mqtt", root);
  if (mqtt.matches("m/home/room1/analog_test")) mqtt.clear();
  loadInt(interval, "interval", root);

  if (interval < MIN_INTERVAL)
    interval = 3;
  active = true;
  return true;
}

bool AnalogModel::save() {
  DynamicJsonDocument root(2048);

  varToDict(mqtt, "mqtt", root);
  varToDict(interval, "interval", root);

  trySave("ANALOG save config", "/config/" + url + ".json", root);
  return true;
}

AnalogModel::AnalogModel(uint8_t p, String name_) {
  name = name_;
  pin = p;
  url = "analog-" + String(pin);
  interval = 3;

  configJson();

  load();

  to_debug(2, "Analog init", name_);
}

bool AnalogModel::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);
  const bool post = server.method() == HTTP_POST;
  const bool update = post && server.hasArg("interval");

  if (post) {
    bool seen_mqtt = false;
    for (int i = 0; i < server.args(); ++i) {
      String key = server.argName(i);
      if (key == "mqtt[]" || (key == "mqtt" && (seen_mqtt || !mqtt.matches(server.arg(i))))) {
        server.send(400, "application/json", "{\"err\":\"MQTT address is read-only.\"}");
        return true;
      }
      if (key == "mqtt") seen_mqtt = true;
    }
  }
  if (update) {
    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  root["interval"] = interval;
  root["resolution"] = ANALOG_RESOLUTION;
  root["max"] = ANALOG_MAX;

  if (update) {
    if (!save()) {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      root["msg"] = "Data updated.";
    }  
}

  root["adc"] = adc;
  root["val"] = val_u;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean AnalogModel::sensor() {
  sensor_test(interval);
  adc = analogRead(pin);
  ModelSetLocalStart(url + ".adc", adc);

  val_u = (adc / ANALOG_MAX) * (VCC - 0.2) + 0.1;
  ModelSetLocalStart(url, val_u);
  pub_value(mqtt, val_u);
  return true;
}

void AnalogModel::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = adc;
    data["code"] = url + ".adc";
  }
    
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = val_u;
    if (mqtt.route() != SignalAddress::Route::Unknown)
      data["mqtt"] = mqtt;
    data["code"] = url;
  }
}

void AnalogModel_init() {
  constexpr uint8_t analog_pins[] = ANALOG_PINS;
#ifdef ANALOG_NAME
  const String ANALOG_NAME_[] = ANALOG_NAME;
#endif

  int cnt = COUNT(analog_pins);
  for (int i = 0; i < cnt; i++) {
#ifdef ANALOG_NAME
    addModel(new AnalogModel(analog_pins[i], ANALOG_NAME_[i]));
#else
    addModel(new AnalogModel(analog_pins[i]));
#endif
  }
}
