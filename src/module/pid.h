
/**
 * pid module.  PID loop (process variable → actuator).
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "PID_v1.h"
#include <float.h>

class PIDModel : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    if (!mqttConfigured || settingsInvalid) return;
    for (byte i = 0; i < pid_temp_in_cnt; i++)
      out.add(pid_temp_in_mqtt[i]);
    out.add(pid_z_mqtt);
    out.add(pid_out_mqtt);
  }
#endif
  PIDModel(uint8_t p, String name_ = "PID");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  bool computed = false;
  bool feedbackReady = false;
#ifdef MQTT_CLIENT
  bool mqttConfigured = false;
#endif
  void configJson();
  void load();
  int applySettings(JsonDocument& root, bool persist, String* out = nullptr);
  bool writeSettings(JsonDocument& root, const SignalAddress* routes, const double* values,
                     byte period, byte count, const SignalAddress* inputs);
  static bool numberValue(JsonVariantConst field, double& value);
  static bool numberValue(const char* text, size_t length, double& value);
  static bool periodValue(JsonVariantConst field, byte& period);
  void upd();

  String baseJson = "/pages_base/pid.json";

  SignalAddress pid_temp_in_mqtt[maxLineCount];
  float pid_temp_in[maxLineCount];
  double pid_in = 0;
  byte pid_temp_in_cnt;
  SignalAddress pid_z_mqtt;
  double pid_z;
  SignalAddress pid_out_mqtt;
  SignalAddress pid_out_mqtt_z;
  SignalAddress pid_temp_in_v;
  SignalAddress pid_out_relay_mqtt;
  byte pid_relay_status;
  double pid_out_t;
  double pid_out = 0;
  float pid_out_d;
  float pid_out_max;
  double pid_p;
  double pid_i;
  double pid_d;
  byte pid_time;
 
  PID PIDtemp;

  byte pin;

  static constexpr size_t settingsCapacity = 3048;
};

void PIDModel::configJson() {
  DynamicJsonDocument JSON(4096);
  if (!loadJsonFile(baseJson, JSON) || !JSON.is<JsonObject>() ||
      !JSON["title"].set(name) || !JSON["url"].set("/" + url)) {
    to_debug(3, "Failed to read PID page");
    return;
  }
  setMaxListLen(JSON, maxLineCount);
  if (!saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages))
    to_debug(3, "Failed to write PID page");
}

PIDModel::PIDModel(uint8_t p, String name_) {
  name = name_;
  pin = p;
  url = "PID-" + String(pin);

  PIDtemp.config(&pid_in, &pid_out, &pid_z, 2.0, 5.0, 1.0);

  for (int j = 0; j < maxLineCount; j++) {
    pid_temp_in_mqtt[j] = "";
    pid_temp_in[j] = 0;
  }pid_temp_in_cnt = 0;
  pid_z = 24.3;
  pid_out_max = 90;
  pid_p = 8.6;
  pid_i = 0.5;
  pid_d = 1.1;
  pid_time = 10;
  pid_out_d = 1.0;
  pid_relay_status = 0;
  pid_out_t = 25;

  PIDtemp.SetMode(AUTOMATIC);

  configJson();
  load();

  PIDtemp.SetOutputLimits(20, pid_out_max);
  PIDtemp.SetTunings(pid_i, pid_i, pid_d);

  to_debug(2, "PID init", name_);
}

void PIDModel::upd() {
#ifdef MQTT_CLIENT
  mqttConfigured = true;
  mqttRequestTopics();
#endif
}

void PIDModel::load() {
  DynamicJsonDocument root(settingsCapacity);
  String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200) {
    upd();
    return;
  }
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (settingsInvalid) to_debug(3, "Invalid PID settings", "Routes disabled");
}

bool PIDModel::numberValue(const char* text, size_t length, double& value) {
  if (!text || !length || strlen(text) != length) return false;
  char* end;
  value = strtod(text, &end);
  if (end == text) return false;
  while (*end && isspace((unsigned char)*end)) end++;
  return !*end && isfinite(value);
}

bool PIDModel::numberValue(JsonVariantConst field, double& value) {
  if (field.is<double>()) {
    value = field.as<double>();
    return isfinite(value);
  }
  JsonString text = field.as<JsonString>();
  return numberValue(text.c_str(), text.size(), value);
}

bool PIDModel::periodValue(JsonVariantConst field, byte& period) {
  int value = 0;
  if (field.is<int>()) value = field.as<int>();
  else {
    JsonString text = field.as<JsonString>();
    if (text.isNull() || !text.size() || text.size() != strlen(text.c_str())) return false;
    for (size_t i = 0; i < text.size(); i++) {
      char c = text.c_str()[i];
      if (c < '0' || c > '9') return false;
      value = value * 10 + c - '0';
      if (value > UINT8_MAX) return false;
    }
  }
  if (value < MIN_INTERVAL || value < 1 || value > UINT8_MAX) return false;
  period = value;
  return true;
}

bool PIDModel::writeSettings(JsonDocument& root, const SignalAddress* routes, const double* values,
                             byte period, byte count, const SignalAddress* inputs) {
  const char* const routeKeys[] = {"pid_z_mqtt", "pid_out_mqtt", "pid_out_mqtt_z", "pid_temp_in_v", "pid_out_relay_mqtt"};
  const char* const valueKeys[] = {"pid_z", "pid_out_max", "pid_p", "pid_i", "pid_d", "pid_out_d"};
  root.clear();
  // Copy keys too, so the saved file fits the same budget on reload.
  for (byte i = 0; i < COUNT(routeKeys); i++) {
    String text = routes[i].text();
    if (text.length() != routes[i].length() || !root[String(routeKeys[i])].set(text)) return false;
  }
  for (byte i = 0; i < COUNT(valueKeys); i++) {
    if (!root[String(valueKeys[i])].set(values[i])) return false;
  }
  if (!root[String("pid_t")].set(period)) return false;
  JsonArray rows = root.createNestedArray(String("pid_temp_in_mqtt"));
  if (rows.isNull()) return false;
  for (byte i = 0; i < count; i++) {
    String text = inputs[i].text();
    if (text.length() != inputs[i].length() || !rows.add(text)) return false;
  }
  return !root.overflowed();
}

int PIDModel::applySettings(JsonDocument& root, bool persist, String* out) {
  if (root.overflowed()) return 500;
  if (!root.is<JsonObject>()) return 400;
  const bool loading = !persist && !out;
  const char* const routeKeys[] = {"pid_z_mqtt", "pid_out_mqtt", "pid_out_mqtt_z", "pid_temp_in_v", "pid_out_relay_mqtt"};
  SignalAddress* const routes[] = {&pid_z_mqtt, &pid_out_mqtt, &pid_out_mqtt_z, &pid_temp_in_v, &pid_out_relay_mqtt};
  SignalAddress next[COUNT(routes)];
  static const char *const oldRoutes[] = {
    "m/pid/in", "m/pid/out_val", "m/pid/pid_out_mqtt_z", "m/pid/pid_temp_in", "m/pid/relay"
  };
  bool routeChanged[COUNT(routes)] = {};
  bool changed = false;
  for (byte i = 0; i < COUNT(routes); i++) {
    if (root.containsKey(routeKeys[i])) {
      JsonString text = root[routeKeys[i]].as<JsonString>();
      if (text.isNull() || text.size() != strlen(text.c_str())) return 400;
      if (!next[i].set(text.c_str())) return 500;
    } else if (!loading && !next[i].tryCopy(*routes[i])) return 500;
    if (next[i] == oldRoutes[i]) next[i].clear();
    routeChanged[i] = !next[i].matches(*routes[i]);
    // Existing publication addresses remain fixed. The relay is a command target.
    if (persist && (i == 2 || i == 3) && routeChanged[i]) return 400;
    if (persist && i == 4 && routeChanged[i] && pid_relay_status) return 409;
    changed = changed || routeChanged[i];
  }

  const char* const valueKeys[] = {"pid_z", "pid_out_max", "pid_p", "pid_i", "pid_d", "pid_out_d"};
  const double current[] = {pid_z, pid_out_max, pid_p, pid_i, pid_d, pid_out_d};
  double values[COUNT(current)];
  for (byte i = 0; i < COUNT(current); i++) {
    values[i] = loading ? 0 : current[i];
    if (root.containsKey(valueKeys[i])) {
      if (!numberValue(root[valueKeys[i]], values[i]) || fabs(values[i]) > FLT_MAX) return 400;
      // The previous parser used StringToFloat for all six settings.
      if (loading || float(values[i]) != float(current[i])) values[i] = float(values[i]);
      else values[i] = current[i];
    }
    changed = changed || values[i] != current[i];
  }
  byte period = loading ? 3 : pid_time;
  if (root.containsKey("pid_t") && !periodValue(root["pid_t"], period)) return 400;
  changed = changed || period != pid_time;

  bool hasInputs = root.containsKey("pid_temp_in_mqtt");
  if (hasInputs && !root["pid_temp_in_mqtt"].is<JsonArray>()) return 400;
  size_t count = hasInputs ? root["pid_temp_in_mqtt"].size() : pid_temp_in_cnt;
  if (count > maxLineCount) return 400;
  std::unique_ptr<SignalAddress[]> inputs(hasInputs && count ? new (std::nothrow) SignalAddress[count] : nullptr);
  if (hasInputs && count && !inputs) return 500;
  bool inputsChanged = count != pid_temp_in_cnt;
  for (byte i = 0; hasInputs && i < count; i++) {
    JsonString text = root["pid_temp_in_mqtt"][i].as<JsonString>();
    if (text.isNull() || text.size() != strlen(text.c_str())) return 400;
    if (!inputs[i].set(text.c_str())) return 500;
    inputsChanged = inputsChanged || !inputs[i].matches(pid_temp_in_mqtt[i]);
  }
  changed = changed || inputsChanged;
  const SignalAddress* nextInputs = hasInputs ? inputs.get() : pid_temp_in_mqtt;

  if (out) {
    DynamicJsonDocument response(4096);
    if (!writeSettings(response, next, values, period, count, nextInputs) ||
        (persist && !response["msg"].set("Data updated.")) || response.overflowed()) return 500;
    size_t expected = measureJson(response);
    if (serializeJson(response, *out) != expected || out->length() != expected) return 500;
  }
  if (persist && (changed || recovered)) {
    if (!writeSettings(root, next, values, period, count, nextInputs) ||
        !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) return 500;
    recovered = false;
  }
  if (!changed) return 200;

  for (byte i = 0; i < COUNT(routes); i++) {
    if (routeChanged[i]) *routes[i] = std::move(next[i]);
  }
  if (inputsChanged) {
    for (byte i = 0; i < count; i++) pid_temp_in_mqtt[i] = std::move(inputs[i]);
    for (byte i = count; i < pid_temp_in_cnt; i++) pid_temp_in_mqtt[i].clear();
    for (byte i = 0; i < maxLineCount; i++) pid_temp_in[i] = 0;
    pid_temp_in_cnt = count;
  }
  if (routeChanged[1]) feedbackReady = false;
  computed = false;
  pid_z = values[0];
  pid_out_max = values[1];
  pid_p = values[2];
  pid_i = values[3];
  pid_d = values[4];
  pid_out_d = values[5];
  pid_time = period;
  if (persist) {
    if (out) {
      PIDtemp.SetOutputLimits(25, pid_out_max);
      PIDtemp.SetTunings(pid_i, pid_i, pid_d);
    }
    if (inputsChanged || routeChanged[0] || routeChanged[1]) upd();
#ifdef MQTT_CLIENT
    else if (!mqttConfigured) upd();
#endif
  }
  return 200;
}

void PIDModel::dataIn(const String &mqtt_str, const String &val_s) {
  if (settingsInvalid || !mqtt_str.length()) return;
  double value = 0;
  bool valid = numberValue(val_s.c_str(), val_s.length(), value) && fabs(value) <= FLT_MAX;
  if (valid) value = float(value);
  for (byte i = 0; i < pid_temp_in_cnt; i++) {
    if (pid_temp_in_mqtt[i] == mqtt_str) {
      pid_temp_in[i] = valid ? value : 0;
      if (!pid_temp_in[i]) computed = false;
    }
  }
  if (valid && ((pid_z_mqtt == mqtt_str) || (mqtt_str == "l" + url + ".temp_z"))) {
    if (float(value) != float(pid_z)) {
      DynamicJsonDocument root(settingsCapacity);
      if (!root["pid_z"].set(value) || applySettings(root, true) != 200) return;
    }
    ModelSetLocalStart(url + ".temp_z", String(pid_z));
  }
  if (pid_out_mqtt == mqtt_str) {
    feedbackReady = valid;
    if (!valid) return;
    pid_out_t = value;
    if (!computed || pid_out_relay_mqtt.empty()) return;
    //сильное охлаждение
    if (pid_out_t < pid_out - pid_out_d && pid_relay_status == 0) {
      pid_relay_status = 255;
      pub_value_t(pid_out_relay_mqtt, 255);
    }
    //перегрев
    if (pid_out_t > pid_out + pid_out_d && pid_relay_status != 0) {
      pid_relay_status = 0;
      pub_value_t(pid_out_relay_mqtt, 0);
    }
  }
}

bool PIDModel::config_http(String url_) {
  if (url_ != "/" + url) return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored PID settings.\"}");
    return true;
  }
  DynamicJsonDocument root(settingsCapacity);
  root.to<JsonObject>();
  int status = 200;
  bool update = false;
  if (server.method() == HTTP_POST) {
    bool clearInputs = false;
    byte count = 0;
    for (int i = 0; status == 200 && i < server.args(); i++) {
      String key = server.argName(i);
      if (key == "pid_temp_in_mqtt" || key == "pid_temp_in_mqtt[]") {
        if (++count > maxLineCount) { status = 400; break; }
        if (!root.containsKey("pid_temp_in_mqtt")) root.createNestedArray("pid_temp_in_mqtt");
        String text = server.arg(i);
        if (text.length() != strlen(text.c_str())) status = 400;
        else if (!root["pid_temp_in_mqtt"].as<JsonArray>().add(text)) status = 500;
      } else if (key == "clear_pid_inputs") {
        if (clearInputs || server.arg(i) != "1") status = 400;
        clearInputs = true;
      } else if (key == "pid_z" || key == "pid_out_max" || key == "pid_p" || key == "pid_i" ||
                 key == "pid_d" || key == "pid_out_d" || key == "pid_t" || key == "pid_z_mqtt" ||
                 key == "pid_out_mqtt" || key == "pid_out_mqtt_z" || key == "pid_temp_in_v" ||
                 key == "pid_out_relay_mqtt") {
        String text = server.arg(i);
        if (root.containsKey(key) || text.length() != strlen(text.c_str())) status = 400;
        else if (!root[key].set(text)) status = 500;
      }
    }
    if (clearInputs && count) status = 400;
    else if (clearInputs) root.createNestedArray("pid_temp_in_mqtt");
    if (root.overflowed() && status == 200) status = 500;
    update = root.size() != 0;
  }
  String out;
  if (status == 200) status = applySettings(root, update, &out);
  if (status == 400) server.send(400, "application/json", "{\"err\":\"Invalid PID settings.\"}");
  else if (status == 409) server.send(409, "application/json", "{\"err\":\"Relay is on.\"}");
  else if (status == 500) server.send(500, "application/json", "{\"err\":\"PID settings update failed.\"}");
  else server.send(200, "text/html", out);
  return true;
}

void PIDModel::loop() {
  if (settingsInvalid) return;
  unsigned long period = pid_time * (unsigned long)T_PERIOD;
  if (t_sec % period != T_PERIOD % period) return;

  byte k = 0;
  pid_in = 0;
  for (byte i = 0; i < pid_temp_in_cnt; i++) {
    if (pid_temp_in[i] != 0) {
      k++;
      pid_in = pid_in + pid_temp_in[i];
    }
  }
  if (!k) {
    computed = false;
    return;
  }
  pid_in = pid_in / k;
  computed = isfinite(pid_in) && PIDtemp.Compute() && isfinite(pid_out);
  if (!computed) return;

  pub_value(pid_out_mqtt_z, pid_out);
  ModelSetLocalStart(url + ".temp_out", String(pid_out));
  pub_value(pid_temp_in_v, pid_in);
  ModelSetLocalStart(url + ".temp_sr", String(pid_in));
  pub_value(pid_z_mqtt, pid_z);
  ModelSetLocalStart(url + ".temp_z", String(pid_z));

  if (!feedbackReady || pid_out_relay_mqtt.empty()) return;
  //сильное охлаждение
  if (pid_out_t < pid_out - pid_out_d) {
    pid_relay_status = 255;
    pub_value(pid_out_relay_mqtt, 255);
    ModelSetLocalStart(url + ".relay", 255);
  }
  //перегрев
  if (pid_out_t > pid_out + pid_out_d) {
    pid_relay_status = 0;
    pub_value(pid_out_relay_mqtt, 0);
    ModelSetLocalStart(url + ".relay", 0);
  }
}

void PIDModel::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;

  JsonArray array2 = data.createNestedArray("data"); {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp_sr";
    data["type"] = "in.analog";
    data["min"] = "-40";
    data["max"] = "150";
    data["val"] = pid_in;
    if (!settingsInvalid) data["mqtt"] = pid_temp_in_v;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp_z";
    data["type"] = "out.analog";
    data["min"] = "-40";
    data["max"] = "150";
    data["val"] = pid_z;
    if (!settingsInvalid) data["mqtt"] = pid_z_mqtt;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp_out";
    data["type"] = "in.analog";
    data["min"] = "-10";
    data["max"] = "50";
    data["val"] = pid_out;
    if (!settingsInvalid) data["mqtt"] = pid_out_mqtt_z;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".relay";
    data["type"] = "in.didgi";
    data["val"] = pid_relay_status;
    if (!settingsInvalid) data["mqtt"] = pid_out_relay_mqtt;
  }
}

void PIDModel_init() {
  const String NAME_[] = PID_NAME;

  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new PIDModel(i, NAME_[i]));
  }
}