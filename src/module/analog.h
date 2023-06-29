#ifndef ANALOG_RESOLUTION
#ifdef ESP32
  #define ANALOG_RESOLUTION 12
  #define ANALOG_MAX 4095
#else
  #define ANALOG_RESOLUTION 10
  #define ANALOG_MAX 1023
#endif
#endif

class AnalogModel : public BaseModule {
public:
  AnalogModel(uint8_t p, String name_ = "Analog pin");
  boolean sensor();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  unsigned long prev_period;
  bool load();
  bool save();
  bool configJson();
  uint8_t pin;
  float level = 0;
  float adc = 0;
  float val_u = 0;

  String mqtt;
  boolean active;
  int interval = 10;

  byte mode = 0;

#ifdef ANALOG_TO_TEMPERATURE_A
  float a = ANALOG_TO_TEMPERATURE_A;
#else
  float a = 2.108508173;
#endif
#ifdef ANALOG_TO_TEMPERATURE_B
  float b = ANALOG_TO_TEMPERATURE_B;
#else
  float b = 0.7979204727;
#endif
#ifdef ANALOG_TO_TEMPERATURE_C
  float c = ANALOG_TO_TEMPERATURE_C;
#else
  float c = 6.535076315;
#endif
#ifdef ANALOG_TO_TEMPERATURE_R_balast
  float r_bals = ANALOG_TO_TEMPERATURE_R_balast;
#else
  float r_bals = 4700;
#endif
};

bool AnalogModel::configJson() {
  tryLoad("ANALOG page", "/pages_base/blank.json", JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Analog resolution";
    data["name"] = "resolution";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Analog max";
    data["name"] = "max";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Value raw";
    data["name"] = "adc";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Value";
    data["name"] = "val";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Local adress";
    data["name"] = "local_name";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "addr";
    data["name"] = "mqtt";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Интервал обновления (в секундах. Минимум 3.)";
    data["name"] = "interval";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "select";
    data["title"] = "mode";
    data["name"] = "mode";
    JsonObject variant = data.createNestedObject("variant");
    variant["0"] = "Only raw";
    variant["1"] = "to U = (adc / " + String(ANALOG_MAX) + ") * " + String(VCC);
    variant["2"] = "to T = 1 / (a + b * ln(R) + c * ln(R)^3)";
    variant["3"] = "to TDS";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "a";
    data["name"] = "val_a";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "b";
    data["name"] = "val_b";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "c";
    data["name"] = "val_c";
  }{
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "r_bals";
    data["name"] = "r_bals";
  }

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

bool AnalogModel::load() {
  tryLoad("ANALOG load config", "/config/" + url + ".json", root, 1024);

  loadStr(mqtt, "mqtt", root);
  loadInt(interval, "interval", root);

  if (interval < MIN_INTERVAL)
    interval = 3;
  active = true;

  loadInt(mode, "mode", root);
  loadInt(r_bals, "r_bals", root);
  loadFloat(a, "a", root);
  loadFloat(b, "b", root);
  loadFloat(c, "c", root);
}

bool AnalogModel::save() {
  DynamicJsonDocument root(2048);

  varToDict(mqtt, "mqtt", root);
  varToDict(interval, "interval", root);

  varToDict(mode, "mode", root);
  varToDict(a, "a", root);
  varToDict(b, "b", root);
  varToDict(c, "c", root);
  varToDict(r_bals, "r_bals", root);

  trySave("ANALOG save config", "/config/" + url + ".json", root);
  return true;
}

AnalogModel::AnalogModel(uint8_t p, String name_) {
  name = name_;
  pin = p;
  url = "analog-" + String(pin);
  interval = 3;
  mqtt = "m/home/room1/analog_test";

  configJson();

  load();

  to_debug(2, "Analog init", name_);
}

bool AnalogModel::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval")) {
    mqtt = server.arg("mqtt");
    mode = StringToInt(server.arg("mode"));
    a = StringToFloat(server.arg("val_a"));
    b = StringToFloat(server.arg("val_b"));
    c = StringToFloat(server.arg("val_c"));
    r_bals = StringToInt(server.arg("r_bals"));
    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  root["mqtt"] = mqtt;
  root["interval"] = interval;
  root["mode"] = mode;
  root["val_a"] = a;
  root["val_b"] = b;
  root["val_c"] = c;
  root["r_bals"] = r_bals;
  root["resolution"] = ANALOG_RESOLUTION;
  root["max"] = ANALOG_MAX;

  if (server.hasArg("interval")) {
    if (!save()) {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      root["msg"] = "Data updated.";
    }  
}

  root["adc"] = adc;
  root["val"] = level;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean AnalogModel::sensor() {
  sensor_test(interval);
  adc = analogRead(pin);

  if (mode == 0) {
    level = adc;
    ModelSetLocalStart(url, level);
    pub_value(mqtt, level);
    return true;
  }
  ModelSetLocalStart(url + ".adc", adc);

  val_u = (adc / ANALOG_MAX) * (VCC - 0.2) + 0.1;
  if (mode == 1) {
    level = val_u;
    ModelSetLocalStart(url, level);
    pub_value(mqtt, level);
    return true;
  }
  ModelSetLocalStart(url + ".u", val_u);

  if (mode == 2){
    float logR2 = log(r_bals * (VCC / val_u - 1));    
    level = (1.0 / (a + b*logR2 + c*logR2*logR2*logR2));  // Steinhart and Hart Equation. T  = 1 / {A + B[ln(R)] + C[ln(R)]^3}
    level =  level - 273.15;
  }

  if (mode == 3){
    level = 66.71 * pow(val_u, 3) - 127.93 * pow(val_u, 2) + 428.7 * val_u;
    float t = 20.0;
    float t_coef = 1.0 + 0.02 * (t - 25.0);
    level = level * t_coef;
  }
  ModelSetLocalStart(url, level);
  pub_value(mqtt, level);
  return true;
}

void AnalogModel::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = adc;
    if (mode == 0) {
      data["code"] = url;
      data["mqtt"] = mqtt;
      return;
    } 
    data["code"] = url + ".adc";
  }
    
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = val_u;
    if (mode == 1) {
      data["mqtt"] = mqtt;
      data["code"] = url;
      return;
    } 
    data["code"] = url + ".u";
  }

  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = level;
    data["code"] = url;
    data["mqtt"] = mqtt;
  }
}

void AnalogModel_init() {
  constexpr uint8_t analog_pins[] = ANALOG_PINS;
#ifdef ANALOG_NAME
  const String ANALOG_NAME_[] = ANALOG_NAME;
#endif

  int cnt = COUNT(analog_pins);
  for (int i = 0; i < cnt; i++) {
#ifdef ANALOG_NAME
    addModel(new AnalogModel(analog_pins[i], ANALOG_NAME_[i]));
#else
    addModel(new AnalogModel(analog_pins[i]));
#endif
  }
}