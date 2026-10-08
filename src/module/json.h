
/**
 * json module.  Expose JSON structures as addressable values.
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class JSON_Model : public BaseModule {
public:
  JSON_Model(String _name = "JSON", byte i = 0);
  void loop();
  bool config_http(String url);
  void dataIn(String, String);

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save();

  String baseJson = "/pages_base/json.json";

  String addr_in = "m/JSON_Model/val";

  byte var_cnt = 0;
  int var_type[20];
  String var_addr[20];
  String var_name[20];

  String var_val_str[20];
  float var_val_number[20];

  byte nead_send = 0;

  String pr_out = "";

  String not_processed_part = "";
};

JSON_Model::JSON_Model(String _name, byte i) {
  name = _name;
  url = "json" + String(i);

  configJson();
  load();
  init();
}

boolean JSON_Model::configJson() {
  tryLoad("JSON page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

boolean JSON_Model::load() {
  tryLoad("JSON load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_in, "addr_in", root);

  var_cnt = root["vars"].size();
  for (byte i = 0; i < var_cnt; i++) {
    JsonObject taskEl = root["vars"][i];
    loadInt(var_type[i], "type", taskEl);
    loadStr(var_addr[i], "addr", taskEl);
    loadStr(var_name[i], "name", taskEl);
  }
}

bool JSON_Model::save() {
  DynamicJsonDocument root(1024);

  varToDict(addr_in, "addr_in", root);

  JsonArray vars = root.createNestedArray("vars");
  for (byte i = 0; i < var_cnt; i++) {
    JsonObject varEl = vars.createNestedObject();

    varToDict(var_type[i], "type", varEl);
    varToDict(var_addr[i], "addr", varEl);
    varToDict(var_name[i], "name", varEl);
  }

  trySave("Json save config", "/config/" + url + ".json", root);
  return true;
}

void JSON_Model::init() {
  subscribe_value(addr_in);
  for (byte j = 0; j < var_cnt; j++) {
    subscribe_value(var_addr[j]);
  }
}

void JSON_Model::loop() {
  if (!nead_send) return;
  nead_send--;
  if (nead_send) return;

  // формируем и отправляем json
  DynamicJsonDocument root(1024);
  for (byte i = 0; i < var_cnt; i++) {
    if (var_type[i] == 1) { // str
      root[var_name[i]] = var_val_str[i];
    }elif(var_type[i] == 2) { //number
      root[var_name[i]] = var_val_number[i];
    }
  }


  serializeJson(root, pr_out);
  pub_value_t(addr_in, pr_out);
}

bool JSON_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id")) {
    serverGetStr(addr_in, "addr_in");

    serverGetArrStr(var_name, "vars", "vars[]", var_cnt);
    byte serverGetArrInt(var_type, "vars_type", "vars_type[]", cnt_t);
    serverGetArrStr(var_addr, "vars_addr", "vars_addr[]", cnt_t);

    if (!save()) {
      init();
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      root["msg"] = "Data updated.";
    }
  }

  varToDict(url, "id", root);
  varToDict(addr_in, "addr_in", root);

  varToDictArr(var_name, "vars", var_cnt, root);
  varToDictArr(var_type, "vars_type", var_cnt, root);
  varToDictArr(var_addr, "vars_addr", var_cnt, root);
  {
    JsonArray param_ = root.createNestedArray("vars_val");
    for (byte i = 0; i < var_cnt; i++) {
      if (var_type[i] == 1) { // str
        param_.add(var_val_str[i]);
      }elif(var_type[i] == 2) { //number
        param_.add(var_val_number[i]);
      }
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void JSON_Model::dataIn(String addr, String val) {
  if ((addr == addr_in) && (val != pr_out)) {
    DynamicJsonDocument json(2048);
    deserializeJson(json, val);
    if (json.isNull()) {
      return;
    }
    for (byte i = 0; i < var_cnt; i++) {
      if (!json.containsKey(var_name[i])) continue;

      if (var_type[i] == 1) { // str
        var_val_str[i] = json[var_name[i]].as<String>();
      }elif(var_type[i] == 2) { //number
        var_val_number[i] = json[var_name[i]].as<float>();
      }
      json.remove(var_name[i]);
    }
    serializeJson(json, not_processed_part);
    not_processed_part.remove(0, 1);
    not_processed_part.remove(not_processed_part.length() - 2, 1);
    return;
  }

  for (byte i = 0; i < var_cnt; i++) {
    if (addr != var_addr[i]) continue;
    if (var_type[i] == 1) { // str
      var_val_str[i] = val;
    }elif(var_type[i] == 2) { //number
      var_val_number[i] = StringToFloat(val);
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