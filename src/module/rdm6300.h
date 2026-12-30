
/**
 * rdm6300 module.  RDM6300 125 kHz RFID reader (UART).
 *
 * Parameters:
 *   RDM6300_NAME                 — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class RDM6300Model : public BaseModule {
public:
  RDM6300Model(String name_ = "RDM6300");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  bool recovered = false;
  void configJson();
  String baseJson = "/pages_base/rdm6300.json";
  String value = "";
  String buff;
  float interval = 0.5;
  int time = 0;
  SignalAddress mqtt;
};

void RDM6300Model::configJson() {
  File configFile = FileFS.open(baseJson, "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file", baseJson);
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(1024);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }serializeJson(JSON, configFile);
  return;
}

RDM6300Model::RDM6300Model(String name_) {
  name = name_;
  url = "RDM6300";

  if (debug_lavel < 2) {
    debug_lavel = 2;
  }RDM6300_.begin(9600);

  configJson();

  DynamicJsonDocument root(1024);

  const String path = "/config/" + url + ".json";
  if (!loadJsonFile(path, root, &recovered) && (FileFS.exists(path) || !loadJsonFile("/rdm6300.json", root))) {
    to_debug(3, "RDM6300 read cofig", "parseObject() failed");
  }
  else {
    loadStr(mqtt, "mqtt", root);
    if (mqtt == "/RDM6300") mqtt.clear();
    interval = StringToFloat(root["interval"].as<String>());
  }

  to_debug(2, "RDM6300 init", name_);
}

bool RDM6300Model::config_http(String url_) {
  /*Serial.println();
    Serial.println(url_);
    Serial.println(url);*/
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id")) {
    if (server.hasArg("mqtt")) {
      mqtt = server.arg("mqtt");
      if (mqtt == "/RDM6300") mqtt.clear();
    }
    interval = StringToFloat(server.arg("interval"));
  }

  root["mqtt"] = mqtt;
  root["interval"] = interval;

  if (server.hasArg("id")) {
    if (saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) {
      recovered = false;
      root["msg"] = "Data updated.";
    } else
      root["err"] = "Data updated error.";
  }

  root["val"] = value;
  root["id"] = url;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void RDM6300Model::loop() {
  byte buf;
  String value_;
  while (RDM6300_.available() > 0) {
    buf = RDM6300_.read();

    if (buf == 0x03) {
      value_ = buff;
      buff = "";
    } elif(buf == 0x02) {
      buff = "";
      continue;
    }
    else {
      buff += char(buf);
      continue;
    }

    if (value_ == 0 || (value_ == value && time < pulse_perion * interval)) {
    }
    else {
      value = value_;
      time = 0;

      pub_value(mqtt, value);
      ModelSetLocalStart(url, value);
    }  
}

  if (time < pulse_perion * interval)
    time++;
}

void RDM6300Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = value;
  if (mqtt.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt;
}

void RDM6300Model_init() {
#ifdef RDM6300_NAME
  addModel(new RDM6300Model(RDM6300_NAME));
#else
  addModel(new RDM6300Model());
#endif
}