
/**
 * MCP4017 module.  MCP4017 I2C digital potentiometer.
 *
 * Parameters:
 *   MCP4017_NAME                 — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class MCP4017 : public BaseModule {
public:
  MCP4017(String _name = "MCP4017");
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  void configJson();
  void load();
  int applySettings(JsonDocument& root, bool save, String* out = nullptr);
  bool settingsResponse(const SignalAddress& address, double low, double high, bool update, String& out);
  void setValue();
  
  double value = 10.0;

  SignalAddress addr_val;
  double minV = 0.0;
  double maxV = 100.0;

  const byte ADDRESS = 0b0101111;
  const byte FULL_SCALE = 0x7F;
};

MCP4017::MCP4017(String _name) {
  name = _name;
  url = "mcp4017";

  configJson();
  load();
  setValue();
}

void MCP4017::configJson() {
  DynamicJsonDocument JSON(1280);
  if (!loadJsonFile("/pages_base/mcp4017.json", JSON) || !JSON.is<JsonObject>())
    return;
  JSON["title"] = name;
  JSON["url"] = "/" + url;
  saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages);
}

void MCP4017::load() {
  DynamicJsonDocument root(1024);
  const String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200)
    return;
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (settingsInvalid)
    to_debug(3, "Invalid MCP4017 settings", "Output disabled");
}

int MCP4017::applySettings(JsonDocument& root, bool save, String* out) {
  if (!root.is<JsonObject>()) return 400;
  SignalAddress nextAddr;
  if (root.containsKey("addr_in")) {
    JsonString text = root["addr_in"].as<JsonString>();
    if (text.isNull() || strlen(text.c_str()) != text.size()) return 400;
    if (!nextAddr.set(text.c_str())) return 500;
  } else if (save && !nextAddr.tryCopy(addr_val)) return 500;

  if (nextAddr == "m/mcp4017/val") nextAddr.clear();
  double nextMin = minV, nextMax = maxV;
  const char *keys[] = {"min", "max"};
  double *limits[] = {&nextMin, &nextMax};
  for (byte i = 0; i < 2; i++) {
    if (!root.containsKey(keys[i])) continue;
    JsonString raw = root[keys[i]].as<JsonString>();
    if (!raw.isNull() && strlen(raw.c_str()) != raw.size()) return 400;
    String text = root[keys[i]].as<String>();
    char *end;
    double n = strtod(text.c_str(), &end);
    if (end == text.c_str() || end != text.c_str() + text.length() || !isfinite(n))
      return 400;
    *limits[i] = n;
  }
  if (nextMin >= nextMax || !isfinite(nextMax - nextMin)) return 400;

  bool changed = nextAddr != addr_val || nextMin != minV || nextMax != maxV;
  if (save && (changed || recovered)) {
    root.clear();
    String text = nextAddr.text();
    if (text.length() != nextAddr.length() || !root["addr_in"].set(text)) return 500;
    root["min"] = nextMin;
    root["max"] = nextMax;
    // Check the range at the precision used in the stored JSON.
    for (byte i = 0; i < 2; i++) {
      char text[48];
      size_t size = serializeJson(root[keys[i]], text, sizeof(text));
      if (!size || size >= sizeof(text)) return 500;
      char *end;
      double n = strtod(text, &end);
      if (end == text || end != text + size || !isfinite(n)) return 400;
      *limits[i] = n;
    }
    if (nextMin >= nextMax || !isfinite(nextMin) || !isfinite(nextMax) ||
        !isfinite(nextMax - nextMin)) return 400;
    changed = nextAddr != addr_val || nextMin != minV || nextMax != maxV;
  }
  if (save) {
    if (!out || !settingsResponse(nextAddr, nextMin, nextMax, true, *out)) return 500;
    if ((changed || recovered) &&
        !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered))
      return 500;
    recovered = false;
  }
  if (changed) {
    addr_val = std::move(nextAddr);
    minV = nextMin;
    maxV = nextMax;
  }
  return 200;
}

bool MCP4017::settingsResponse(const SignalAddress& address, double low, double high, bool update, String& out) {
  DynamicJsonDocument response(1280);
  String text = address.text();
  if (text.length() != address.length() || !response["addr"].set(text)) return false;
  response["min"] = low;
  response["max"] = high;
  response["val"] = value;
  if (update) response["msg"] = "Data updated.";
  size_t expected = response.overflowed() ? 0 : measureJson(response);
  return expected && serializeJson(response, out) == expected && out.length() == expected;
}

bool MCP4017::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored MCP4017 settings\"}");
    return true;
  }

  String out;
  bool update = server.method() == HTTP_POST &&
    (server.hasArg("addr") || server.hasArg("min") || server.hasArg("max"));
  if (update) {
    DynamicJsonDocument root(1024);
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      if (key == "addr") key = "addr_in";
      else if (key != "min" && key != "max") continue;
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
  } else if (!settingsResponse(addr_val, minV, maxV, false, out)) {
    server.send(500, "application/json", "{\"err\":\"Data read failed\"}");
    return true;
  }
  server.send(200, "text/html", out);
  return true;
}

void MCP4017::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "out.analog";
  data["min"] = minV;
  data["max"] = maxV;
  data["val"] = value;
  if (!settingsInvalid) data["mqtt"] = addr_val;
}

void MCP4017::setValue() {
  if (settingsInvalid || !isfinite(value) || minV >= maxV)
    return;
  if (value < minV)
    value = minV;
  if (value > maxV)
    value = maxV;
  byte v = (value - minV) / (maxV - minV) * FULL_SCALE;

  Wire.beginTransmission(ADDRESS);
  Wire.write(v);
  Wire.endTransmission();
}

void MCP4017::dataIn(const String &addr, const String &val) {
  if (settingsInvalid) return;
  if (addr == "l" + url || (!addr_val.empty() && addr == addr_val)) {
    char *end;
    double n = strtod(val.c_str(), &end);
    if (end == val.c_str() || end != val.c_str() + val.length() || !isfinite(n))
      return;
    value = n;
    setValue();
    return;
  }
}

void MCP4017_init() {
#ifdef MCP4017_NAME
  addModel(new MCP4017(MCP4017_NAME));
#else
  addModel(new MCP4017());
#endif
}