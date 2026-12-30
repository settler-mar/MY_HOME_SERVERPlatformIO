
/**
 * GP2Y10 module.  Sharp GP2Y10 optical dust sensor.
 *
 * Parameters:
 *   GP2Y10_NAME                  — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class GP2Y10_Model : public BaseModule {
public:
  GP2Y10_Model(String name_ = "GP2Y10");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  unsigned long prev_period = 0;
  bool load();
  bool save();
  bool configJson();
  void init();
  uint8_t addr;

  float voMeasured = 0;
  float calcVoltage = 0;
  float dustDensity = 0;
  
  SignalAddress voMeasured_adr;
  SignalAddress calcVoltage_adr;
  SignalAddress dustDensity_adr;

  int interval = 15;

  bool recovered = false;
  bool led_active = false;
};

GP2Y10_Model::GP2Y10_Model(String name_) {
  name = name_;
  init();
}

void GP2Y10_Model::init() {
  url = "GP2Y10";

  pinMode(GP2Y10_PINS_LED, OUTPUT);
  pinMode(GP2Y10_PINS_ANALOG, INPUT);


  configJson();
  load();

  to_debug(2, "GP2Y10(" + PrintBytes(addr) + ") init", String(name));
}

bool GP2Y10_Model::load() {
  DynamicJsonDocument JSON(1024);
  if (!loadJsonFile("/config/" + url + ".json", JSON, &recovered)) {
    to_debug(3, "GP2Y10", "config file missing or invalid");
    return false;
  }

  interval = JSON["interval"] | 15;
  voMeasured_adr = JSON["voMeasured_adr"] | voMeasured_adr.text();
  if (voMeasured_adr.matches("m/" + url + "/voMeasured")) voMeasured_adr.clear();
  calcVoltage_adr = JSON["calcVoltage_adr"] | calcVoltage_adr.text();
  if (calcVoltage_adr.matches("m/" + url + "/calcVoltage")) calcVoltage_adr.clear();
  dustDensity_adr = JSON["dustDensity_adr"] | dustDensity_adr.text();
  if (dustDensity_adr.matches("m/" + url + "/dustDensity")) dustDensity_adr.clear();

  return true;
}

bool GP2Y10_Model::save() {
  DynamicJsonDocument JSON(1024);
  Serial.println("save");

  JSON["interval"] = interval;
  JSON["voMeasured_adr"] = voMeasured_adr;
  JSON["calcVoltage_adr"] = calcVoltage_adr;
  JSON["dustDensity_adr"] = dustDensity_adr;

  if (!saveJsonFileAtomic("/config/" + url + ".json", JSON, StorageOther, recovered)) {
    to_debug(3, "GP2Y10", "Failed to save JSON file atomically");
    return false;
  }
  recovered = false;
  return true;
}


bool GP2Y10_Model::configJson() {
  tryLoad("COUNTER page", "/pages_base/blank.json", JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  {
    JsonObject data = JSON["data"].createNestedObject();
    data["title"] = "Raw Signal Value (0-1023)";
    data["type"] = "text";
    data["name"] = "voMeasured";
  } {
    JsonObject data = JSON["data"].createNestedObject();
    data["title"] = "Voltage (0-3.3V)";
    data["type"] = "text";
    data["name"] = "calcVoltage";
  } {
    JsonObject data = JSON["data"].createNestedObject();
    data["title"] = "Dust Density (mg/m3)";
    data["type"] = "text";
    data["name"] = "dustDensity";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["title"] = "Raw signal publication";
    data["type"] = "addr_in";
    data["name"] = "voMeasured_adr";
  } {
    JsonObject data = JSON["data"].createNestedObject();
    data["title"] = "Voltage publication";
    data["type"] = "addr_in";
    data["name"] = "calcVoltage_adr";
  } {
    JsonObject data = JSON["data"].createNestedObject();
    data["title"] = "Dust density publication";
    data["type"] = "addr_in";
    data["name"] = "dustDensity_adr";
  } {
    JsonObject data = JSON["data"].createNestedObject();
    data["title"] = "interval";
    data["type"] = "input";
    data["name"] = "interval";
  }
  
  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

bool GP2Y10_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  DynamicJsonDocument root(1024);

  if (server.hasArg("interval")) {
    Serial.println("get new data");
    voMeasured_adr = server.arg("voMeasured_adr");
    if (voMeasured_adr.matches("m/" + url + "/voMeasured")) voMeasured_adr.clear();
    calcVoltage_adr = server.arg("calcVoltage_adr");
    if (calcVoltage_adr.matches("m/" + url + "/calcVoltage")) calcVoltage_adr.clear();
    dustDensity_adr = server.arg("dustDensity_adr");
    if (dustDensity_adr.matches("m/" + url + "/dustDensity")) dustDensity_adr.clear();

    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = MIN_INTERVAL;
  
    if (!save()) {
      root["err"] = "Data updated error.";
    }
    else {
      root["msg"] = "Data updated.";
    }
  }
  Serial.println("set data to web");

  root["interval"] = interval;
  root["voMeasured_adr"] = voMeasured_adr;
  root["calcVoltage_adr"] = calcVoltage_adr;
  root["dustDensity_adr"] = dustDensity_adr;

  root["dustDensity"] = dustDensity;
  root["calcVoltage"] = calcVoltage;
  root["voMeasured"] = voMeasured;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean GP2Y10_Model::sensor() {
  sensor_test(interval);
  
  if (not led_active){
    digitalWrite(GP2Y10_PINS_LED,LOW);
    led_active = true;
    prev_period = 0;
    return true;
  }
  
  voMeasured = analogRead(GP2Y10_PINS_ANALOG);
  
  led_active = false;  
  delayMicroseconds(40);
  digitalWrite(GP2Y10_PINS_LED,HIGH);
  // delayMicroseconds(9680);
  
  calcVoltage = voMeasured * (VCC - 0.2) / ANALOG_MAX + 0.1;
  if (calcVoltage > 0.6)
    dustDensity = 0.17*calcVoltage-0.1;
  else
    dustDensity = 0;

  if ( dustDensity < 0)
  {
    dustDensity = 0.00;
  }

  pub_value(voMeasured_adr, String(voMeasured));
  pub_value(calcVoltage_adr, String(calcVoltage));
  pub_value(dustDensity_adr, String(dustDensity));

  ModelSetLocalStart(url+".measured", String(voMeasured));
  ModelSetLocalStart(url+".voltage", String(calcVoltage));
  ModelSetLocalStart(url+".density", String(dustDensity));

  return true;
}

void GP2Y10_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data"); 

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".measured";
    data["type"] = "in.analog";
    data["val"] = voMeasured;
    if (voMeasured_adr.route() != SignalAddress::Route::Unknown) data["mqtt"] = voMeasured_adr;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".voltage";
    data["type"] = "in.analog";
    data["val"] = calcVoltage;
    if (calcVoltage_adr.route() != SignalAddress::Route::Unknown) data["mqtt"] = calcVoltage_adr;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".density";
    data["type"] = "in.analog";
    data["val"] = dustDensity;
    if (dustDensity_adr.route() != SignalAddress::Route::Unknown) data["mqtt"] = dustDensity_adr;
  }
}

void GP2Y10_Model_init() {
#ifdef GP2Y10_NAME
  addModel(new GP2Y10_Model(GP2Y10_NAME));
#else
  addModel(new GP2Y10_Model());
#endif
}



