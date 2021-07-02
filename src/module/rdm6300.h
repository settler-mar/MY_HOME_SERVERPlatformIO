class RDM6300Model : public BaseModule
{
public:
  RDM6300Model(String name_ = "RDM6300");
  void loop();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  String get_name() { return url; };

private:
  void configJson();
  String baseJson = "/pages_base/rdm6300.json";
  String name;
  String url;
  String value = "";
  String buff;
  float interval = 0.5;
  int time = 0;
  String mqtt;
};

void RDM6300Model::configJson()
{
  File configFile = FileFS.open(baseJson, "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open json file", baseJson);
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

RDM6300Model::RDM6300Model(String name_)
{
  name = name_;
  url = "RDM6300";

  if (debug_lavel < 2)
  {
    debug_lavel = 2;
  }
  RDM6300_.begin(9600);

  mqtt = "/RDM6300";
  configJson();

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    File configFile = FileFS.open("/rdm6300.json", "r");
    if (!configFile)
    {
      to_debug(3, "Failed to open RDM6300 config file for reding");
      return;
    }
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "RDM6300 read cofig", "parseObject() failed");
  }
  else
  {
    mqtt = root["mqtt"].as<String>();
    interval = StringToFloat(root["interval"].as<String>());
  }

  to_debug(2, "RDM6300 init", name_);
}

bool RDM6300Model::config_http(String url_)
{
  /*Serial.println();
    Serial.println(url_);
    Serial.println(url);*/
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id"))
  {
    mqtt = server.arg("mqtt");
    interval = StringToFloat(server.arg("interval"));
  }

  root["mqtt"] = mqtt;
  root["interval"] = interval;

  if (server.hasArg("id"))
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

  root["val"] = value;
  root["id"] = url;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void RDM6300Model::loop()
{
  byte buf;
  String value_;
  while (RDM6300_.available() > 0)
  {
    buf = RDM6300_.read();

    if (buf == 0x03)
    {
      value_ = buff;
      buff = "";
    }
    else if (buf == 0x02)
    {
      buff = "";
      continue;
    }
    else
    {
      buff += char(buf);
      continue;
    }

    if (value_ == 0 || (value_ == value && time < pulse_perion * interval))
    {
    }
    else
    {
      value = value_;
      time = 0;

      pub_value(mqtt, value);
      ModelSetLocalStart(url, value);
    }
  }

  if (time < pulse_perion * interval)
    time++;
}

void RDM6300Model::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

void RDM6300Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = value;
  data["mqtt"] = mqtt;
}

void RDM6300Model_init()
{
#ifdef RDM6300_NAME
  addModel(new RDM6300Model(RDM6300_NAME));
#else
  addModel(new RDM6300Model());
#endif
}