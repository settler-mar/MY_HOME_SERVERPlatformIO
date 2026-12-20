
/**
 * vl53l0x module.  VL53L0X time-of-flight distance sensor (I2C).
 *
 * Parameters:
 *   VL53L0X_NAME                 — enables this module (required)
 *   VL53L0X_T                    — flag (optional)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <VL53L0X.h>

class VL53L0X_Model : public BaseModule {
public:
  VL53L0X_Model(String _name = "VL53L0X");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  unsigned long prev_period;
  boolean configJson();
  boolean load();
  void init();
  boolean save();

  VL53L0X sensor_;

  String baseJson = "/pages_base/vl53l.json";

  uint32_t value = 0;
  int interval = 3;

  String addr_val = "m/VL53L0X_Model/val";
};

VL53L0X_Model::VL53L0X_Model(String _name) {
  name = _name;
  url = "vl53l0x";

  configJson();
  load();
  init();
}

boolean VL53L0X_Model::configJson() {
  tryLoad("VL53L0X page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

boolean VL53L0X_Model::load() {
  tryLoad("VL53L0X load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_val, "addr", root);
  loadInt(interval, "interval", root);
  return true;
}

bool VL53L0X_Model::save() {
  DynamicJsonDocument root(1024);

  varToDict(addr_val, "addr", root);
  varToDict(interval, "interval", root);

  trySave("VL53L0X save config", "/config/" + url + ".json", root);
  return true;
}

void VL53L0X_Model::init() {
  sensor_.setTimeout(500);
  if (!sensor_.init()) {
    to_debug(3, "VL53L0X", "Failed to detect and initialize sensor!");
    return;
  }

#if defined VL53L0X_LONG_RANGE
  // lower the return signal rate limit (default is 0.25 MCPS)
  sensor_.setSignalRateLimit(0.1);
  // increase laser pulse periods (defaults are 14 and 10 PCLKs)
  sensor_.setVcselPulsePeriod(VL53L0X::VcselPeriodPreRange, 18);
  sensor_.setVcselPulsePeriod(VL53L0X::VcselPeriodFinalRange, 14);
#endif

#ifdef VL53L0X_TimingBudget
  // reduce timing budget to 20 ms (default is about 33 ms)
  sensor_.setMeasurementTimingBudget(VL53L0X_TimingBudget);
#endif
  // Start continuous back-to-back mode (take readings as
  // fast as possible).  To use continuous timed mode
  // instead, provide a desired inter-measurement period in
  // ms (e.g. sensor_.startContinuous(100)).
  sensor_.startContinuous();
}

boolean VL53L0X_Model::sensor() {
  sensor_test(interval);

  uint64_t l = sensor_.readRangeContinuousMillimeters();
  if (l != value) {
    value = l;
    pub_value(addr_val, (unsigned int)value);
    ModelSetLocalStart(url, value);
  }if (sensor_.timeoutOccurred()) {
    to_debug(3, "VL53L0X", "TIMEOUT");
  }return true;
}

bool VL53L0X_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("addr")) {
    addr_val = server.arg("addr");
    interval = StringToInt(server.arg("interval"));
  }

  root["interval"] = interval;
  root["addr"] = addr_val;

  if (server.hasArg("dot")) {
    if (!save()) {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      root["msg"] = "Data updated.";
    }
  }

  root["val"] = value;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void VL53L0X_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "out.analog";
  data["val"] = value;
  //data["mqtt"]=addr;
}

void VL53L0X_init() {
#ifndef VL53L0X_NAME
  addModel(new VL53L0X_Model());
#else
  addModel(new VL53L0X_Model(VL53L0X_NAME));
#endif
}
