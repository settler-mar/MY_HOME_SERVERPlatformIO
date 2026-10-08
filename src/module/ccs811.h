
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

class CCS811Model : public BaseModule {
public:
  CCS811Model(uint8_t addr_, uint8_t reset_pin_ = -1, String name_ = "CCS811");
  boolean sensor();

  bool config_http(String url);
  void val(JsonDocument& root);

  void dataIn(String, String);

private:
  unsigned long prev_period;
  void configJson();
  void init();
  void reset();

  void testInData(String, String);

  uint8_t addr;
  uint8_t reset_pin = -1;

  // с датчика
  float eco2 = 0;
  float tvoc = 0;

  Adafruit_CCS811 ccs;
  // адреса выходные
  String mqtt_eco2;
  String mqtt_tvoc;

  // данные входные
  uint8_t humidity = 30;
  double temperature = 20;

  // адреса выходные
  String addr_hum = "lSI7021.hum";
  String addr_temp = "lSI7021.temp";

  boolean active;
  int interval;
};

void CCS811Model::configJson() {
  File configFile = FileFS.open("/pages_base/ccs811.json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json ccs811 file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(2048);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing ccs811");
    return;
  }serializeJson(JSON, configFile);
  return;
}

void CCS811Model::reset() {
  if (reset_pin == -1) {
    return;
  }
  digitalWrite(reset_pin, LOW);
  delay(100);
  digitalWrite(reset_pin, HIGH);
  delay(100);
}

void CCS811Model::init() {
  url = "ccs811-" + PrintBytes(addr);

  if (reset_pin != -1) {
    pinMode(reset_pin, OUTPUT);
    reset();
  }

  configJson();
  if (!ccs.begin(addr)) {
    to_debug(3, "Could not find a valid CCS811(" + PrintBytes(addr) + ") sensor, check wiring! ");
    active = false;
  }
  else {
    delay(150);
    while (!ccs.available());
    // temp = ccs.calculateTemperature();
    // Serial.println("temp: ");
    // Serial.println(temp);
    // ccs.setTempOffset(temp - temperature);

    // while (1) {
    //   if (ccs.available()) {
    //     if (!ccs.readData()) {
    //       eco2 = ccs.geteCO2();
    //       tvoc = ccs.getTVOC();
    //       Serial.print("CO2: ");
    //       Serial.print(eco2);
    //       Serial.print("ppm, TVOC: ");
    //       Serial.println(tvoc);
    //     }
    //     else {
    //       Serial.println("ERROR!");
    //       reset();
    //       ccs.begin(addr);
    //       while (!ccs.available());
    //     }
    //   }
    //   delay(500);
    // }
  }
  interval = 3;
  mqtt_eco2 = "/home/" + url + "/eco2";
  mqtt_tvoc = "/home/" + url + "/tvoc";

  DynamicJsonDocument root(2048);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open CCS811 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
    to_debug(3, "CCS811 read cofig", "parseObject() failed");
  }
  else {
    mqtt_tvoc = root["mqtt_tvoc"].as<String>();
    mqtt_eco2 = root["mqtt_eco2"].as<String>();
    addr_hum = root["addr_hum"].as<String>();
    addr_temp = root["addr_temp"].as<String>();
    interval = StringToInt(root["interval"].as<String>());
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;

    subscribe_value(addr_hum);
    subscribe_value(addr_temp);
  }

  to_debug(2, "CCS811(" + PrintBytes(addr) + ") init", String(name));
}

CCS811Model::CCS811Model(uint8_t addr_, uint8_t reset_pin_, String name_) {
  name = name_;
  addr = addr_;
  reset_pin = reset_pin_;
  init();
}

bool CCS811Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval")) {
    mqtt_tvoc = server.arg("mqtt_tvoc");
    mqtt_eco2 = server.arg("mqtt_eco2");
    addr_hum = server.arg("addr_hum");
    addr_temp = server.arg("addr_temp");
    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
    subscribe_value(addr_hum);
    subscribe_value(addr_temp);
  }

  root["mqtt_eco2"] = mqtt_eco2;
  root["mqtt_tvoc"] = mqtt_tvoc;
  root["addr_hum"] = addr_hum;
  root["addr_temp"] = addr_temp;
  root["interval"] = interval;

  if (server.hasArg("interval")) {
    File configFile = FileFS.open("/config/" + url + ".json", "w");
    if (!configFile) {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      serializeJson(root, configFile);
      configFile.close();
      root["msg"] = "Data updated.";
    }
  }

  root["val_tvoc"] = tvoc;
  root["val_eco2"] = eco2;

  root["addr_hum"] = addr_hum;
  root["addr_temp"] = addr_temp;

  root["local_name_eco2"] = url + ".eco";
  root["local_name_tvoc"] = url + ".tvoc";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean CCS811Model::sensor() {
  sensor_test(interval);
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
      ccs.begin(addr);
      while (!ccs.available());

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
    data["mqtt"] = mqtt_eco2;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".tvoc";
    data["type"] = "in.analog";
    data["val"] = tvoc;
    data["mqtt"] = mqtt_tvoc;
  }
}

void CCS811Model::dataIn(String addr, String val) {
  testInData(addr, val);
}

void CCS811Model::testInData(String addr, String val) {
  boolean nead_update = false;
  if (addr == addr_hum) {
    humidity = StringToInt(val);
    nead_update = true;
  } elif(addr == addr_temp) {
    temperature = StringToFloat(val);
    nead_update = true;
  }

  if (nead_update) {
    ccs.setEnvironmentalData(humidity, temperature);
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