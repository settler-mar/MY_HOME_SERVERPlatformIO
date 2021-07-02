#include "ClosedCube_HDC1080.h"

class HDC1080Model : public BaseModule
{
public:
  HDC1080Model(uint8_t addr_, String name_ = "HDC1080");
  boolean sensor();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  String get_name() { return url; };

private:
  unsigned long prev_period;
  void configJson();
  void init();
  String baseJson = "/pages_base/SI7021.json";
  uint8_t addr;
  String name;
  String url;

  float temp = 0;
  float hum = 0;

  //HDC1080 sensor;
  ClosedCube_HDC1080 sensor;

  String mqtt_temp;
  String mqtt_hum;

  boolean active;
  int interval;
};

void HDC1080Model::configJson()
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

void HDC1080Model::init()
{
  url = "HDC1080-" + PrintBytes(addr);

  sensor.begin(addr);
  //if (!sensor.begin(addr)) {
  //  to_debug(3,"Could not find a valid HDC1080 sensor on "+PrintBytes(addr)+", check wiring! ");
  //  active = false;
  //}/**/

  interval = 3;
  mqtt_temp = "/home/" + url + "/temp";
  mqtt_hum = "/home/" + url + "/hum";

  configJson();

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open HDC1080 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "HDC1080 read cofig", "parseObject() failed");
  }
  else
  {
    mqtt_temp = root["mqtt_temp"].as<String>();
    mqtt_hum = root["mqtt_hum"].as<String>();

    interval = StringToInt(root["interval"].as<String>());
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  to_debug(2, "HDC1080(" + PrintBytes(addr) + ") init", String(name));
}

HDC1080Model::HDC1080Model(uint8_t addr_, String name_)
{
  name = name_;
  addr = addr_;
  init();
}

bool HDC1080Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("interval"))
  {
    mqtt_temp = server.arg("mqtt_temp");
    mqtt_hum = server.arg("mqtt_hum");

    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = 3;
    active = true;
  }

  root["mqtt_temp"] = mqtt_temp;
  root["mqtt_hum"] = mqtt_hum;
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
  root["val_hum"] = hum;

  root["model"] = "HDC1080";

  root["rev"] = sensor.readManufacturerId();

  root["local_name_temp"] = url + ".temp";
  root["local_name_hum"] = url + ".hum";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean HDC1080Model::sensor()
{
  sensor_test(interval);

  temp = sensor.readTemperature();

  hum = sensor.readHumidity();

  if (active)
  {
    pub_value(mqtt_temp, temp);
    pub_value(mqtt_hum, hum);
  }
  ModelSetLocalStart(url + ".temp", temp);
  ModelSetLocalStart(url + ".hum", hum);
  return true;
}

void HDC1080Model::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

void HDC1080Model::val(JsonDocument &root)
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
    data["code"] = url + ".hum";
    data["type"] = "in.analog";
    data["val"] = hum;
    data["mqtt"] = mqtt_hum;
  }
}

void HDC1080Model_init()
{
  constexpr uint8_t HDC1080_ADDR[] = hdc1080_ADDR;
#ifdef HDC1080_NAME
  const String HDC1080_NAME_[] = HDC1080_NAME;
#endif

  int cnt = COUNT(HDC1080_ADDR);
  for (int i = 0; i < cnt; i++)
  {
#ifdef HDC1080_NAME
    addModel(new HDC1080Model(HDC1080_ADDR[i], HDC1080_NAME_[i]));
#else
    addModel(new HDC1080Model(HDC1080_ADDR[i]));
#endif
  }
}