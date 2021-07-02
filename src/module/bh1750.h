class BH1750Model : public BaseModule
{
public:
  BH1750Model(uint8_t addr_, String name_ = "BH1750");
  BH1750Model(String name_ = "BH1750");
  boolean sensor();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  String get_name() { return url; };

private:
  unsigned long prev_period;
  void configJson();
  void init();
  String baseJson = "/pages_base/bh1750.json";
  uint8_t addr;
  String name;
  String url;

  uint16_t lux = 0;

  BH1750 bme;

  String mqtt;
  boolean active;
  int interval;
};

void BH1750Model::configJson()
{
  File configFile = FileFS.open(baseJson, "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(1024);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

void BH1750Model::init()
{
  url = "bh1750-" + PrintBytes(addr);

  if (addr > 0)
  {
    bme.setArrd(addr);
  }

  if (!bme.begin())
  {
    to_debug(3, "Could not find a valid BH1750(" + PrintBytes(addr) + ") sensor, check wiring! ");
    active = false;
  }

  interval = 3;
  mqtt = "/home/" + url;

  configJson();

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open BH1750 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "BH1750 read cofig", "parseObject() failed");
  }
  else
  {
    mqtt = root["mqtt"].as<String>();
    interval = StringToInt(root["interval"].as<String>());
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  to_debug(2, "BH1750(" + PrintBytes(addr) + ") init", String(name));
}

BH1750Model::BH1750Model(String name_)
{
  name = name_;
  addr = 0x23;
  init();
}

BH1750Model::BH1750Model(uint8_t addr_, String name_)
{
  name = name_;
  addr = addr_;
  init();
}

bool BH1750Model::config_http(String url_)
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
    File configFile = FileFS.open("/config/" + url + ".json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else
    {
      serializeJson(root, configFile);
      configFile.close();
      root["msg"] = "Data updated.";
    }
  }

  root["val"] = lux;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean BH1750Model::sensor()
{
  sensor_test(interval);

  lux = bme.readLightLevel();

  if (active)
  {
    pub_value(mqtt, String(lux));
  }
  ModelSetLocalStart(url, lux);
  return true;
}

void BH1750Model::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

void BH1750Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = lux;
  data["units"] = "lux";
  data["min"] = 0;
  data["max"] = 65535;
  data["mqtt"] = mqtt;
}

void BH1750Model_init()
{
  constexpr uint8_t ADDR[] = BH1750_ADDR;
#ifdef BH1750_NAME
  const String NAME_[] = BH1750_NAME;
#endif

  int cnt = COUNT(ADDR);
  for (int i = 0; i < cnt; i++)
  {
#ifdef BH1750_NAME
    if (ADDR[i] == 0)
    {
      addModel(new BH1750Model(NAME_[i]));
    }
    else
    {
      addModel(new BH1750Model(ADDR[i], NAME_[i]));
    }
#else
    if (ADDR[i] == 0)
    {
      addModel(new BH1750Model());
    }
    else
    {
      addModel(new BH1750Model(ADDR[i]));
    }
#endif
  }
}