class TERMOSTATModel : public BaseModule
{
public:
  TERMOSTATModel(uint8_t p, String name_ = "TERMOSTAT");
  void loop();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);
  String get_name() { return url; };

private:
  void configJson();
  void load();
  bool save();
  void upd();
  void recalc();

  String baseJson = "/pages_base/termost.json";

  String temp_mqtt;
  double temp_v;
  String z_mqtt;
  double temp_z;
  byte type;
  float out_d;
  String out_relay_mqtt;
  byte relay;
  int interval_;

  byte pin;
  String name;
  String url;
};

void TERMOSTATModel::configJson()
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

TERMOSTATModel::TERMOSTATModel(uint8_t p, String name_)
{
  name = name_;
  pin = p;
  url = "TERMOSTAT-" + String(pin);

  temp_mqtt = "m/temp/in";
  z_mqtt = "m/temp/set";
  temp_z = 30;
  type = 0;
  out_d = 5;
  out_relay_mqtt = "m/temp/relay";
  interval_ = 20;
  relay = 0;

  configJson();
  load();

  to_debug(2, "TERMOSTT init", name_);
}

void TERMOSTATModel::upd()
{
  subscribe_value(temp_mqtt);
  subscribe_value(z_mqtt);
}

void TERMOSTATModel::load()
{
  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open TERMOSTAT config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  //Serial.println(line);
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "parseObject() failed");
  }
  else
  {

    loadStr(temp_mqtt, "temp_mqtt", root);
    loadStr(z_mqtt, "z_mqtt", root);
    loadStr(out_relay_mqtt, "out_relay_mqtt", root)
        loadFloat(temp_z, "temp_z", root);
    loadFloat(out_d, "out_d", root);
    loadInt(temp_z, "type", root);
    loadInt(interval_, "interval_", root);

    if (interval_ < MIN_INTERVAL)
      interval_ = 3;
    upd();
  }
}

void TERMOSTATModel::dataIn(String mqtt_str, String val_s)
{
  if ((temp_mqtt == mqtt_str) || (mqtt_str == "l" + url + ".temp_v"))
  {
    temp_v = StringToFloat(val_s);
    save();
    recalc();
  }
  if ((z_mqtt == mqtt_str) || (mqtt_str == "l" + url + ".temp_z"))
  {
    temp_z = StringToFloat(val_s);
    save();
    recalc();
  }
}

void TERMOSTATModel::recalc()
{
  if (temp_z + out_d < temp_v)
  {
    relay = type ? 255 : 0;
    pub_value_t(out_relay_mqtt, relay);
  }
  if (temp_z - out_d > temp_v)
  {
    relay = type ? 0 : 255;
    pub_value_t(out_relay_mqtt, relay);
  }
  pub_value_t(out_relay_mqtt, relay);
}

bool TERMOSTATModel::save()
{
  DynamicJsonDocument root(1024);

  varToDict(temp_mqtt, "temp_mqtt", root);
  varToDict(z_mqtt, "z_mqtt", root);
  varToDict(out_relay_mqtt, "out_relay_mqtt", root)
      varToDict(temp_z, "temp_z", root);
  varToDict(out_d, "out_d", root);
  varToDict(temp_z, "type", root);
  varToDict(interval_, "interval_", root);

  File configFile = FileFS.open("/config/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open config file for writing");
    return false;
  }
  else
  {
    serializeJson(root, configFile);
    configFile.close();
  }

  upd();
  return true;
}

bool TERMOSTATModel::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("temp_mqtt"))
  {
    temp_mqtt = server.arg("temp_mqtt");
    z_mqtt = server.arg("z_mqtt");
    temp_z = StringToFloat(server.arg("temp_z"));
    type = StringToInt(server.arg("type"));
    out_d = StringToFloat(server.arg("out_d"));
    out_relay_mqtt = server.arg("out_relay_mqtt");
    interval_ = StringToInt(server.arg("interval_"));
    if (interval_ < MIN_INTERVAL)
      interval_ = 3;
  }

  root["temp_z"] = temp_z;
  root["out_d"] = out_d;
  root["type"] = type;
  root["interval_"] = interval_;

  if (server.hasArg("temp_mqtt"))
  {
    if (save())
    {
      root["msg"] = "Data updated.";
    }
    else
    {
      root["err"] = "Data updated error.";
    }
  }

  root["temp_mqtt"] = temp_mqtt;
  root["z_mqtt"] = z_mqtt;
  root["out_relay_mqtt"] = out_relay_mqtt;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void TERMOSTATModel::loop()
{
  byte temp_period = (t_sec % (interval_ * T_PERIOD));
  if (temp_period != T_PERIOD)
    return;

  recalc();
}

void TERMOSTATModel::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

void TERMOSTATModel::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url + ".relay";
  data["type"] = "in.didgi";
  data["val"] = relay;
  data["mqtt"] = out_relay_mqtt.substring(1);
}

void TERMOSTATModel_init()
{
  const String NAME_[] = TERMOSTAT_NAME;

  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++)
  {
    addModel(new TERMOSTATModel(i, NAME_[i]));
  }
}