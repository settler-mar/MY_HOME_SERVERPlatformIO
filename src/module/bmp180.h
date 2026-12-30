
/**
 * bmp180 module.  BMP180 temperature + pressure sensor (I2C).
 *
 * Dependencies: BMP_180_NAME, LOACAL_DO
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "sensor_publication_settings.h"

class Bmp180Model : public BaseModule {
public:
  Bmp180Model(uint8_t addr_, String name_ = "BMP180");
  Bmp180Model(String name_ = "BMP180");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  unsigned long prev_period = 0;
  void configJson();
  void init();
  String baseJson = "/pages_base/bmp180.json";
  uint8_t addr;

  float temp = 0;
  float pre = 0;

  Adafruit_BMP085 bme;

  SignalAddress mqtt_temp;
  SignalAddress mqtt_pre;

  boolean active = false;
  int interval;
};

void Bmp180Model::configJson() {
  if (!SensorPublicationSettings::generatePage(baseJson, url, name))
    to_debug(3, "Failed to generate JSON page");
}

void Bmp180Model::init() {
  url = "bmp180-" + PrintBytes(addr);

  if (!bme.begin(addr)) {
    to_debug(3, "Could not find a valid BMP180(" + PrintBytes(addr) + ") sensor, check wiring! ");
    active = false;
  }

  interval = 3;

  configJson();

  const SensorPublicationSettings::Route routes[] = {{"mqtt_temp", mqtt_temp}, {"mqtt_pre", mqtt_pre}};
  active = SensorPublicationSettings::load("/config/" + url + ".json", routes,
                                           recovered, settingsInvalid, &interval, MIN_INTERVAL, "/bmp180.json");
  if (mqtt_temp.matches("/home/" + url + "/temp")) mqtt_temp.clear();
  if (mqtt_pre.matches("/home/" + url + "/pre")) mqtt_pre.clear();
  if (!active)
    to_debug(3, "Bmp180Model read config", "Missing or invalid settings");

  to_debug(2, "BMP180(" + PrintBytes(addr) + ") init", String(name));
}

Bmp180Model::Bmp180Model(String name_) {
  name = name_;
  addr = BMP085_I2CADDR;
  init();
}

Bmp180Model::Bmp180Model(uint8_t addr_, String name_) {
  name = name_;
  addr = addr_;
  init();
}

bool Bmp180Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  if (!SensorPublicationSettings::ready(settingsInvalid))
    return true;

  DynamicJsonDocument root(1536);
  const SensorPublicationSettings::Route routes[] = {{"mqtt_temp", mqtt_temp}, {"mqtt_pre", mqtt_pre}};
  if (!SensorPublicationSettings::writeRoutes(root, routes))
    return true;

  root["val_temp"] = temp;
  root["val_pre"] = pre;

  root["local_name_temp"] = url + ".temp";
  root["local_name_pre"] = url + ".pre";

  SensorPublicationSettings::updatePeriod("/config/" + url + ".json", root, routes, interval,
                                          MIN_INTERVAL, recovered, &active);
  return true;
}

boolean Bmp180Model::sensor() {
  sensor_test(interval);

  temp = bme.readTemperature();

  pre = (float)bme.readPressure();
  if (PRESSURE_TYPE == 2) {
    pre = pre / 133.322;
  }

  if (active) {
    pub_value(mqtt_temp, temp);
    pub_value(mqtt_pre, pre);
  }ModelSetLocalStart(url + ".temp", temp);
  ModelSetLocalStart(url + ".pre", pre);
  return true;
}

void Bmp180Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data"); {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp";
    data["type"] = "in.analog";
    data["val"] = temp;
    if (!settingsInvalid && mqtt_temp.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_temp;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".pre";
    data["type"] = "in.analog";
    data["val"] = pre;
    if (!settingsInvalid && mqtt_pre.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_pre;
  }
}

void Bmp180Model_init() {
  constexpr uint8_t BME_ADDR[] = BMP_180;
#ifdef BMP_180_NAME
  const String BMP_180_NAME_[] = BMP_180_NAME;
#endif

  int cnt = COUNT(BME_ADDR);
  for (int i = 0; i < cnt; i++) {
#ifdef BMP_180_NAME
    if (BME_ADDR[i] == 0) {
      addModel(new Bmp180Model(BMP_180_NAME_[i]));
    }
    else {
      addModel(new Bmp180Model(BME_ADDR[i], BMP_180_NAME_[i]));
    }
#else
    if (BME_ADDR[i] == 0) {
      addModel(new Bmp180Model());
    }
    else {
      addModel(new Bmp180Model(BME_ADDR[i]));
    }
#endif
  }
}