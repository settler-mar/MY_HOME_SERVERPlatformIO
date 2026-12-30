
/**
 * bme280 module.  BME280 temperature / humidity / pressure sensor (I2C).
 *
 * Dependencies: BME_280_NAME, LOACAL_DO
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class Bme280Model : public BaseModule {
public:
  Bme280Model(uint8_t addr_, String name_ = "BME280");
  Bme280Model(String name_ = "BME280");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  bool recovered = false;
  unsigned long prev_period = 0;
  void configJson();
  void init();
  String baseJson = "/pages_base/bme280.json";
  uint8_t addr;

  float temp = 0;
  float pre = 0;
  float hum = 0;

  Adafruit_BME280 bme;

  SignalAddress mqtt_temp;
  SignalAddress mqtt_pre;
  SignalAddress mqtt_hum;

  boolean active;
  int interval;
};

void Bme280Model::configJson() {
  File configFile = FileFS.open(baseJson, "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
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

void Bme280Model::init() {
  url = "bme280-" + PrintBytes(addr);

  if (!bme.begin(addr)) {
    to_debug(3, "Could not find a valid BME280(" + PrintBytes(addr) + ") sensor, check wiring! ");
    active = false;
  }

  interval = 3;

  configJson();

  DynamicJsonDocument root(1024);

  const String path = "/config/" + url + ".json";
  if (!loadJsonFile(path, root, &recovered) && (FileFS.exists(path) || !loadJsonFile("/bme280.json", root))) {
    to_debug(3, "bme280 read cofig", "parseObject() failed");
  }
  else {
    loadStr(mqtt_temp, "mqtt_temp", root);
    if (mqtt_temp.matches("/home/" + url + "/temp")) mqtt_temp.clear();
    loadStr(mqtt_pre, "mqtt_pre", root);
    if (mqtt_pre.matches("/home/" + url + "/pre")) mqtt_pre.clear();
    loadStr(mqtt_hum, "mqtt_hum", root);
    if (mqtt_hum.matches("/home/" + url + "/hum")) mqtt_hum.clear();

    interval = StringToInt(root["interval"].as<String>());
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  to_debug(2, "BME280(" + PrintBytes(addr) + ") init", String(name));
}

Bme280Model::Bme280Model(String name_) {
  name = name_;
  addr = BME280_ADDRESS;
  init();
}

Bme280Model::Bme280Model(uint8_t addr_, String name_) {
  name = name_;
  addr = addr_;
  init();
}

bool Bme280Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval")) {
    if (server.hasArg("mqtt_temp")) {
      mqtt_temp = server.arg("mqtt_temp");
      if (mqtt_temp.matches("/home/" + url + "/temp")) mqtt_temp.clear();
    }
    if (server.hasArg("mqtt_pre")) {
      mqtt_pre = server.arg("mqtt_pre");
      if (mqtt_pre.matches("/home/" + url + "/pre")) mqtt_pre.clear();
    }
    if (server.hasArg("mqtt_hum")) {
      mqtt_hum = server.arg("mqtt_hum");
      if (mqtt_hum.matches("/home/" + url + "/hum")) mqtt_hum.clear();
    }

    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  root["mqtt_temp"] = mqtt_temp;
  root["mqtt_pre"] = mqtt_pre;
  root["mqtt_hum"] = mqtt_hum;

  root["interval"] = interval;

  if (server.hasArg("interval")) {
    if (saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) {
      recovered = false;
      root["msg"] = "Data updated.";
    } else
      root["err"] = "Data updated error.";
  }

  root["val_temp"] = temp;
  root["val_pre"] = pre;
  root["val_hum"] = hum;

#ifdef LOACAL_DO
  root["local_name_temp"] = url + ".temp";
  root["local_name_pre"] = url + ".pre";
  root["local_name_hum"] = url + ".hum";
#endif

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean Bme280Model::sensor() {
  sensor_test(interval);

  temp = bme.readTemperature();
  hum = bme.readHumidity();

  pre = (float)bme.readPressure();
  if (PRESSURE_TYPE == 2) {
    pre = pre / 133.322;
  }

  if (active) {
    pub_value(mqtt_temp, temp);
    pub_value(mqtt_hum, hum);
    pub_value(mqtt_pre, pre);
  }ModelSetLocalStart(url + ".temp", temp);
  ModelSetLocalStart(url + ".hum", hum);
  ModelSetLocalStart(url + ".pre", pre);
  return true;
}

void Bme280Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp";
    data["type"] = "in.analog";
    data["val"] = temp;
    data["units"] = "*C";
    if (mqtt_temp.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_temp;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".pre";
    data["type"] = "in.analog";
    data["val"] = pre;
    data["units"] = PRESSURE_TXT;
    if (mqtt_pre.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_pre;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".hum";
    data["type"] = "in.analog";
    data["val"] = hum;
    data["units"] = "%";
    if (mqtt_hum.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_hum;
  }
}

void Bme280Model_init() {
  constexpr uint8_t BME_ADDR[] = BME_280;
#ifdef BME_280_NAME
  const String BME_280_NAME_[] = BME_280_NAME;
#endif

  int cnt = COUNT(BME_ADDR);
  for (int i = 0; i < cnt; i++) {
#ifdef BME_280_NAME
    if (BME_ADDR[i] == 0) {
      addModel(new Bme280Model(BME_280_NAME_[i]));
    }
    else {
      addModel(new Bme280Model(BME_ADDR[i], BME_280_NAME_[i]));
    }
#else
    if (BME_ADDR[i] == 0) {
      addModel(new Bme280Model());
    }
    else {
      addModel(new Bme280Model(BME_ADDR[i]));
    }
#endif
  }
}