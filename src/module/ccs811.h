
/**
 * ccs811 module.  CCS811 digital gas sensor (eCO2, TVOC).
 *
 * Parameters:
 *   CCS811_                      — enables this module (required)
 *   CCS811_280_NAME              — flag (optional)
 *   CCS811_NAME                  — flag (optional)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "Adafruit_CCS811.h"
#include "sensor_publication_settings.h"

class CCS811Model : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    if (active && !settingsInvalid) {
      out.add(addr_hum);
      out.add(addr_temp);
    }
  }
#endif
  CCS811Model(uint8_t addr_, uint8_t reset_pin_ = UINT8_MAX, String name_ = "CCS811");
  boolean sensor();

  bool config_http(String url);
  void val(JsonDocument& root);

  void dataIn(const String &, const String &);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  bool ready = false;
  bool env_received = false;
  bool env_pending = false;
  unsigned long prev_period = 0;
  void configJson();
  void init();
  void reset();
  void begin();
  int applySettings(JsonDocument& root, bool save, String* out = nullptr);
  bool settingsResponse(SignalAddress& hum, SignalAddress& temp, int period, bool update, String& out);

  uint8_t addr;
  uint8_t reset_pin = UINT8_MAX;

  // с датчика
  float eco2 = 0;
  float tvoc = 0;

  Adafruit_CCS811 ccs;
  // адреса выходные
  SignalAddress mqtt_eco2;
  SignalAddress mqtt_tvoc;

  // данные входные
  uint8_t humidity = 30;
  double temperature = 20;

  // адреса входные
  SignalAddress addr_hum;
  SignalAddress addr_temp;

  boolean active = false;
  int interval;
};

void CCS811Model::configJson() {
  DynamicJsonDocument JSON(2048);
  if (!loadJsonFile("/pages_base/ccs811.json", JSON) || !JSON.is<JsonObject>() ||
      !JSON["title"].set(name) || !JSON["url"].set("/" + url) ||
      !saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages)) {
    to_debug(3, "Failed to generate JSON page ccs811");
  }
}

void CCS811Model::reset() {
  if (reset_pin == UINT8_MAX) {
    return;
  }
  digitalWrite(reset_pin, LOW);
  delay(100);
  digitalWrite(reset_pin, HIGH);
  delay(100);
}

void CCS811Model::begin() {
  ready = ccs.begin(addr);
  if (ready && env_received) {
    ccs.setEnvironmentalData(humidity, temperature);
    env_pending = false;
  }
}

void CCS811Model::init() {
  url = "ccs811-" + PrintBytes(addr);

  if (reset_pin != UINT8_MAX) {
    pinMode(reset_pin, OUTPUT);
    reset();
  }

  configJson();
  begin();
  if (!ready) {
    to_debug(3, "Could not find a valid CCS811(" + PrintBytes(addr) + ") sensor, check wiring! ");
    active = false;
  }
  interval = 3;

  DynamicJsonDocument root(2048);
  const String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200) {
    mqttRequestTopics();
  } else {
    settingsInvalid = SensorPublicationSettings::exists(path);
    to_debug(3, "CCS811 read config", "Missing or invalid settings");
  }

  to_debug(2, "CCS811(" + PrintBytes(addr) + ") init", String(name));
}

CCS811Model::CCS811Model(uint8_t addr_, uint8_t reset_pin_, String name_) {
  name = name_;
  addr = addr_;
  reset_pin = reset_pin_;
  init();
}

bool CCS811Model::settingsResponse(SignalAddress& hum, SignalAddress& temp, int period, bool update, String& out) {
  DynamicJsonDocument response(3072);
  const SensorPublicationSettings::Route routes[] = {
    {"addr_hum", hum}, {"addr_temp", temp}, {"mqtt_eco2", mqtt_eco2}, {"mqtt_tvoc", mqtt_tvoc}
  };
  for (const auto& route : routes) {
    String text = route.address.text();
    if (text.length() != route.address.length() || !response[route.key].set(text))
      return false;
  }
  response["interval"] = period;
  response["val_tvoc"] = tvoc;
  response["val_eco2"] = eco2;
  response["local_name_eco2"] = url + ".eco2";
  response["local_name_tvoc"] = url + ".tvoc";
  if (update) response["msg"] = "Data updated.";
  size_t expected = response.overflowed() ? 0 : measureJson(response);
  return expected && serializeJson(response, out) == expected && out.length() == expected;
}

int CCS811Model::applySettings(JsonDocument& root, bool save, String* out) {
  if (!root.is<JsonObject>() || root.overflowed())
    return 400;
  const SensorPublicationSettings::Route routes[] = {
    {"addr_hum", addr_hum}, {"addr_temp", addr_temp}, {"mqtt_eco2", mqtt_eco2}, {"mqtt_tvoc", mqtt_tvoc}
  };
  SignalAddress next[4];
  for (size_t i = 0; i < 4; i++) {
    if (save && (i >= 2 || !root.containsKey(routes[i].key))) {
      if (!next[i].tryCopy(routes[i].address)) return 500;
    } else if (root.containsKey(routes[i].key)) {
      JsonString text = root[routes[i].key].as<JsonString>();
      if (text.isNull() || strlen(text.c_str()) != text.size()) return 400;
      if (!next[i].set(text.c_str())) return 500;
    }
  }

  if (next[0].matches("lSI7021.hum")) next[0].clear();
  if (next[1].matches("lSI7021.temp")) next[1].clear();
  if (next[2].matches("/home/" + url + "/eco2")) next[2].clear();
  if (next[3].matches("/home/" + url + "/tvoc")) next[3].clear();

  int period = interval;
  if (root.containsKey("interval")) {
    JsonVariantConst value = root["interval"];
    if (value.is<int>()) {
      period = value.as<int>();
      if (period > INT32_MAX / T_PERIOD) return 400;
    } else {
      JsonString text = value.as<JsonString>();
      if (!SensorPublicationSettings::parsePeriod(text.c_str(), text.size(), period)) return 400;
    }
    if (period < MIN_INTERVAL) {
      if (save) return 400;
      period = 3;
    }
  }
  const bool humChanged = next[0] != addr_hum;
  const bool tempChanged = next[1] != addr_temp;
  const bool refresh = humChanged || tempChanged || !active;
  if (save) {
    if (!out || !settingsResponse(next[0], next[1], period, true, *out)) return 500;
    if (refresh || period != interval) {
      root.clear();
      // Count copied keys as well as values, as the file reader does.
      for (size_t i = 0; i < 4; i++) {
        String text = next[i].text();
        if (text.length() != next[i].length() || !root[String(routes[i].key)].set(text)) return 500;
      }
      if (!root[String("interval")].set(period) ||
          !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered))
        return 500;
      recovered = false;
    }
  }
  for (size_t i = 0; i < 4; i++) {
    if (next[i] != routes[i].address) routes[i].address = std::move(next[i]);
  }
  interval = period;
  active = true;
  if (save) {
    // Do not use a measurement from a previous input address.
    if (humChanged) humidity = 30;
    if (tempChanged) temperature = 20;
    if ((humChanged || tempChanged) && env_received) env_pending = true;
    if (refresh) mqttRequestTopics();
  }
  return 200;
}

bool CCS811Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored CCS811 settings\"}");
    return true;
  }

  String out;
  bool update = server.method() == HTTP_POST &&
    (server.hasArg("addr_hum") || server.hasArg("addr_temp") || server.hasArg("interval"));
  if (update) {
    DynamicJsonDocument root(2048);
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      if (key != "addr_hum" && key != "addr_temp" && key != "interval") continue;
      String text = server.arg(i);
      if (root.containsKey(key) || text.length() != strlen(text.c_str())) {
        server.send(400, "application/json", "{\"err\":\"Invalid field\"}");
        return true;
      }
      if (!root[key].set(text)) {
        server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
        return true;
      }
    }
    int status = applySettings(root, true, &out);
    if (status != 200) {
      server.send(status, "application/json", "{\"err\":\"Data update failed\"}");
      return true;
    }
  } else if (!settingsResponse(addr_hum, addr_temp, interval, false, out)) {
    server.send(500, "application/json", "{\"err\":\"Data read failed\"}");
    return true;
  }
  server.send(200, "text/html", out);
  return true;
}

boolean CCS811Model::sensor() {
  sensor_test(interval);
  if (!ready) {
    begin();
    return false;
  }
  if (env_pending) {
    ccs.setEnvironmentalData(humidity, temperature);
    env_pending = false;
  }
  if (ccs.available()) {
    if (!ccs.readData()) {
      eco2 = ccs.geteCO2();
      tvoc = ccs.getTVOC();
      if (active) {
        pub_value(mqtt_eco2, String(eco2));
        pub_value(mqtt_tvoc, String(tvoc));
      }

      ModelSetLocalStart(url + ".eco2", eco2);
      ModelSetLocalStart(url + ".tvoc", tvoc);
    }
    else {
      reset();
      begin();

      to_debug(3, "CCS811: ", "ERROR!");
      return false;
    }
  }return true;
}

void CCS811Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".eco2";
    data["type"] = "in.analog";
    data["val"] = eco2;
    if (!settingsInvalid && mqtt_eco2.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_eco2;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".tvoc";
    data["type"] = "in.analog";
    data["val"] = tvoc;
    if (!settingsInvalid && mqtt_tvoc.route() != SignalAddress::Route::Unknown) data["mqtt"] = mqtt_tvoc;
  }
}

void CCS811Model::dataIn(const String &addr, const String &val) {
  if (settingsInvalid || !addr.length() || (addr_hum != addr && addr_temp != addr))
    return;
  if (!val.length() || val.length() != strlen(val.c_str()))
    return;
  char *end;
  errno = 0;
  float number = strtof(val.c_str(), &end);
  if (errno == ERANGE || end == val.c_str() || *end || !isfinite(number))
    return;

  if (addr_hum == addr) {
    if (number < 0 || number > 100) return;
    humidity = (uint8_t)number;
  } else {
    // The driver encodes (temperature + 25) in unsigned 1/512 degree units.
    if (number < -25 || (number + 25.0f) * 512.0f + 0.5f > UINT16_MAX) return;
    temperature = number;
  }
  env_received = true;
  if (ready) {
    ccs.setEnvironmentalData(humidity, temperature);
    env_pending = false;
  }
}

void CCS811Model_init() {
  constexpr uint8_t CCS811_ADDR[] = CCS811;
#ifdef CCS811_NAME
  const String CCS811_NAME_[] = CCS811_NAME;
#endif
#ifdef CCS811_resert
  const uint8_t CCS811_RESET_[] = CCS811_resert;
#endif

  int cnt = COUNT(CCS811_ADDR);
  for (int i = 0; i < cnt; i++) {
#ifdef CCS811_280_NAME
#ifdef CCS811_resert
    addModel(new CCS811Model(CCS811_ADDR[i], CCS811_RESET_[i], CCS811_280_NAME_[i]));
#else
    addModel(new CCS811Model(CCS811_ADDR[i], CCS811_280_NAME_[i]));
#endif
#else
#ifdef CCS811_resert
    addModel(new CCS811Model(CCS811_ADDR[i], CCS811_RESET_[i]));
#else
    addModel(new CCS811Model(CCS811_ADDR[i]));
#endif
#endif
  }
}