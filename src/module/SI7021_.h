#include "Adafruit_Si7021.h"

class SI7021Model : public BaseModule
{
public:
  SI7021Model(String name_ = "SI7021");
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

  //SI7021 sensor;
  Adafruit_Si7021 sens = Adafruit_Si7021();

  String mqtt_temp;
  String mqtt_hum;

  boolean active;
  int interval;
};

void SI7021Model::configJson()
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

void SI7021Model::init()
{
  url = "SI7021";

  /*if (!sens.begin()) {
    to_debug(3,"Could not find a valid SI7021 sensor, check wiring! ");
    active = false;
  }/**/

  interval = 3;
  mqtt_temp = "_/home/" + url + "/temp";
  mqtt_hum = "_/home/" + url + "/hum";

  configJson();

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open SI7021 config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "SI7021 read cofig", "parseObject() failed");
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

  to_debug(2, "SI7021(" + PrintBytes(addr) + ") init", String(name));
}

SI7021Model::SI7021Model(String name_)
{
  name = name_;
  init();
}

bool SI7021Model::config_http(String url_)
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

  switch (sens.getModel())
  {
  case SI_Engineering_Samples:
    root["model"] = ("SI engineering samples");
    break;
  case SI_7013:
    root["model"] = ("Si7013");
    break;
  case SI_7020:
    root["model"] = ("Si7020");
    break;
  case SI_7021:
    root["model"] = ("Si7021");
    break;
  case SI_UNKNOWN:
  default:
    root["model"] = ("Unknown");
  }
  root["rev"] = sens.getRevision();

  root["local_name_temp"] = url + ".temp";
  root["local_name_hum"] = url + ".hum";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

boolean SI7021Model::sensor()
{
  sensor_test(interval);

  temp = sens.readTemperature();

  hum = sens.readHumidity();

  if (active)
  {
    pub_value(mqtt_temp, String(temp));
    pub_value(mqtt_hum, String(hum));
  }
  ModelSetLocalStart(url + ".temp", temp);
  ModelSetLocalStart(url + ".hum", hum);
  return true;
}

void SI7021Model::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

void SI7021Model::val(JsonDocument &root)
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

void SI7021Model_init()
{
#ifdef SI7021_NAME
  addModel(new SI7021Model(SI7021_NAME));
#else
  addModel(new SI7021Model());
#endif
}