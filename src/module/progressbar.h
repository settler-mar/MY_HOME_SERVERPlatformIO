
/**
 * progressbar module.  Progress-bar module.
 *
 * Dependencies: MQTT_CLIENT
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class Progressbar : public BaseModule {
public:
  Progressbar(uint8_t p, String name_ = "Progress bar");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

private:
  struct Row {
    SignalAddress addr;
    byte mode = 0;
    float min = 0, max = 100;
    int color_min = -1, color_max = -1, color_val = -1;
  };
  struct Settings {
    SignalAddress mqtt_status;
    SignalAddress addr_out;
    SignalAddress addr_br;
    byte br = 7, led_cnt = 8, count = 0;
    Row rows[maxLineCount];
  } settings;
  static constexpr size_t routeBudget = (maxLineCount + 3) * 193;
  static size_t capacity(byte count, size_t routes);
  static size_t routeBytes(const Settings& config);
  static bool parseUInt(const char *s, byte& result);
  static bool readUInt(JsonVariantConst value, byte& result);
  static bool parseNumber(const char *s, float fallback, float& result);
  static bool readNumber(JsonVariantConst value, float fallback, float& result);
  static bool parseColor(const char *s, bool hex, int& result);
  static bool readColor(JsonVariantConst value, int& result);
  static int readAddress(JsonVariantConst value, SignalAddress& result);
  int readConfig(JsonDocument& root, Settings& next);
  int readForm(Settings& next, bool& edited);
  bool copyConfig(Settings& next);
  bool sameRow(const Row& a, const Row& b);
  bool changed(const Settings& next);
  bool writeConfig(JsonDocument& root, const Settings& config, bool response);
  bool settingsResponse(const Settings& config, String& out);
  bool saveConfig(const Settings& config);
  void applyConfig(Settings& next);
  bool recovered = false;
  bool settingsInvalid = false;
  void configJson();
  void load();
  void update_p(byte, int);
  void renderMode();

  String baseJson = "/pages_base/progressbar.json";
  uint8_t pin;
  byte mode_active = 0;
  float val_mode[maxLineCount];
};

Progressbar::Progressbar(uint8_t p, String name_) {
  name = name_;
  pin = p;
  url = "progressbar-" + String(pin);
  for (byte i = 0; i < maxLineCount; i++) val_mode[i] = NAN;
  configJson();
  load();
}

void Progressbar::configJson() {
  DynamicJsonDocument JSON(3072);
  if (!loadJsonFile(baseJson, JSON) || !JSON.is<JsonObject>() ||
      !JSON["title"].set(name) || !JSON["url"].set("/" + url)) return;
  setMaxListLen(JSON, maxLineCount);
  if (!saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages))
    to_debug(3, "Failed to generate progressbar page");
}

size_t Progressbar::capacity(byte count, size_t routes) {
  return JSON_OBJECT_SIZE(13) + 7 * JSON_ARRAY_SIZE(count) + routes + 256;
}

size_t Progressbar::routeBytes(const Settings& config) {
  size_t bytes = config.addr_out.length() + config.addr_br.length() + config.mqtt_status.length() + 3;
  for (byte i = 0; i < config.count; i++) bytes += config.rows[i].addr.length() + 1;
  return bytes;
}

bool Progressbar::readUInt(JsonVariantConst value, byte& result) {
  if (value.is<unsigned>()) {
    unsigned n = value.as<unsigned>();
    if (n > 255) return false;
    result = n;
    return true;
  }
  JsonString text = value.as<JsonString>();
  return !text.isNull() && text.size() == strlen(text.c_str()) && parseUInt(text.c_str(), result);
}

bool Progressbar::parseUInt(const char *s, byte& result) {
  if (!*s) return false;
  unsigned n = 0;
  for (; *s; s++) {
    if (*s < '0' || *s > '9') return false;
    n = n * 10 + (*s - '0');
    if (n > 255) return false;
  }
  result = n;
  return true;
}

bool Progressbar::readNumber(JsonVariantConst value, float fallback, float& result) {
  if (value.is<float>()) {
    result = value.as<float>();
    return isfinite(result);
  }
  JsonString text = value.as<JsonString>();
  return !text.isNull() && text.size() == strlen(text.c_str()) && parseNumber(text.c_str(), fallback, result);
}

bool Progressbar::parseNumber(const char *s, float fallback, float& result) {
  if (!*s) result = fallback;
  else {
    char *end;
    result = strtod(s, &end);
    if (end == s || *end) return false;
  }
  return isfinite(result);
}

bool Progressbar::readColor(JsonVariantConst value, int& result) {
  if (value.is<int>()) {
    result = value.as<int>();
    return result >= -1;
  }
  JsonString text = value.as<JsonString>();
  return !text.isNull() && text.size() == strlen(text.c_str()) && parseColor(text.c_str(), false, result);
}

bool Progressbar::parseColor(const char *s, bool hex, int& result) {
  if (!*s || !strcmp(s, "-1")) {
    result = -1;
    return true;
  }
  if (hex) {
    if (*s == '#') s++;
    else if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
  }
  if (!*s) return false;
  unsigned n = 0;
  unsigned radix = hex ? 16 : 10;
  for (; *s; s++) {
    unsigned digit;
    if (*s >= '0' && *s <= '9') digit = *s - '0';
    else if (hex && *s >= 'a' && *s <= 'f') digit = *s - 'a' + 10;
    else if (hex && *s >= 'A' && *s <= 'F') digit = *s - 'A' + 10;
    else return false;
    if (n > (INT32_MAX - digit) / radix) return false;
    n = n * radix + digit;
  }
  result = n;
  return true;
}

int Progressbar::readAddress(JsonVariantConst value, SignalAddress& result) {
  JsonString text = value.as<JsonString>();
  if (text.isNull() || text.size() != strlen(text.c_str())) return 400;
  if (text.size() > routeBudget || !result.set(text.c_str())) return 500;
  return 200;
}

int Progressbar::readConfig(JsonDocument& root, Settings& next) {
  if (root.overflowed() || !root.is<JsonObject>()) return 400;
  const char *routes[] = {"addr_out", "addr_br", "mqtt_status"};
  SignalAddress *addresses[] = {&next.addr_out, &next.addr_br, &next.mqtt_status};
  for (byte i = 0; i < 3; i++) {
    if (!root.containsKey(routes[i])) continue;
    int status = readAddress(root[routes[i]], *addresses[i]);
    if (status != 200) return status;
  }
  if (next.addr_out == "m/modes/out") next.addr_out.clear();
  if (next.addr_br == "m/modes/br") next.addr_br.clear();
  if (next.mqtt_status == "m/modes/status") next.mqtt_status.clear();
  if ((root.containsKey("br") && !readUInt(root["br"], next.br)) ||
      (root.containsKey("led_cnt") && !readUInt(root["led_cnt"], next.led_cnt)) || !next.led_cnt) return 400;
  const char *keys[] = {"addr", "mode", "mode_min", "mode_max", "color_min", "color_max", "color_val"};
  size_t count = root["addr"].size();
  if (count > maxLineCount) return 400;
  for (const char *key : keys) {
    if (!root.containsKey(key) && !count) continue;
    if (!root[key].is<JsonArray>() || root[key].size() != count) return 400;
  }
  next.count = count;
  for (byte i = 0; i < next.count; i++) {
    Row& row = next.rows[i];
    int status = readAddress(root["addr"][i], row.addr);
    if (status != 200) return status;
    if (!readUInt(root["mode"][i], row.mode) ||
        !readNumber(root["mode_min"][i], 0, row.min) || !readNumber(root["mode_max"][i], 100, row.max) ||
        row.min >= row.max || !readColor(root["color_min"][i], row.color_min) ||
        !readColor(root["color_max"][i], row.color_max) || !readColor(root["color_val"][i], row.color_val)) return 400;
  }
  return routeBytes(next) <= routeBudget ? 200 : 500;
}

bool Progressbar::copyConfig(Settings& next) {
  if (!next.addr_out.tryCopy(settings.addr_out) || !next.addr_br.tryCopy(settings.addr_br) ||
      !next.mqtt_status.tryCopy(settings.mqtt_status)) return false;
  next.br = settings.br;
  next.led_cnt = settings.led_cnt;
  next.count = settings.count;
  for (byte i = 0; i < next.count; i++) {
    const Row& from = settings.rows[i];
    Row& to = next.rows[i];
    if (!to.addr.tryCopy(from.addr)) return false;
    to.mode = from.mode;
    to.min = from.min; to.max = from.max;
    to.color_min = from.color_min; to.color_max = from.color_max; to.color_val = from.color_val;
  }
  return true;
}

int Progressbar::readForm(Settings& next, bool& edited) {
  const char *scalars[] = {"id", "addr_out", "addr_br", "mqtt_status", "br", "led_cnt", "clear_progress_modes"};
  const char *keys[] = {"mode", "mode_mode", "mode_min", "mode_max", "mode_cmin", "mode_cmax", "mode_cval"};
  bool seen[7] = {};
  byte counts[7] = {};
  if (server.args() > 255) return 400;
  for (int i = 0; i < server.args(); i++) {
    String key = server.argName(i);
    String value = server.arg(i);
    if (value.length() != strlen(value.c_str())) return 400;
    for (byte j = 0; j < 7; j++) {
      if (key != scalars[j]) continue;
      if (seen[j]) return 400;
      seen[j] = true;
      if (j == 1 || j == 2) {
        if (!(j == 1 ? settings.addr_out : settings.addr_br).matches(value)) return 400;
      } else if (j == 3) {
        if (value.length() > routeBudget || !next.mqtt_status.set(value)) return 500;
        edited = true;
      } else if (j == 4 || j == 5) {
        byte& number = j == 4 ? next.br : next.led_cnt;
        if (!parseUInt(value.c_str(), number) || (j == 5 && !number)) return 400;
        edited = true;
      } else if (j == 6 && value != "1") return 400;
    }
    for (byte j = 0; j < 7; j++) {
      if (key != keys[j] && key != String(keys[j]) + "[]") continue;
      if (counts[j] >= maxLineCount) return 400;
      Row& row = next.rows[counts[j]++];
      if (j == 0) {
        if (value.length() > routeBudget || !row.addr.set(value)) return 500;
      } else {
        const char *text = value.c_str();
        if (j == 1 && !parseUInt(text, row.mode)) return 400;
        if (j == 2 && !parseNumber(text, 0, row.min)) return 400;
        if (j == 3 && !parseNumber(text, 100, row.max)) return 400;
        if (j >= 4 && !parseColor(text, true,
              j == 4 ? row.color_min : j == 5 ? row.color_max : row.color_val)) return 400;
      }
    }
  }
  for (byte i = 1; i < 7; i++) if (counts[i] != counts[0]) return 400;
  if (seen[6] && counts[0]) return 400;
  if (seen[6] || counts[0]) {
    next.count = counts[0];
    edited = true;
    for (byte i = 0; i < next.count; i++)
      if (next.rows[i].min >= next.rows[i].max) return 400;
  }
  return routeBytes(next) <= routeBudget ? 200 : 500;
}

bool Progressbar::sameRow(const Row& a, const Row& b) {
  return a.addr.matches(b.addr) && a.mode == b.mode && a.min == b.min && a.max == b.max &&
         a.color_min == b.color_min && a.color_max == b.color_max && a.color_val == b.color_val;
}

bool Progressbar::changed(const Settings& next) {
  if (next.count != settings.count || next.br != settings.br || next.led_cnt != settings.led_cnt ||
      next.mqtt_status != settings.mqtt_status) return true;
  for (byte i = 0; i < next.count; i++) if (!sameRow(next.rows[i], settings.rows[i])) return true;
  return false;
}

bool Progressbar::writeConfig(JsonDocument& root, const Settings& config, bool response) {
  const char *routes[] = {"addr_out", "addr_br", "mqtt_status"};
  const SignalAddress *addresses[] = {&config.addr_out, &config.addr_br, &config.mqtt_status};
  for (byte i = 0; i < 3; i++) {
    String text = addresses[i]->text();
    if (text.length() != addresses[i]->length() || !root[routes[i]].set(text)) return false;
  }
  root["br"] = config.br;
  root["led_cnt"] = config.led_cnt;
  if (response) root["id"] = "progressbar";
  const char *stored[] = {"addr", "mode", "mode_min", "mode_max", "color_min", "color_max", "color_val"};
  const char *form[] = {"mode", "mode_mode", "mode_min", "mode_max", "mode_cmin", "mode_cmax", "mode_cval"};
  JsonArray arrays[7];
  for (byte j = 0; j < 7; j++) arrays[j] = root.createNestedArray(response ? form[j] : stored[j]);
  for (byte i = 0; i < config.count; i++) {
    const Row& row = config.rows[i];
    String text = row.addr.text();
    if (text.length() != row.addr.length() || !arrays[0].add(text) || !arrays[1].add(row.mode) ||
        !arrays[2].add(row.min) || !arrays[3].add(row.max)) return false;
    const int colors[] = {row.color_min, row.color_max, row.color_val};
    for (byte j = 0; j < 3; j++) {
      if (response) {
        char hex[9] = {};
        if (colors[j] >= 0) snprintf(hex, sizeof(hex), "%x", unsigned(colors[j]));
        String color(hex);
        if (color.length() != strlen(hex) || !arrays[j + 4].add(color)) return false;
      } else if (!arrays[j + 4].add(colors[j])) return false;
    }
  }
  return !root.overflowed();
}

bool Progressbar::settingsResponse(const Settings& config, String& out) {
  DynamicJsonDocument root(capacity(config.count, routeBytes(config)) + 27 * config.count);
  if (!writeConfig(root, config, true)) return false;
  size_t size = measureJson(root);
  return serializeJson(root, out) == size && out.length() == size;
}

bool Progressbar::saveConfig(const Settings& config) {
  DynamicJsonDocument root(capacity(config.count, routeBytes(config)));
  return writeConfig(root, config, false) &&
         saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered);
}

void Progressbar::applyConfig(Settings& next) {
  // A replaced input must not use the old input's measurement.
  for (byte i = 0; i < next.count; i++)
    if (i >= settings.count || next.rows[i].addr != settings.rows[i].addr) val_mode[i] = NAN;
  for (byte i = next.count; i < maxLineCount; i++) {
    next.rows[i].addr = "";
    val_mode[i] = NAN;
  }
  settings = std::move(next);
  if (mode_active >= settings.count) mode_active = 0;
}

void Progressbar::load() {
  String path = "/config/" + url + ".json";
  if (!FileFS.exists(path) && !FileFS.exists(path + ".bak")) return;
  DynamicJsonDocument root(capacity(maxLineCount, routeBudget));
  std::unique_ptr<Settings> next(new (std::nothrow) Settings);
  if (!next || !copyConfig(*next) || !loadJsonFile(path, root, &recovered) || readConfig(root, *next) != 200) {
    settingsInvalid = true;
    to_debug(3, "Invalid progressbar settings");
    return;
  }
  applyConfig(*next);
}

bool Progressbar::config_http(String url_) {
  if (url_ != "/" + url) return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored settings.\"}");
    return true;
  }
  String out;
  int status = 200;
  if (server.method() == HTTP_POST) {
    std::unique_ptr<Settings> next(new (std::nothrow) Settings);
    bool edited = false;
    if (!next || !copyConfig(*next)) status = 500;
    else status = readForm(*next, edited);
    if (status == 200 && !settingsResponse(*next, out)) status = 500;
    if (status == 200 && edited && (changed(*next) || recovered)) {
      if (!saveConfig(*next)) status = 500;
      else {
        recovered = false;
        applyConfig(*next);
      }
    }
  } else if (!settingsResponse(settings, out)) status = 500;
  if (status == 400) server.send(400, "application/json", "{\"err\":\"Invalid progressbar settings.\"}");
  else if (status == 500) server.send(500, "application/json", "{\"err\":\"Data updated error.\"}");
  else server.send(200, "text/html", out);
  return true;
}

void Progressbar::loop() {
}

void Progressbar::val(JsonDocument& root) {
}

void Progressbar::update_p(byte j, int val) {
  if (val < 0) {
    pub_value(settings.addr_br, j, String(0));
  } else {
    pub_value(settings.addr_br, j, String(settings.br));
    pub_value(settings.addr_out, j, String(settings.br));
  }
}

void Progressbar::renderMode() {
  if (settingsInvalid || mode_active >= settings.count || !settings.led_cnt || !isfinite(val_mode[mode_active])) return;
  const Row& row = settings.rows[mode_active];
  int q = settings.led_cnt;
  if (row.color_val != -1) q--;
  int index = 0;
  if (val_mode[mode_active] >= row.max) index = q;
  else if (val_mode[mode_active] > row.min) {
    double d = double(row.max) - row.min;
    double d2 = double(val_mode[mode_active]) - row.min;
    index = round(q * (d2 / d));
  }
  int j = 0;
  for (; j < index; j++) update_p(j, row.color_min);
  if (row.color_val != -1) update_p(j++, row.color_val);
  for (; j < settings.led_cnt; j++) update_p(j, row.color_max);
}

void Progressbar::dataIn(const String &mqtt_str, const String &val_s) {
  if (settingsInvalid || !settings.count || !mqtt_str.length()) return;
  for (byte j = 0; j < settings.count; j++) {
    if (settings.rows[j].addr == mqtt_str) {
      // Preserve the integer conversion of the existing progress inputs.
      float v = StringToInt(val_s);
      if (val_mode[j] != v) {
        val_mode[j] = v;
        if (j == mode_active) renderMode();
      }
    }
  }
  if (settings.mqtt_status == mqtt_str) {
    long v = StringToInt(val_s);
    if (v < 0 || v >= settings.count) v = 0;
    if (mode_active != v) {
      mode_active = v;
      renderMode();
    }
  }
}

void Progressbar_Model_init() {
  const String NAME_[] = PROGRESS_BAR_NAME;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new Progressbar(i, NAME_[i]));
  }
}