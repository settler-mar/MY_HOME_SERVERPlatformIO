
/**
 * dht module.  DHT11 / DHT22 temperature + humidity sensor (1-wire).
 *
 * Parameters:
 *   DHT_NAME                     — enables this module (required)
 *
 * Dependencies: ANALOG_NAME
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "sensor_publication_settings.h"

class DHTModel : public BaseModule {
public:
  DHTModel(uint8_t pin_, uint8_t type_, String name_ = "DHT");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  unsigned long prev_period = 0;
  void configJson();
  void init();
  DHT_Unified dht;

  String baseJson = "/pages_base/dht.json";
  uint8_t pin;
  uint8_t type;

  float temp = 0;
  float hum = 0;

  SignalAddress mqtt_temp;
  SignalAddress mqtt_hum;

  boolean active = false;
  int interval;
};

void DHTModel::configJson() {
  if (!SensorPublicationSettings::generatePage(baseJson, url, name))
    to_debug(3, "Failed to generate JSON page");
}

void DHTModel::init() {
  url = "dht-" + String(pin);

  interval = 3;

  configJson();

  sensor_t sensor;
  dht.temperature().getSensor(&sensor);
  to_debug(2);
  to_debug(2, "Temperature");
  to_debug(2, "Sensor:", sensor.name);
  to_debug(2, "Driver Ver:", sensor.version);
  to_debug(2, "Unique ID:", sensor.sensor_id);
  to_debug(2, "Max Value,  *C:", sensor.max_value);
  to_debug(2, "Min Value,  *C:", sensor.min_value);
  to_debug(2, "Resolution, *C:", sensor.resolution);
  to_debug(2);
  // Print humidity sensor details.*/
  dht.humidity().getSensor(&sensor);
  to_debug(2, "Humidity");
  to_debug(2, "Sensor:", sensor.name);
  to_debug(2, "Driver Ver:", sensor.version);
  to_debug(2, "Unique ID:", sensor.sensor_id);
  to_debug(2, "Max Value,  %:", sensor.max_value);
  to_debug(2, "Min Value,  %:", sensor.min_value);
  to_debug(2, "Resolution, %:", sensor.resolution);
  to_debug(2);

  const SensorPublicationSettings::Route routes[] = {{"mqtt_temp", mqtt_temp}, {"mqtt_hum", mqtt_hum}};
  active = SensorPublicationSettings::load("/config/" + url + ".json", routes,
                                           recovered, settingsInvalid, &interval, MIN_INTERVAL, "/dht.json");
  if (mqtt_temp.matches("_/home/" + url + "/temp")) mqtt_temp.clear();
  if (mqtt_hum.matches("_/home/" + url + "/hum")) mqtt_hum.clear();
  if (!active)
    to_debug(3, "DHTModel read config", "Missing or invalid settings");

  to_debug(2, "DHT(" + String(pin) + ") init", String(name));
}

DHTModel::DHTModel(uint8_t pin_, uint8_t type_, String name_) : dht(pin_, type_) {
  name = name_;
  pin = pin_;
  type = type_;
  init();
}

bool DHTModel::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  if (!SensorPublicationSettings::ready(settingsInvalid))
    return true;

  DynamicJsonDocument root(1536);
  const SensorPublicationSettings::Route routes[] = {{"mqtt_temp", mqtt_temp}, {"mqtt_hum", mqtt_hum}};
  if (!SensorPublicationSettings::writeRoutes(root, routes))
    return true;

  root["val_temp"] = temp;
  root["val_hum"] = hum;
  root["local_name_temp"] = url + ".temp";
  root["local_name_hum"] = url + ".hum";

  SensorPublicationSettings::updatePeriod("/config/" + url + ".json", root, routes, interval,
                                          MIN_INTERVAL, recovered, &active);
  return true;
}

bool DHTModel::sensor() {
  sensor_test(interval);

  sensors_event_t event;
  dht.temperature().getEvent(&event);
  if (isnan(event.temperature)) {
    to_debug(3, "Error reading temperature!");
  }
  else {
    temp = event.temperature;
    if (active) {
      pub_value(mqtt_temp, String(temp));
    }  ModelSetLocalStart(url + ".temp", temp);
  }

  dht.humidity().getEvent(&event);
  if (isnan(event.relative_humidity)) {
    to_debug(3, "Error reading temperature!");
  }
  else {
    hum = event.relative_humidity;
    if (active) {
      pub_value(mqtt_hum, String(hum));
    }  ModelSetLocalStart(url + ".hum", hum);
  }return true;
}

void DHTModel::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp";
    data["type"] = "in.analog";
    data["val"] = temp;
    if (!settingsInvalid && mqtt_temp.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_temp;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".hum";
    data["type"] = "in.analog";
    data["val"] = hum;
    if (!settingsInvalid && mqtt_hum.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_hum;
  }
}

void DHTModel_init() {
  constexpr uint8_t DHT_PIN_[] = DHT_PIN;
  constexpr uint8_t DHT_TYPE_[] = DHT_TYPE;
#ifdef DHT_NAME
  const String DHT_NAME_[] = DHT_NAME;
#endif

  int cnt = COUNT(DHT_PIN_);
  for (int i = 0; i < cnt; i++) {
#ifdef ANALOG_NAME
    addModel(new DHTModel(DHT_PIN_[i], DHT_TYPE_[i], DHT_NAME_[i]));
#else
    addModel(new DHTModel(DHT_PIN_[i], DHT_TYPE_[i]));
#endif
  }
}