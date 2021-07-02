class ADS1115Model : public BaseModule
{
public:
  ADS1115Model(uint8_t, String name_ = "ADS1115", byte mode_ = 0);
  boolean sensor();
  void menuItem(JsonDocument &);
  bool config_http(String);
  void val(JsonDocument &);
  String get_name() { return url; };

private:
  unsigned long prev_period;
  bool configJson();
  bool load();
  bool save();
  String baseJson = "/pages_base/ds2450.json";
  uint8_t addr;
  String name;
  String url;
  float level[4];

  Adafruit_ADS1115 ads;

  String mqtt = "/home/room1/analog_test";
  boolean active = false;
  int interval = 3;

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

bool ADS1115Model::load()
{
  tryLoad("ADS1115 load config", "/config/" + url + ".json", root, 1024);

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

bool ADS1115Model::save()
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

bool ADS1115Model::configJson()
{
  tryLoad("ADS1115 page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  removeItemByName(JSON["data"], "code");
  removeItemByName(JSON["data"], "id");
  removeItemByName(JSON["data"], "pin");

  trySave("ADS1115 page", "/pages/" + url + ".json", JSON);
  return true;
}

ADS1115Model::ADS1115Model(uint8_t p, String name_, byte mode_)
{
  name = name_;
  addr = p;
  mode = mode_;

  url = "ads1115-" + PrintBytes(addr);

  configJson();

  if (addr > 0)
  {
    ads.begin(addr);
  }
  else
  {
    ads.begin();
  }

  load();

  to_debug(2, "ADS1115 init", name_);
}

bool ADS1115Model::config_http(String url_)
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

  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean ADS1115Model::sensor()
{
  sensor_test(interval);

  int16_t adc0;
  for (byte i = 0; i < 4; i++)
  {
    adc0 = ads.readADC_SingleEnded(i);
    level[i] = adc0;

    if (mode > 0)
    {
      ModelSetLocalStart(url + ".adc." + String(i), level[i]);

      if (mode < MIN_INTERVAL)
      {
        level[i] = (adc0 * 0.1875) / 1000; //пересчитываем в привычные вольты
        if (mode == 2)
        {
          ModelSetLocalStart(url + ".u." + String(i), level[i]);
          level[i] = (((r_bals * 5) / level[i]) - r_bals); //считаем сопротивление
        }
      }

      if (mode > 1)
      {
        if (mode == 3)
        {
          ModelSetLocalStart(url + ".r." + String(i), level[i]);
        }
        float logR2 = log(level[i]);
        level[i] = (1.0 / (a * 0.001 + b * logR2 * 0.0001 + c * logR2 * logR2 * logR2 * 0.0000001)); //пересчет в температуру
      }
    }

    ModelSetLocalStart(url + "." + String(i), level[i]);
    if (active)
    {
      pub_value(mqtt, i, String(level[i]));
    }
  }
  return true;
}

menuItemAdd(ADS1115Model)

    void ADS1115Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");

  for (byte i = 0; i < 4; i++)
  {
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + "." + String(i);
      data["type"] = "in.analog";
      if (mode == 0)
      {
        data["val"] = level[i];
      }
      data["mqtt"] = mqtt + "/" + String(i);
    }

    if (mode)
    {
      {
        JsonObject data = array2.createNestedObject();
        data["code"] = url + ".adc." + String(i);
        data["type"] = "in.analog";
      }
      if (mode == 2)
      {
        JsonObject data = array2.createNestedObject();
        data["code"] = url + ".u." + String(i);
        data["type"] = "in.analog";
        data["units"] = "V";
        data["min"] = 0;
        data["max"] = 5;
      }
      if (mode == 2)
      {
        JsonObject data = array2.createNestedObject();
        data["code"] = url + ".r." + String(i);
        data["type"] = "in.analog";
        data["units"] = "Oh";
        data["min"] = 0;
        data["max"] = r_nom;
      }
    }
  }
}

void ADS1115_init()
{
  constexpr uint8_t ADDR[] = ADS1115_ADDR;
#ifdef ADS1115_NAME
  const String NAME_[] = ADS1115_NAME;
#endif
#ifdef ADS1115_MODE
  const byte mode[] = ADS1115_MODE;
#endif

  int cnt = COUNT(ADDR);
  for (int i = 0; i < cnt; i++)
  {
#ifdef ADS1115_NAME
#ifdef ADS1115_MODE
    addModel(new ADS1115Model(ADDR[i], NAME_[i], mode[i]));
#else
    addModel(new ADS1115Model(ADDR[i], NAME_[i]));
#endif
#else
#ifdef ADS1115_MODE
    addModel(new ADS1115Model(ADDR[i], "ADS", mode[i]));
#else
    addModel(new ADS1115Model(ADDR[i]));
#endif
#endif
  }
}