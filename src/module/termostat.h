
/**
 * termostat module.  Hysteresis thermostat (setpoint + sensor → relay).
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class TERMOSTATModel : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    if (!configured) return;
    out.add(temp_mqtt);
    out.add(z_mqtt);
  }
#endif
  TERMOSTATModel(uint8_t p, String name_ = "TERMOSTAT");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

private:
  void configJson();
  void load();
  void settings(JsonDocument& root);
  bool save(JsonDocument& root);
  void applySettings(JsonDocument& root);
  bool number(const String& text, double& value);
  bool address(const String& text);
  void upd();
  void recalc();

  String baseJson = "/pages_base/termost.json";

  SignalAddress temp_mqtt;
  double temp_v = 0;
  bool has_temp = false;
  bool configured = false;
  bool recovered = false;
  bool has_revision = false;
  uint32_t ports_revision = 1;
  uint32_t last_update = 0;
  SignalAddress z_mqtt;
  double temp_z;
  byte type;
  float out_d;
  SignalAddress out_relay_mqtt;
  byte relay;
  int interval_;

  byte pin;
};

void TERMOSTATModel::configJson() {
  DynamicJsonDocument JSON(3072);
  if (!loadJsonFile(baseJson, JSON) || !JSON["data"].is<JsonArray>()) {
    to_debug(3, "Failed to load TERMOSTAT page");
    return;
  }
  JSON["title"] = name;
  JSON["url"] = "/" + url;
  if (!saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages))
    to_debug(3, "Failed to save TERMOSTAT page");
}

TERMOSTATModel::TERMOSTATModel(uint8_t p, String name_) {
  name = name_;
  pin = p;
  url = "TERMOSTAT-" + String(pin);

  temp_z = 30;
  type = 0;
  out_d = 5;
  interval_ = 20;
  relay = 0;

  configJson();
  load();

  to_debug(2, "TERMOSTT init", name_);
}

void TERMOSTATModel::upd() {
  mqttRequestTopics();
}

void TERMOSTATModel::load() {
  DynamicJsonDocument root(1024);
  String path = "/config/" + url + ".json";
  for (byte i = 0; i < 2; i++) {
    if (i) path += ".bak";
    File file = FileFS.open(path, "r");
    if (!file) continue;
    bool loaded = SignalStore::read(root, file);
    file.close();
    if (!loaded || !root["temp_z"].is<float>() || !isfinite(root["temp_z"].as<float>()))
      continue;
    recovered = i == 1;
    applySettings(root);
    upd();
    return;
  }
}

void TERMOSTATModel::applySettings(JsonDocument& root) {
  if (root["temp_mqtt"] != temp_mqtt.text()) has_temp = false;
  loadStr(temp_mqtt, "temp_mqtt", root);
  loadStr(z_mqtt, "z_mqtt", root);
  loadStr(out_relay_mqtt, "out_relay_mqtt", root);
  if (temp_mqtt == "m/temp/in") temp_mqtt.clear();
  if (z_mqtt == "m/temp/set") z_mqtt.clear();
  if (out_relay_mqtt == "m/temp/relay") out_relay_mqtt.clear();
  loadFloat(temp_z, "temp_z", root);
  loadFloat(out_d, "out_d", root);
  loadInt(interval_, "interval_", root);
  if (interval_ < MIN_INTERVAL || interval_ > INT32_MAX / 1000)
    interval_ = 3;
  // В старом файле type содержит копию уставки. Сохраняем направление Up.
  ports_revision = root["ports_revision"] | 1UL;
  has_revision = root.containsKey("ports_revision");
  type = has_revision && root["type"] == 1 ? 1 : 0;
  configured = true;
}

bool TERMOSTATModel::number(const String& text, double& value) {
  if (!text.length() || strspn(text.c_str(), "+-0123456789.eE") != text.length())
    return false;
  char *end;
  value = strtod(text.c_str(), &end);
  return !*end && isfinite((float)value);
}

bool TERMOSTATModel::address(const String& text) {
  return SignalAddress::valid(text, 192);
}

void TERMOSTATModel::dataIn(const String &mqtt_str, const String &val_s) {
  if (!configured) return;
  double value;
  if (temp_mqtt == mqtt_str || mqtt_str == "l" + url + ".temp_v") {
    if (!number(val_s, value)) return;
    temp_v = value;
    has_temp = true;
    recalc();
  } else if ((z_mqtt.length() && z_mqtt == mqtt_str) || mqtt_str == "l" + url + ".temp_z") {
    if (!number(val_s, value) || temp_z == (float)value) return;
    DynamicJsonDocument root(1024);
    settings(root);
    root["temp_z"] = (float)value;
    if (save(root)) recalc();
  }
}

void TERMOSTATModel::recalc() {
  if (!has_temp || !out_relay_mqtt.length()) return;
  byte previous = relay;
  if (temp_z + out_d < temp_v)
    relay = type ? 255 : 0;
  else if (temp_z - out_d > temp_v)
    relay = type ? 0 : 255;
  pub_value_t(out_relay_mqtt, relay);
  if (relay != previous) ModelSendSocket(url + ".relay", String(relay));
  last_update = millis();
}

void TERMOSTATModel::settings(JsonDocument& root) {
  varToDict(temp_mqtt, "temp_mqtt", root);
  varToDict(z_mqtt, "z_mqtt", root);
  varToDict(out_relay_mqtt, "out_relay_mqtt", root);
  varToDict(temp_z, "temp_z", root);
  varToDict(out_d, "out_d", root);
  varToDict(type, "type", root);
  varToDict(interval_, "interval_", root);
  varToDict(ports_revision, "ports_revision", root);
}

bool TERMOSTATModel::save(JsonDocument& root) {
  root["ports_revision"] = ports_revision + 1;
  if (!saveJsonFileAtomic("/config/" + url + ".json", root, StorageHeating, recovered))
    return false;
  recovered = false;
  applySettings(root);
  return true;
}

bool TERMOSTATModel::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);
  if (server.method() == HTTP_POST) {
    if (server.arg("ports_revision") != String(ports_revision)) {
      server.send(409, "application/json", "{\"err\":\"Reload settings\"}");
      return true;
    }
    String sensor = server.arg("temp_mqtt");
    String target = server.arg("z_mqtt");
    String output = server.arg("out_relay_mqtt");
    String mode = server.arg("type");
    String period = server.arg("interval_");
    double setpoint = temp_z, delta;
    String ownRelay = "l" + url + ".relay";
    bool valid = sensor != ownRelay && target != ownRelay && output != ownRelay &&
      server.hasArg("z_mqtt") && address(sensor) && address(output) &&
      (!target.length() || address(target)) && sensor != target && sensor != output && target != output &&
      output != "l" + url + ".temp_v" && output != "l" + url + ".temp_z" &&
      (mode == "0" || mode == "1") && number(server.arg("out_d"), delta) && delta >= 0 &&
      (server.hasArg("temp_z") ? number(server.arg("temp_z"), setpoint) : target.length() > 0) &&
      period.length() && strspn(period.c_str(), "0123456789") == period.length();
    long interval = strtol(period.c_str(), nullptr, 10);
    if (!valid || interval < MIN_INTERVAL || interval > INT32_MAX / 1000 ||
        server.args() != (server.hasArg("temp_z") ? 8 : 7)) {
      server.send(400, "application/json", "{\"err\":\"Invalid thermostat settings\"}");
      return true;
    }
    bool changed = !has_revision || recovered || !temp_mqtt.matches(sensor) || !z_mqtt.matches(target) ||
      !out_relay_mqtt.matches(output) || (float)setpoint != temp_z || (float)delta != out_d ||
      (mode == "1") != (type == 1) || interval != interval_;
    if (changed) {
      root["temp_mqtt"] = sensor;
      root["z_mqtt"] = target;
      root["out_relay_mqtt"] = output;
      root["temp_z"] = (float)setpoint;
      root["out_d"] = (float)delta;
      root["type"] = mode == "1" ? 1 : 0;
      root["interval_"] = interval;
      if (!save(root)) {
        server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
        return true;
      }
      upd();
    } else {
      settings(root);
    }
    root["msg"] = "Data updated.";
  } else {
    settings(root);
  }

  String out;
  serializeJson(root, out);
  server.send(200, "application/json", out);
  return true;
}

void TERMOSTATModel::loop() {
  if (has_temp && millis() - last_update >= interval_ * 1000UL)
    recalc();
}

void TERMOSTATModel::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url + ".relay";
  data["type"] = "in.didgi";
  data["val"] = relay;
#ifdef MQTT_CLIENT
  if (configured && config.mqtt_enabled && out_relay_mqtt.mqtt())
    data["mqtt"] = out_relay_mqtt;
#endif
}

void TERMOSTATModel_init() {
  const String NAME_[] = TERMOSTAT_NAME;

  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new TERMOSTATModel(i, NAME_[i]));
  }
}
