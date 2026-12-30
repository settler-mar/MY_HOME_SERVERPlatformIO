
/**
 * test module.  Diagnostic test harness.
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class FPM_Model : public BaseModule {
public:
  FPM_Model(String _name = "fpm");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save();

  String baseJson = "/pages_base/fpm.json";

  byte color = 0;
  String value = "0000";
  byte dot = 0;

  SignalAddress addr_val;
  SignalAddress addr_color;
};

FPM_Model::FPM_Model(String _name) {
  name = _name;
  url = "fpm";

  configJson();
  load();
  init();
}

boolean FPM_Model::configJson() {
  tryLoad("FPM page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

boolean FPM_Model::load() {
  tryLoad("FPM load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_val, "mqtt", root);
  if (addr_val == "m/FPM_Model/val") addr_val.clear();
  loadInt(dot, "dot", root);
}

bool FPM_Model::save() {
  DynamicJsonDocument root(1024);

  varToDict(addr_val, "mqtt", root);
  varToDict(dot, "interval", root);

  trySave("FPM save config", "/config/" + url + ".json", root);
  return true;
}

void FPM_Model::init() {
}

void FPM_Model::loop() {
}

bool FPM_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("dot")) {
    addr_val = server.arg("addr_val");
    dot = StringToInt(server.arg("dot"));
  }

  root["dot"] = dot;
  root["addr_val"] = addr_val;

  if (server.hasArg("dot")) {
    if (!save()) {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      root["msg"] = "Data updated.";
    }
  }

  root["val"] = 1;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void FPM_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url + ".color";
  data["type"] = "out.color";
  data["val"] = 15;
  //data["mqtt"]=addr;
}

void FPM_Model::dataIn(const String &addr, const String &val) {
}

void FPM_Model_init() {
  const String NAME_[] = FPM_CTRL;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new FPM_Model(NAME_[i]));
  }
}