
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

#include "sensor_publication_settings.h"

class VL53L0X_Model : public BaseModule {
public:
  VL53L0X_Model(String _name = "VL53L0X");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  unsigned long prev_period = 0;
  boolean configJson();
  boolean load();
  void init();

  VL53L0X sensor_;

  String baseJson = "/pages_base/vl53l.json";

  uint32_t value = 0;
  int interval = 3;

  SignalAddress addr_val;
};

VL53L0X_Model::VL53L0X_Model(String _name) {
  name = _name;
  url = "vl53l0x";

  configJson();
  load();
  init();
}

boolean VL53L0X_Model::configJson() {
  return SensorPublicationSettings::generatePage(baseJson, url, name);
}

boolean VL53L0X_Model::load() {
  const SensorPublicationSettings::Route routes[] = {{"addr", addr_val}};
  const bool loaded = SensorPublicationSettings::load("/config/" + url + ".json", routes,
                                                     recovered, settingsInvalid, &interval);
  if (addr_val.matches("m/VL53L0X_Model/val")) addr_val.clear();
  return loaded;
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
    if (!settingsInvalid) pub_value(addr_val, (unsigned int)value);
    ModelSetLocalStart(url, value);
  }if (sensor_.timeoutOccurred()) {
    to_debug(3, "VL53L0X", "TIMEOUT");
  }return true;
}

bool VL53L0X_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  if (!SensorPublicationSettings::ready(settingsInvalid))
    return true;

  DynamicJsonDocument root(1536);
  const SensorPublicationSettings::Route routes[] = {{"addr", addr_val}};
  if (!SensorPublicationSettings::writeRoutes(root, routes))
    return true;

  root["val"] = value;
  root["local_name"] = url;

  SensorPublicationSettings::updatePeriod("/config/" + url + ".json", root, routes, interval, 0, recovered);
  return true;
}

void VL53L0X_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = value;
  if (!settingsInvalid && addr_val.route() != SignalAddress::Route::Unknown) data["mqtt"] = addr_val;
}

void VL53L0X_init() {
#ifndef VL53L0X_NAME
  addModel(new VL53L0X_Model());
#else
  addModel(new VL53L0X_Model(VL53L0X_NAME));
#endif
}
