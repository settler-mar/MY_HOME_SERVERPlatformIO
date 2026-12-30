
/**
 * modes module.  Per-page / per-mode variable groups.
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class MODES : public BaseModule {
public:
  MODES(byte, String);
  //void loop();
  //void loopFast();
  bool config_http(String url);
  void val(JsonDocument& root);

  void dataIn(const String &, const String &);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  void configJson();
  void loadData();

  void gotoMode(byte);
  String rowCode(byte i) const { return url + ".val." + String(row_id[i]); }

  struct Config {
    byte count = 0;
    uint16_t next = 0;
    byte ids[maxLineCount];
    byte modes[maxLineCount];
    SignalAddress routes[maxLineCount];
    float min[maxLineCount], max[maxLineCount], delta[maxLineCount];
    String old[maxLineCount], now[maxLineCount];
    SignalAddress controls[6];
  };
  bool readConfig(JsonDocument&, Config&) const;
  bool isOwnPort(const SignalAddress&) const;
  bool readForm(JsonDocument&) const;
  void applyConfig(Config&);
  void fillConfig(JsonDocument&) const;
  int findRow(byte id) const;
  static bool readUInt(JsonVariantConst, unsigned limit, unsigned&);
  static bool readNumber(JsonVariantConst, float fallback, float&);
  static bool readAddress(JsonVariantConst, SignalAddress&);

  byte mode_cnt = 0;
  byte mode_select = 0; // Команда .mode использует порядковый номер, не ID строки.
  uint16_t row_next = 0;
  byte row_id[maxLineCount];

  String baseJson = "/pages_base/modes.json";

  SignalAddress mqtt_next;
  SignalAddress mqtt_status;
  SignalAddress mqtt_send;
  SignalAddress mqtt_out;
  SignalAddress mqtt_up;
  SignalAddress mqtt_down;

  byte mode[maxLineCount];
  SignalAddress addr[maxLineCount];
  float val_max[maxLineCount];
  float val_min[maxLineCount];
  float val_delta[maxLineCount];
  String val_old[maxLineCount];
  String val_now[maxLineCount];
};

namespace ModesConfig {
  static const char *const controls[] = {
    "mqtt_status", "mqtt_next", "mqtt_send", "mqtt_out", "mqtt_up", "mqtt_down"
  };
  static const char *const fields[] = {
    "mode_slot", "mode", "mode_mode", "mode_min", "mode_max", "mode_delta"
  };
  static const size_t capacity = JSON_OBJECT_SIZE(16) + JSON_ARRAY_SIZE(maxLineCount) * 7 +
                                 (maxLineCount + 6) * 193 + 256;
}

bool MODES::readUInt(JsonVariantConst value, unsigned limit, unsigned& result) {
  if (value.is<unsigned>()) {
    result = value.as<unsigned>();
    return result <= limit;
  }
  const char *s = value.as<const char*>();
  if (!s || !*s) return false;
  unsigned n = 0;
  for (; *s; ++s) {
    if (*s < '0' || *s > '9') return false;
    n = n * 10 + (*s - '0');
    if (n > limit) return false;
  }
  result = n;
  return true;
}

bool MODES::readNumber(JsonVariantConst value, float fallback, float& result) {
  if (value.is<float>()) {
    result = value.as<float>();
  } else {
    const char *s = value.as<const char*>();
    if (!s) return false;
    if (!*s) {
      result = fallback;
      return true;
    }
    char *end;
    result = strtof(s, &end);
    if (end == s || *end) return false;
  }
  return isfinite(result);
}

bool MODES::readAddress(JsonVariantConst value, SignalAddress& result) {
  if (!value.is<const char*>()) return false;
  JsonString original = value.as<JsonString>();
  String source = value.as<String>();
  return original.size() == source.length() &&
         (source.length() == 0 || SignalAddress::valid(source, 192)) &&
         result.set(source) && result.matches(source);
}

bool MODES::isOwnPort(const SignalAddress& address) const {
  if (!address.localId()) return false;
  String code = address.code();
  return code.length() > url.length() && code[url.length()] == '.' &&
         !strncmp(code.c_str(), url.c_str(), url.length());
}

bool MODES::readConfig(JsonDocument& root, Config& config) const {
  if (root.overflowed() || !root.is<JsonObject>()) return false;
  JsonArrayConst routes = root["addr"];
  if (routes.isNull() || routes.size() > maxLineCount) return false;
  config.count = routes.size();
  const bool legacy = !root.containsKey("mode_slot") && !root.containsKey("mode_next");
  unsigned next = config.count;
  if (!legacy && (!root["mode_slot"].is<JsonArray>() ||
      root["mode_slot"].size() != config.count ||
      !readUInt(root["mode_next"], 256, next))) return false;
  config.next = next;

  for (const char *key : {"mode", "mode_min", "mode_max", "mode_delta"})
    if (!root[key].is<JsonArray>() || root[key].size() != config.count) return false;
  static const char *const oldControls[] = {
    "m/modes/status", "m/modes/next", "m/modes/mqtt_send", "m/modes/mqtt_out",
    "m/encoder/right", "m/encoder/left"
  };
  // Одна управляющая связь не должна запускать другую команду или собственный выход.
  for (byte i = 0; i < 6; ++i) {
    const SignalAddress& control = config.controls[i];
    if (!readAddress(root[ModesConfig::controls[i]], config.controls[i]) ||
        isOwnPort(control)) return false;
    if (control == oldControls[i]) config.controls[i].clear();
    if (control.empty()) continue;
    for (byte j = 0; j < i; ++j)
      if (control == config.controls[j]) return false;
  }
  for (byte i = 0; i < config.count; ++i) {
    unsigned id = i, type;
    if (!legacy && !readUInt(root["mode_slot"][i], 255, id)) return false;
    if (id >= next) return false;
    for (byte j = 0; j < i; ++j)
      if (config.ids[j] == id) return false;
    config.ids[i] = id;
    if (!readUInt(root["mode"][i], 2, type) || type == 0 ||
        !readAddress(routes[i], config.routes[i]) ||
        !readNumber(root["mode_min"][i], 0, config.min[i]) ||
        !readNumber(root["mode_max"][i], 100, config.max[i]) ||
        !readNumber(root["mode_delta"][i], 1, config.delta[i]) ||
        config.min[i] > config.max[i] || config.delta[i] <= 0) return false;
    const SignalAddress& route = config.routes[i];
    if (isOwnPort(route)) return false;
    if (!route.empty()) {
      for (byte j = 0; j < 6; ++j)
        if (route == config.controls[j]) return false;
    }
    config.modes[i] = type;
  }
  return true;
}

int MODES::findRow(byte id) const {
  for (byte i = 0; i < mode_cnt; ++i)
    if (row_id[i] == id) return i;
  return -1;
}

void MODES::applyConfig(Config& config) {
  int selected = -1;
  for (byte i = 0; i < config.count; ++i) {
    int previous = findRow(config.ids[i]);
    if (previous < 0) continue;
    if (previous == mode_select) selected = i;
    if (addr[previous] == config.routes[i]) {
      config.old[i] = std::move(val_old[previous]);
      config.now[i] = std::move(val_now[previous]);
    }
  }
  for (byte i = 0; i < config.count; ++i) {
    row_id[i] = config.ids[i];
    mode[i] = config.modes[i];
    addr[i] = std::move(config.routes[i]);
    val_min[i] = config.min[i];
    val_max[i] = config.max[i];
    val_delta[i] = config.delta[i];
    val_old[i] = std::move(config.old[i]);
    val_now[i] = std::move(config.now[i]);
  }
  for (byte i = config.count; i < mode_cnt; ++i) {
    addr[i] = "";
    val_old[i] = "";
    val_now[i] = "";
  }
  mode_cnt = config.count;
  row_next = config.next;
  if (selected >= 0) mode_select = selected;
  else if (mode_select >= mode_cnt) mode_select = mode_cnt ? mode_cnt - 1 : 0;
  mqtt_status = std::move(config.controls[0]);
  mqtt_next = std::move(config.controls[1]);
  mqtt_send = std::move(config.controls[2]);
  mqtt_out = std::move(config.controls[3]);
  mqtt_up = std::move(config.controls[4]);
  mqtt_down = std::move(config.controls[5]);
}

void MODES::configJson() {
  DynamicJsonDocument JSON(4096);
  if (!loadJsonFile(baseJson, JSON)) {
    to_debug(3, "Failed to open json file");
    return;
  }
  JSON["title"] = name;
  JSON["url"] = "/" + url;
  setMaxListLen(JSON, maxLineCount);
  if (!saveJsonFileAtomic("/pages/" + url + ".json", JSON))
    to_debug(3, "Failed to save json file");
}

void MODES::loadData() {
  DynamicJsonDocument root(ModesConfig::capacity);
  std::unique_ptr<Config> config(new (std::nothrow) Config);
  const String path = "/config/" + url + ".json";
  if (!config || !loadJsonFile(path, root, &recovered) || !readConfig(root, *config)) {
    settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
    if (settingsInvalid) to_debug(3, "Invalid modes settings");
    return;
  }
  applyConfig(*config);
}

MODES::MODES(byte i, String name_) {
  url = "modes-" + String(i);
  name = name_;
  configJson();
  loadData();
}

bool MODES::readForm(JsonDocument& root) const {
  const SignalAddress *controls[] = { &mqtt_status, &mqtt_next, &mqtt_send, &mqtt_out, &mqtt_up, &mqtt_down };
  for (byte i = 0; i < 6; ++i) {
    const char *key = ModesConfig::controls[i];
    root[key] = server.hasArg(key) ? server.arg(key) : controls[i]->text();
  }
  // Stale forms must not allocate IDs from an obsolete allocator.
  unsigned previous;
  root["mode_next"] = server.arg("mode_next");
  if (!readUInt(root["mode_next"], 256, previous) || previous != row_next) return false;
  const char *keys[] = {"mode_slot", "addr", "mode", "mode_min", "mode_max", "mode_delta"};
  JsonArray arrays[6];
  for (byte i = 0; i < 6; ++i) arrays[i] = root.createNestedArray(keys[i]);
  for (unsigned i = 0; i < server.args(); ++i) {
    String key = server.argName(i);
    for (byte j = 0; j < 6; ++j) {
      if (key != ModesConfig::fields[j] && key != String(ModesConfig::fields[j]) + "[]") continue;
      if (arrays[j].size() >= maxLineCount) return false;
      arrays[j].add(server.arg(i));
      break;
    }
  }
  if (root.overflowed()) return false;
  const size_t count = arrays[0].size();
  for (byte j = 1; j < 6; ++j)
    if (arrays[j].size() != count) return false;
  unsigned next = row_next;
  for (byte i = 0; i < count; ++i) {
    unsigned id;
    const char *s = arrays[0][i].as<const char*>();
    if (!s) return false;
    if (!*s) {
      if (next >= 256) return false;
      id = next++;
    } else if (!readUInt(arrays[0][i], 255, id) || findRow(id) < 0) {
      return false;
    }
    arrays[0][i] = id;
  }
  root["mode_next"] = next;
  return true;
}

void MODES::fillConfig(JsonDocument& root) const {
  root.clear();
  root["mqtt_status"] = mqtt_status;
  root["mqtt_next"] = mqtt_next;
  root["mqtt_send"] = mqtt_send;
  root["mqtt_out"] = mqtt_out;
  root["mqtt_up"] = mqtt_up;
  root["mqtt_down"] = mqtt_down;
  root["mode_next"] = row_next;
  JsonArray ids = root.createNestedArray("mode_slot");
  JsonArray mins = root.createNestedArray("mode_min");
  JsonArray maxs = root.createNestedArray("mode_max");
  JsonArray deltas = root.createNestedArray("mode_delta");
  JsonArray modes = root.createNestedArray("mode_mode");
  JsonArray routes = root.createNestedArray("addr");
  JsonArray rows = root.createNestedArray("mode");
  root["id"] = "mode";
  for (byte i = 0; i < mode_cnt; ++i) {
    ids.add(row_id[i]);
    mins.add(val_min[i]);
    maxs.add(val_max[i]);
    deltas.add(val_delta[i]);
    modes.add(mode[i]);
    routes.add(addr[i]);
    rows.add(addr[i]);
  }
}

bool MODES::config_http(String url_) {
  if (url_ != "/" + url) return false;
  if (settingsInvalid) {
    server.send(409, "text/plain", "Invalid stored modes settings");
    return true;
  }
  DynamicJsonDocument root(ModesConfig::capacity);
  if (server.hasArg("id")) {
    std::unique_ptr<Config> config(new (std::nothrow) Config);
    if (!config || !readForm(root) || !readConfig(root, *config)) {
      server.send(400, "text/plain", "Invalid modes settings");
      return true;
    }
    // Persist canonical numeric fields, not the HTTP form strings.
    for (byte i = 0; i < config->count; ++i) {
      root["mode"][i] = config->modes[i];
      root["mode_min"][i] = config->min[i];
      root["mode_max"][i] = config->max[i];
      root["mode_delta"][i] = config->delta[i];
    }
    if (!saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) {
      server.send(500, "text/plain", "Failed to save modes settings");
      return true;
    }
    recovered = false;
    byte previous = mode_select;
    applyConfig(*config);
    if (previous != mode_select) ModelSetLocalStart(url + ".mode", mode_select);
  }
  fillConfig(root);
  if (server.hasArg("id")) root["refresh"] = true;
  if (root.overflowed()) {
    server.send(500, "text/plain", "Failed to build modes settings");
    return true;
  }
  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void MODES::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".mode";
    data["type"] = "in.analog";
    data["min"] = 0;
    data["max"] = mode_cnt ? mode_cnt - 1 : 0;
    data["val"] = mode_select;
    data["mqtt"] = mqtt_status;
  }

  for (int j = 0; j < mode_cnt; j++) {    
{
      JsonObject data = array2.createNestedObject();
      data["code"] = rowCode(j);
      data["type"] = "in.analog";
      data["min"] = val_min[j];
      data["max"] = val_max[j];
      data["val"] = val_now[j];
      data["mqtt"] = addr[j];
    }  
}
}

void MODES::gotoMode(byte k) {
  if (!mode_cnt) return;
  k = k % mode_cnt;
  val_now[mode_select] = val_old[mode_select];
  ModelSetLocalStart(rowCode(mode_select), val_now[mode_select]);
  mode_select = k;
  ModelSetLocalStart(url + ".mode", mode_select);
}

void MODES::dataIn(const String &mqtt_str, const String &val_s) {
  if (!mode_cnt || !mqtt_str.length()) return;
  for (int j = 0; j < mode_cnt; j++) {
    if (addr[j] == mqtt_str) {
      val_now[j] = val_s;
      val_old[j] = val_now[j];
      ModelSetLocalStart(rowCode(j), val_now[j]);
    }  
}

  if (mqtt_status == mqtt_str) {
    gotoMode(StringToInt(val_s));
    pub_value_t(mqtt_out, val_now[mode_select]);
  };

  if (StringToInt(val_s) != 255) {
    return;
  }

  if (mqtt_next == mqtt_str) {
    gotoMode(mode_select + 1);
    pub_value_t(mqtt_status, mode_select);
    pub_value_t(mqtt_out, val_now[mode_select]);
  };

  if (mqtt_send == mqtt_str) {
    val_old[mode_select] = val_now[mode_select];
    pub_value_t(addr[mode_select], val_now[mode_select]);
  };

  if (mqtt_up == mqtt_str) {
    float val = StringToFloat(val_now[mode_select]);
    val = val + val_delta[mode_select];
    if (val > val_max[mode_select])
      val = val_max[mode_select];
    if (val < val_min[mode_select])
      val = val_min[mode_select];
    val_now[mode_select] = String(val);

    ModelSetLocalStart(rowCode(mode_select), val_now[mode_select]);

    if (mode[mode_select] == 1) {
      val_old[mode_select] = val_now[mode_select];
      pub_value_t(addr[mode_select], val_now[mode_select]);
    }

    pub_value_t(mqtt_out, val_now[mode_select]);
  };

  if (mqtt_down == mqtt_str) {
    float val = StringToFloat(val_now[mode_select]);
    val = val - val_delta[mode_select];
    if (val < val_min[mode_select])
      val = val_min[mode_select];
    if (val > val_max[mode_select])
      val = val_max[mode_select];
    val_now[mode_select] = String(val);

    ModelSetLocalStart(rowCode(mode_select), val_now[mode_select]);

    if (mode[mode_select] == 1) {
      val_old[mode_select] = val_now[mode_select];
      pub_value_t(addr[mode_select], val_now[mode_select]);
    }

    pub_value_t(mqtt_out, val_now[mode_select]);
  };
}

void MODES_init() {
  const String NAME_[] = MODES_NAME;

  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new MODES(i, NAME_[i]));
  }
}