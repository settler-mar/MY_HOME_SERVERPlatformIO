class Bmp180Model : public BaseModule
{
public:
  Bmp180Model(uint8_t addr_, String name_ = "BMP180");
  Bmp180Model(String name_ = "BMP180");
  boolean sensor();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  String get_name() { return url; };

private:
  unsigned long prev_period;
  void configJson();
  void init();
  String baseJson = "/pages_base/bmp180.json";
  uint8_t addr;
  String name;
  String url;

  float temp = 0;
  float pre = 0;

  Adafruit_BMP085 bme;

  String mqtt_temp;
  String mqtt_pre;

  boolean active;
  int interval;
};

void Bmp180Model::configJson()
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

void Bmp180Model::init()
{
  url = "bmp180-" + PrintBytes(addr);

  if (!bme.begin(addr))
  {
    to_debug(3, "Could not find a valid BMP180(" + PrintBytes(addr) + ") sensor, check wiring! ");
    active = false;
  }

  interval = 3;
  mqtt_temp = "/home/" + url + "/temp";
  mqtt_pre = "/home/" + url + "/pre";

  configJson();

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    File configFile = FileFS.open("/bmp180.json", "r");
    if (!configFile)
    {
      to_debug(3, "Failed to open bmp180 config file for reding");
      return;
    }
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "bmp180 read cofig", "parseObject() failed");
  }
  else
  {
    mqtt_temp = root["mqtt_temp"].as<String>();
    mqtt_pre = root["mqtt_pre"].as<String>();

    interval = StringToInt(root["interval"].as<String>());
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  to_debug(2, "BMP180(" + PrintBytes(addr) + ") init", String(name));
}

Bmp180Model::Bmp180Model(String name_)
{
  name = name_;
  addr = BMP085_I2CADDR;
  init();
}

Bmp180Model::Bmp180Model(uint8_t addr_, String name_)
{
  name = name_;
  addr = addr_;
  init();
}

bool Bmp180Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval"))
  {
    mqtt_temp = server.arg("mqtt_temp");
    mqtt_pre = server.arg("mqtt_pre");
    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  root["mqtt_temp"] = mqtt_temp;
  root["mqtt_pre"] = mqtt_pre;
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

  root["val_temp"] = temp;
  root["val_pre"] = pre;

#ifdef LOACAL_DO
  root["local_name_temp"] = url + ".temp";
  root["local_name_pre"] = url + ".pre";
#endif

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean Bmp180Model::sensor()
{
  sensor_test(interval);

  temp = bme.readTemperature();

  pre = (float)bme.readPressure();
  if (PRESSURE_TYPE == 2)
  {
    pre = pre / 133.322;
  }

  if (active)
  {
    pub_value(mqtt_temp, temp);
    pub_value(mqtt_pre, pre);
  }
  ModelSetLocalStart(url + ".temp", temp);
  ModelSetLocalStart(url + ".pre", pre);
  return true;
}

void Bmp180Model::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

void Bmp180Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp";
    data["type"] = "in.analog";
    data["val"] = temp;
    data["mqtt"] = mqtt_temp;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".pre";
    data["type"] = "in.analog";
    data["val"] = pre;
    data["mqtt"] = mqtt_pre;
  }
}

void Bmp180Model_init()
{
  constexpr uint8_t BME_ADDR[] = BMP_180;
#ifdef BMP_180_NAME
  const String BMP_180_NAME_[] = BMP_180_NAME;
#endif

  int cnt = COUNT(BME_ADDR);
  for (int i = 0; i < cnt; i++)
  {
#ifdef BMP_180_NAME
    if (BME_ADDR[i] == 0)
    {
      addModel(new Bmp180Model(BMP_180_NAME_[i]));
    }
    else
    {
      addModel(new Bmp180Model(BME_ADDR[i], BMP_180_NAME_[i]));
    }
#else
    if (BME_ADDR[i] == 0)
    {
      addModel(new Bmp180Model());
    }
    else
    {
      addModel(new Bmp180Model(BME_ADDR[i]));
    }
#endif
  }
}