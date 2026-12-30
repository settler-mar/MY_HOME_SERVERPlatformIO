
/**
 * json module.  Expose JSON structures as addressable values.
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class JSON_Model : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    if (settingsInvalid) return;
    out.add(addr_in);
    for (byte j = 0; j < var_cnt; j++)
      out.add(var_addr[j]);
  }
#endif
  JSON_Model(String _name = "JSON", byte i = 0);
  void loop();
  bool config_http(String url);
  void dataIn(const String &, const String &);

private:
  boolean configJson();
  boolean load();
  void init();
  struct Variable {
    int type;
    SignalAddress addr;
    String name;
    bool changed = false;
  };
  int applyConfig(JsonDocument &root, bool persist, String *out = nullptr);
  bool settingsResponse(const SignalAddress &input, byte count, const Variable *vars,
                        bool inputChanged, bool update, String &out);
  bool recovered = false;
  bool settingsInvalid = false;
  static float numberValue(const char *text);

  String baseJson = "/pages_base/json.json";

  SignalAddress addr_in;

  byte var_cnt = 0;
  int var_type[20] = {};
  SignalAddress var_addr[20];
  String var_name[20];

  String var_val_str[20];
  float var_val_number[20];

  byte nead_send = 0;

  String pr_out = "";

};

JSON_Model::JSON_Model(String _name, byte i) {
  name = _name;
  url = "json" + String(i);
  for (byte j = 0; j < COUNT(var_val_number); j++)
    var_val_number[j] = NAN;

  configJson();
  load();
  if (!settingsInvalid) init();
}

boolean JSON_Model::configJson() {
  DynamicJsonDocument JSON(2304);
  if (!loadJsonFile(baseJson, JSON) || !JSON.is<JsonObject>() ||
      !JSON["title"].set(name) || !JSON["url"].set("/" + url))
    return false;
  return saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages);
}

boolean JSON_Model::load() {
  String path = "/config/" + url + ".json";
  DynamicJsonDocument root(1024);
  if (loadJsonFile(path, root, &recovered) && applyConfig(root, false) == 200)
    return true;
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (settingsInvalid) to_debug(3, "Invalid JSON settings", "Routes disabled");
  return !settingsInvalid;
}

bool JSON_Model::settingsResponse(const SignalAddress &input, byte count, const Variable *vars,
                                  bool inputChanged, bool update, String &out) {
  DynamicJsonDocument response(4096);
  String address = input.text();
  if (address.length() != input.length() || !response["id"].set(url) ||
      !response["addr_in"].set(address)) return false;
  if (update && !response["msg"].set("Data updated.")) return false;
  JsonArray names = response.createNestedArray("vars");
  JsonArray types = response.createNestedArray("vars_type");
  JsonArray addresses = response.createNestedArray("vars_addr");
  JsonArray values = response.createNestedArray("vars_val");
  for (byte i = 0; i < count; i++) {
    const SignalAddress &route = vars ? vars[i].addr : var_addr[i];
    int type = vars ? vars[i].type : var_type[i];
    address = route.text();
    if (address.length() != route.length() ||
        !names.add(vars ? vars[i].name : var_name[i]) || !types.add(type) ||
        !addresses.add(address)) return false;
    bool reset = inputChanged || (vars && vars[i].changed);
    if (type == 1) {
      if (reset ? !values.add("") : !values.add(var_val_str[i])) return false;
    } else if (reset || !isfinite(var_val_number[i])) {
      if (!values.add(nullptr)) return false;
    } else if (!values.add(var_val_number[i])) return false;
  }
  if (response.overflowed()) return false;
  size_t size = measureJson(response);
  return serializeJson(response, out) == size && out.length() == size;
}

int JSON_Model::applyConfig(JsonDocument &root, bool persist, String *out) {
  if (root.overflowed()) return 500;
  bool hasVars = root.containsKey("vars");
  if (!root.is<JsonObject>() || (hasVars && !root["vars"].is<JsonArray>()) ||
      root["vars"].size() > COUNT(var_type))
    return 400;

  SignalAddress input;
  if (root.containsKey("addr_in")) {
    JsonString address = root["addr_in"].as<JsonString>();
    if (address.isNull() || address.size() != strlen(address.c_str())) return 400;
    if (!input.set(address.c_str())) return 500;
  } else if (!input.tryCopy(addr_in)) return 500;
  if (input == "m/JSON_Model/val") input.clear();

  byte count = hasVars ? root["vars"].size() : var_cnt;
  std::unique_ptr<Variable[]> vars(hasVars && count ? new (std::nothrow) Variable[count] : nullptr);
  if (hasVars && count && !vars) return 500;

  bool inputChanged = !addr_in.matches(input);
  bool changed = inputChanged || count != var_cnt;
  for (byte i = 0; hasVars && i < count; i++) {
    JsonObject row = root["vars"][i];
    if (row.isNull()) return 400;
    JsonVariant type = row["type"];
    if (type.is<int>()) vars[i].type = type.as<int>();
    else {
      JsonString text = type.as<JsonString>();
      if (text.size() != 1 || !text.c_str()) return 400;
      vars[i].type = text.c_str()[0] - '0';
    }
    if (vars[i].type != 1 && vars[i].type != 2) return 400;

    JsonString address = row.containsKey("addr") ? row["addr"].as<JsonString>() : JsonString("");
    JsonString name = row.containsKey("name") ? row["name"].as<JsonString>() : JsonString("");
    if (address.isNull() || address.size() != strlen(address.c_str()) ||
        name.isNull() || name.size() != strlen(name.c_str())) return 400;
    if (!vars[i].addr.set(address.c_str())) return 500;
    vars[i].name = name.c_str();
    if (vars[i].name.length() != name.size()) return 500;

    vars[i].changed = i >= var_cnt || var_type[i] != vars[i].type ||
                      !var_addr[i].matches(vars[i].addr) || var_name[i] != vars[i].name;
    changed = changed || vars[i].changed;
  }

  if (out && !settingsResponse(input, count, vars.get(), inputChanged, true, *out)) return 500;
  if (persist && (changed || recovered)) {
    root.clear();
    String address = input.text();
    if (address.length() != input.length() || !root["addr_in"].set(address)) return 500;
    JsonArray rows = root.createNestedArray("vars");
    for (byte i = 0; i < count; i++) {
      JsonObject row = rows.createNestedObject();
      const SignalAddress &route = vars ? vars[i].addr : var_addr[i];
      address = route.text();
      if (address.length() != route.length() || !row["addr"].set(address) ||
          !row["type"].set(vars ? vars[i].type : var_type[i]) ||
          !row["name"].set(vars ? vars[i].name : var_name[i])) return 500;
    }
    if (root.overflowed() ||
        !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) return 500;
    recovered = false;
  }

  if (changed) {
    addr_in = std::move(input);
    for (byte i = 0; i < count; i++) {
      if (inputChanged || (vars && vars[i].changed)) {
        var_val_str[i] = "";
        var_val_number[i] = NAN;
      }
      if (vars) {
        var_type[i] = vars[i].type;
        var_addr[i] = std::move(vars[i].addr);
        var_name[i] = std::move(vars[i].name);
      }
    }
    var_cnt = count;
    nead_send = 0;
    pr_out = "";
    if (persist) init();
  }
  return 200;
}

void JSON_Model::init() {
  mqttRequestTopics();
}

void JSON_Model::loop() {
  if (settingsInvalid || !nead_send) return;
  nead_send--;
  if (nead_send) return;

  // формируем и отправляем json
  DynamicJsonDocument root(1024);
  for (byte i = 0; i < var_cnt; i++) {
    if (var_type[i] == 1) { // str
      root[var_name[i]] = var_val_str[i];
    }elif(var_type[i] == 2) { //number
      if (isfinite(var_val_number[i]))
        root[var_name[i]] = var_val_number[i];
      else root[var_name[i]] = nullptr;
    }
  }


  if (root.overflowed()) return;
  String out;
  size_t size = measureJson(root);
  if (serializeJson(root, out) != size || out.length() != size) return;
  pr_out = std::move(out);
  pub_value_t(addr_in, pr_out);
}

bool JSON_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored settings.\"}");
    return true;
  }

  String out;
  int status = 200;
  if (server.method() == HTTP_POST) {
    DynamicJsonDocument root(1024);
    root.to<JsonObject>();
    const char *keys[][2] = {{"vars", "vars[]"}, {"vars_type", "vars_type[]"}, {"vars_addr", "vars_addr[]"}};
    byte counts[3] = {};
    bool hasId = false, hasInput = false, clearVars = false;
    if (server.args() > 255) status = 400;
    for (int i = 0; status == 200 && i < server.args(); i++) {
      String key = server.argName(i);
      if (key == "id" || key == "addr_in" || key == "clear_vars") {
        String value = server.arg(i);
        if (value.length() != strlen(value.c_str())) status = 400;
        else if (key == "id") {
          if (hasId) status = 400;
          hasId = true;
        } else if (key == "addr_in") {
          if (hasInput) status = 400;
          else if (!root["addr_in"].set(value)) status = 500;
          hasInput = true;
        } else {
          if (clearVars || value != "1") status = 400;
          clearVars = true;
        }
      }
      for (byte j = 0; j < COUNT(keys); j++) {
        if (key != keys[j][0] && key != keys[j][1]) continue;
        if (++counts[j] > COUNT(var_type)) status = 400;
        String value = server.arg(i);
        if (value.length() != strlen(value.c_str()) ||
            (j == 1 && value != "1" && value != "2")) status = 400;
      }
    }
    if (counts[1] != counts[0] || counts[2] != counts[0] ||
        (clearVars && counts[0])) status = 400;

    if (status == 200 && (clearVars || counts[0])) {
      JsonArray vars = root.createNestedArray("vars");
      for (byte i = 0; i < counts[0]; i++) vars.createNestedObject();
      counts[0] = counts[1] = counts[2] = 0;
      for (int i = 0; status == 200 && i < server.args(); i++) {
        String key = server.argName(i);
        if (key == keys[0][0] || key == keys[0][1]) {
          if (!vars[counts[0]++]["name"].set(server.arg(i))) status = 500;
        } else if (key == keys[1][0] || key == keys[1][1]) {
          if (!vars[counts[1]++]["type"].set(server.arg(i).c_str()[0] - '0')) status = 500;
        } else if (key == keys[2][0] || key == keys[2][1]) {
          if (!vars[counts[2]++]["addr"].set(server.arg(i))) status = 500;
        }
      }
    }
    if (status == 200) {
      if (root.overflowed()) status = 500;
      else if (hasInput || root.containsKey("vars")) status = applyConfig(root, true, &out);
    }
  }
  if (status == 200 && !out.length() &&
      !settingsResponse(addr_in, var_cnt, nullptr, false, false, out)) status = 500;

  if (status == 400)
    server.send(400, "application/json", "{\"err\":\"Invalid JSON settings.\"}");
  else if (status == 500)
    server.send(500, "application/json", "{\"err\":\"Data updated error.\"}");
  else server.send(200, "text/html", out);
  return true;
}

float JSON_Model::numberValue(const char *text) {
  if (!text || !*text) return NAN;
  char *end;
  float value = strtod(text, &end);
  if (end == text) return NAN;
  while (*end && isspace((unsigned char)*end)) end++;
  return !*end && isfinite(value) ? value : NAN;
}

void JSON_Model::dataIn(const String &addr, const String &val) {
  if (settingsInvalid) return;
  if (addr == addr_in) {
    if (val == pr_out) return;
    DynamicJsonDocument json(2048);
    if (deserializeJson(json, val) || json.overflowed() || !json.is<JsonObject>()) {
      return;
    }
    for (byte i = 0; i < var_cnt; i++) {
      if (!json.containsKey(var_name[i])) continue;

      if (var_type[i] == 1) { // str
        var_val_str[i] = json[var_name[i]].as<String>();
      }elif(var_type[i] == 2) { //number
        JsonVariant value = json[var_name[i]];
        if (value.is<float>()) var_val_number[i] = value.as<float>();
        else {
          JsonString text = value.as<JsonString>();
          var_val_number[i] = !text.isNull() && text.size() == strlen(text.c_str())
                                ? numberValue(text.c_str()) : NAN;
        }
      }
      json.remove(var_name[i]);
    }
    return;
  }

  for (byte i = 0; i < var_cnt; i++) {
    if (addr != var_addr[i]) continue;
    if (var_type[i] == 1) { // str
      var_val_str[i] = val;
    }elif(var_type[i] == 2) { //number
      const char *text = val.c_str();
      var_val_number[i] = text && val.length() == strlen(text) ? numberValue(text) : NAN;
    }
    if (!nead_send)nead_send = 3;
  }
}

void JSON_PARSER_Model_init() {
  const String NAME_[] = JSON_PARSER;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new JSON_Model(NAME_[i], i));
  }
}
