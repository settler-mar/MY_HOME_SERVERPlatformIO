
/**
 * bh1750 module.  BH1750 ambient-light sensor (I2C, lux).
 *
 * Parameters:
 *   BH1750_NAME                  — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class BH1750Model : public BaseModule {
public:
  BH1750Model(uint8_t addr_, String name_ = "BH1750");
  BH1750Model(String name_ = "BH1750");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  bool recovered = false;
  unsigned long prev_period = 0;
  void configJson();
  void init();
  String baseJson = "/pages_base/bh1750.json";
  uint8_t addr;

  uint16_t lux = 0;

  BH1750 bme;

  SignalAddress mqtt;
  boolean active = false;
  int interval;
};

void BH1750Model::configJson() {
  DynamicJsonDocument JSON(1024);
  if (!loadJsonFile(baseJson, JSON) || !JSON.is<JsonObject>()) {
    to_debug(3, "Failed to read BH1750 page");
    return;
  }

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  if (!saveJsonFileAtomic("/pages/" + url + ".json", JSON))
    to_debug(3, "Failed to save BH1750 page");
}

void BH1750Model::init() {
  url = "bh1750-" + PrintBytes(addr);

  if (addr > 0) {
    bme.setArrd(addr);
  }

  if (!bme.begin()) {
    to_debug(3, "Could not find a valid BH1750(" + PrintBytes(addr) + ") sensor, check wiring! ");
    active = false;
  }

  interval = 3;

  configJson();

  DynamicJsonDocument root(1024);

  if (!loadJsonFile("/config/" + url + ".json", root, &recovered)) {
    to_debug(3, "BH1750 read cofig", "parseObject() failed");
  }
  else {
    loadStr(mqtt, "mqtt", root);
    if (mqtt.matches("/home/" + url)) mqtt.clear();
    interval = StringToInt(root["interval"].as<String>());
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  to_debug(2, "BH1750(" + PrintBytes(addr) + ") init", String(name));
}

BH1750Model::BH1750Model(String name_) {
  name = name_;
  addr = 0x23;
  init();
}

BH1750Model::BH1750Model(uint8_t addr_, String name_) {
  name = name_;
  addr = addr_;
  init();
}

bool BH1750Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  const bool post = server.method() == HTTP_POST;
  const bool update = post && server.hasArg("interval");
  if (post && ((server.hasArg("mqtt") && !mqtt.matches(server.arg("mqtt"))) ||
      (server.hasArg("addr_out") && server.arg("addr_out") != "l" + url))) {
    server.send(400, "application/json", "{\"err\":\"Light address is read-only.\"}");
    return true;
  }

  root["mqtt"] = mqtt;
  int nextInterval = interval;
  if (update) {
    nextInterval = StringToInt(server.arg("interval"));
    if (nextInterval < MIN_INTERVAL)
      nextInterval = 3;
  }
  root["interval"] = nextInterval;

  if (update) {
    if (saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) {
      recovered = false;
      interval = nextInterval;
      active = true;
      root["msg"] = "Data updated.";
    } else {
      root["interval"] = interval;
      root["err"] = "Data updated error.";
    }
  }

  root.remove("mqtt");
  root["val"] = lux;
  root["local_name"] = url;
  root["addr_out"] = "l" + url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean BH1750Model::sensor() {
  sensor_test(interval);

  lux = bme.readLightLevel();

  if (active) {
    pub_value(mqtt, String(lux));
  }ModelSetLocalStart(url, lux);
  return true;
}

void BH1750Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = lux;
  data["units"] = "lux";
  data["min"] = 0;
  data["max"] = 65535;
  if (mqtt.route() != SignalAddress::Route::Unknown)
    data["mqtt"] = mqtt;
}

void BH1750Model_init() {
  constexpr uint8_t ADDR[] = BH1750_ADDR;
#ifdef BH1750_NAME
  const String NAME_[] = BH1750_NAME;
#endif

  int cnt = COUNT(ADDR);
  for (int i = 0; i < cnt; i++) {
#ifdef BH1750_NAME
    if (ADDR[i] == 0) {
      addModel(new BH1750Model(NAME_[i]));
    }
    else {
      addModel(new BH1750Model(ADDR[i], NAME_[i]));
    }
#else
    if (ADDR[i] == 0) {
      addModel(new BH1750Model());
    }
    else {
      addModel(new BH1750Model(ADDR[i]));
    }
#endif
  }
}