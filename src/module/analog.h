class AnalogModel : public BaseModule
{
public:
  AnalogModel(uint8_t p, String name_ = "Analog pin", byte calc_mode_ = 0);
  boolean sensor();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  String get_name() { return url; };

private:
  unsigned long prev_period;
  void load();
  bool save();
  bool configJson();
  String baseJson = "/pages_base/analog.json";
  uint8_t pin;
  String name;
  String url;
  int level = 0;

  String mqtt;
  boolean active;
  int interval = 10;

  byte mode;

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
#ifdef ANALOG_TO_TEMPERATURE_R
  float r_nom = ANALOG_TO_TEMPERATURE_R;
#else
  float r_nom = 10000;
#endif
#ifdef ANALOG_TO_TEMPERATURE_R_balast
  float r_bals = ANALOG_TO_TEMPERATURE_R_balast;
#else
  float r_bals = 4700;
#endif
};

bool AnalogModel::configJson()
{
  tryLoad("ANALOG page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

bool AnalogModel::load()
{
  tryLoad("ANALOG load config", "/config/" + url + ".json", root, 1024);

  loadStr(mqtt, "mqtt", root);
  loadInt(interval, "interval", root);

  if (interval < MIN_INTERVAL)
    interval = 3;
  active = true;

  if (mode)
  {
    if (mode == 1)
    {
      loadInt(r_nom, "r_nom", root);
      loadInt(r_bals, "r_bals", root);
    }
    loadFloat(a, "a", root);
    loadFloat(b, "b", root);
    loadFloat(c, "c", root);
  }
}

bool AnalogModel::save()
{
  DynamicJsonDocument root(1024);

  varToDict(mqtt, "mqtt", root);
  varToDict(interval, "interval", root);

  if (mode)
  {
    varToDict(a, "a", root);
    varToDict(b, "b", root);
    varToDict(c, "c", root);
    if (mode == 1)
    {
      varToDict(r_nom, "r_nom", root);
      varToDict(r_bals, "r_bals", root);
    }
  }

  trySave("ANALOG save config", "/config/" + url + ".json", root);
  return true;
}

AnalogModel::AnalogModel(uint8_t p, String name_, byte calc_mode)
{
  name = name_;
  pin = p;
  url = "analog-" + String(pin);
  interval = 3;
  mqtt = "m/home/room1/analog_test";

  mode = calc_mode;

  configJson();

  load();

  to_debug(2, "Analog init", name_);
}

bool AnalogModel::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval"))
  {
    mqtt = server.arg("mqtt");
    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  root["mqtt"] = mqtt;
  root["interval"] = interval;

  if (server.hasArg("interval"))
  {
    if (!save())
    {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else
    {
      root["msg"] = "Data updated.";
    }
  }

  root["val"] = level;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean AnalogModel::sensor()
{
  sensor_test(interval);

  level = analogRead(pin);

  if (mode > 0)
  {
    ModelSetLocalStart(url + ".adc", level);

    if (mode < MIN_INTERVAL)
    {
      level = (level * 0.1875) / 1000; //пересчитываем в привычные вольты
      if (mode == 2)
      {
        ModelSetLocalStart(url + ".u", level);
        level = (((r_bals * 5) / level) - r_bals); //считаем сопротивление
      }
    }

    if (mode > 1)
    {
      if (mode == 3)
      {
        ModelSetLocalStart(url + ".r", level);
      }
      float logR2 = log(level);
      level = (1.0 / (a * 0.001 + b * logR2 * 0.0001 + c * logR2 * logR2 * logR2 * 0.0000001)); //пересчет в температуру
    }
  }

  ModelSetLocalStart(url, level);
  if (active)
  {
    pub_value(mqtt, String(level));
  }
  return true;
}

menuItemAdd(AnalogModel)

    void AnalogModel::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url;
    data["type"] = "in.analog";
    if (mode == 0)
    {
      data["val"] = level;
    }
    data["mqtt"] = mqtt;
  }

  if (mode)
  {
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".adc";
      data["type"] = "in.analog";
    }
    if (mode == 2)
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".u";
      data["type"] = "in.analog";
      data["units"] = "V";
      data["min"] = 0;
      data["max"] = 3.3;
    }
    if (mode == 2)
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".r";
      data["type"] = "in.analog";
      data["units"] = "Oh";
      data["min"] = 0;
      data["max"] = r_nom;
    }
  }
}

void AnalogModel_init()
{
  constexpr uint8_t analog_pins[] = ANALOG_PINS;
#ifdef ANALOG_NAME
  const String ANALOG_NAME_[] = ANALOG_NAME;
#endif
#ifdef ANALOG_TO_TEMPERATURE_MODE
  const byte mode[] = ANALOG_TO_TEMPERATURE_MODE;
#endif

  int cnt = COUNT(analog_pins);
  for (int i = 0; i < cnt; i++)
  {
#ifdef ANALOG_NAME
#ifdef ANALOG_TO_TEMPERATURE_MODE
    addModel(new AnalogModel(analog_pins[i], ANALOG_NAME_[i], mode[i]));
#else
    addModel(new AnalogModel(analog_pins[i], ANALOG_NAME_[i]));
#endif
#else
#ifdef ANALOG_TO_TEMPERATURE_MODE
    addModel(new AnalogModel(analog_pins[i], "Analog", mode[i]));
#else
    addModel(new AnalogModel(analog_pins[i]));
#endif
#endif
  }
}