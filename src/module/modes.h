class MODES : public BaseModule
{
public:
  MODES(byte, String);
  //void loop();
  //void loopFast();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);

  void dataIn(String, String);
  String get_name() { return url; };

private:
  void configJson();
  void loadData();

  void gotoMode(byte);

  byte mode_cnt = 0;
  byte mode_select = 0;

  String baseJson = "/pages_base/modes.json";
  String name;
  String url;

  String mqtt_next = "m/modes/next";
  String mqtt_status = "m/modes/status";
  String mqtt_send = "m/modes/mqtt_send";
  String mqtt_out = "m/modes/mqtt_out";
  String mqtt_up = "m/encoder/right";
  String mqtt_down = "m/encoder/left";

  byte mode[maxLineCount];
  String addr[maxLineCount];
  float val_max[maxLineCount];
  float val_min[maxLineCount];
  float val_delta[maxLineCount];
  String val_old[maxLineCount];
  String val_now[maxLineCount];
};

void MODES::configJson()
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

  DynamicJsonDocument JSON(2048);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;
  setMaxListLen(JSON, maxLineCount);

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

void MODES::loadData()
{
  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open ENCODER config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "parseObject() failed");
    return;
  }

  mqtt_next = root["mqtt_next"].as<String>();
  mqtt_status = root["mqtt_status"].as<String>();
  mqtt_send = root["mqtt_send"].as<String>();
  mqtt_out = root["mqtt_out"].as<String>();
  mqtt_up = root["mqtt_up"].as<String>();
  mqtt_down = root["mqtt_down"].as<String>();

  mode_cnt = root["addr"].size();
  for (byte i = 0; i < mode_cnt; i++)
  {
    mode[i] = StringToInt(root["mode"][i].as<String>());
    addr[i] = root["addr"][i].as<String>();
    val_max[i] = StringToFloat(root["mode_max"][i].as<String>());
    val_min[i] = StringToFloat(root["mode_min"][i].as<String>());
    val_delta[i] = StringToFloat(root["mode_delta"][i].as<String>());
  }
}

MODES::MODES(byte i, String name_)
{
  url = "modes-" + String(i);
  name = name_;

  configJson();

  loadData();
}

void MODES::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

bool MODES::config_http(String url_)
{
  uint8_t i;

  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id"))
  {
    mode_cnt = 0;

    mqtt_status = (String)server.arg("mqtt_status");
    mqtt_next = (String)server.arg("mqtt_next");
    mqtt_send = (String)server.arg("mqtt_send");
    mqtt_out = (String)server.arg("mqtt_out");
    mqtt_up = (String)server.arg("mqtt_up");
    mqtt_down = (String)server.arg("mqtt_down");

    byte cnt_mode = 0;
    byte cnt_a = 0;
    byte cnt_b = 0;
    byte cnt_c = 0;
    String value_t;
    for (i = 0; i < server.args(); i++)
    {
      if (server.argName(i) == "mode_mode" || server.argName(i) == "mode_mode[]")
      {
        mode[cnt_mode] = StringToInt((String)server.arg(i));
        cnt_mode++;
      }

      if (server.argName(i) == "mode_min" || server.argName(i) == "mode_min[]")
      {
        value_t = (String)server.arg(i);
        if (value_t == "")
        {
          val_min[cnt_a] = 0;
        }
        else
        {
          val_min[cnt_a] = StringToFloat(value_t);
        }
        cnt_a++;
      }

      if (server.argName(i) == "mode_max" || server.argName(i) == "mode_max[]")
      {
        value_t = (String)server.arg(i);
        if (value_t == "")
        {
          val_max[cnt_b] = 100;
        }
        else
        {
          val_max[cnt_b] = StringToFloat(value_t);
        }
        cnt_b++;
      }

      if (server.argName(i) == "mode_delta" || server.argName(i) == "mode_delta[]")
      {
        value_t = (String)server.arg(i);
        if (value_t == "")
        {
          val_delta[cnt_c] = 1;
        }
        else
        {
          val_delta[cnt_c] = StringToFloat(value_t);
        }
        cnt_c++;
      }

      if (server.argName(i) == "mode" || server.argName(i) == "mode[]")
      {
        addr[mode_cnt] = (String)server.arg(i);
        mode_cnt++;
      }
    }
  }

  root["mqtt_status"] = mqtt_status;
  root["mqtt_next"] = mqtt_next;
  root["mqtt_send"] = mqtt_send;
  root["mqtt_out"] = mqtt_out;
  root["mqtt_up"] = mqtt_up;
  root["mqtt_down"] = mqtt_down;

  JsonArray mode_min = root.createNestedArray("mode_min");
  JsonArray mode_max = root.createNestedArray("mode_max");
  JsonArray mode_delta = root.createNestedArray("mode_delta");
  JsonArray mode_s = root.createNestedArray("mode");
  JsonArray mode_a = root.createNestedArray("addr");
  for (i = 0; i < mode_cnt; i++)
  {
    mode_min.add(val_min[i]);
    mode_max.add(val_max[i]);
    mode_delta.add(val_delta[i]);
    mode_s.add(mode[i]);
    mode_a.add(addr[i]);
  }

  if (server.hasArg("id"))
  {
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
  }

  JsonArray data = root.createNestedArray("mode");
  JsonArray data_m = root.createNestedArray("mode_mode");

  for (int j = 0; j < mode_cnt; j++)
  {
    data.add(addr[j]);
    data_m.add(mode[j]);
  }
  root["mqtt_status"] = mqtt_status;
  root["mqtt_next"] = mqtt_next;
  root["mqtt_send"] = mqtt_send;
  root["mqtt_out"] = mqtt_out;
  root["mqtt_up"] = mqtt_up;
  root["mqtt_down"] = mqtt_down;

  root["id"] = "mode";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void MODES::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".mode";
    data["type"] = "in.analog";
    data["min"] = 0;
    data["max"] = mode_cnt - 1;
    data["val"] = mode_select;
    data["mqtt"] = mqtt_status;
  }

  for (int j = 0; j < mode_cnt; j++)
  {
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".val." + String(j);
      data["type"] = "in.analog";
      data["min"] = val_min[j];
      data["max"] = val_max[j];
      data["val"] = val_now[j];
      data["mqtt"] = addr[j];
    }
  }
}

void MODES::gotoMode(byte k)
{
  k = k % mode_cnt;
  val_now[mode_select] = val_old[mode_select];
  ModelSetLocalStart(url + ".val." + String(mode_select), val_now[mode_select]);
  mode_select = k;
  ModelSetLocalStart(url + ".mode", mode_select);
}

void MODES::dataIn(String mqtt_str, String val_s)
{
  //to_debug(3,mqtt_str, val_s);
  for (int j = 0; j < mode_cnt; j++)
  {
    if (addr[j] == mqtt_str)
    {
      val_now[j] = val_s;
      val_old[j] = val_now[j];
      ModelSetLocalStart(url + ".val." + String(j), val_now[j]);
    }
  }

  if (mqtt_status == mqtt_str)
  {
    gotoMode(StringToInt(val_s));
    pub_value_t(mqtt_out, val_now[mode_select]);
  };

  if (StringToInt(val_s) != 255)
  {
    return;
  }

  if (mqtt_next == mqtt_str)
  {
    gotoMode(mode_select + 1);
    pub_value_t(mqtt_status, mode_select);
    pub_value_t(mqtt_out, val_now[mode_select]);
  };

  if (mqtt_send == mqtt_str)
  {
    val_old[mode_select] = val_now[mode_select];
    pub_value_t(addr[mode_select], val_now[mode_select]);
  };

  if (mqtt_up == mqtt_str)
  {
    float val = StringToFloat(val_now[mode_select]);
    val = val + val_delta[mode_select];
    if (val > val_max[mode_select])
      val = val_max[mode_select];
    val_now[mode_select] = String(val);

    ModelSetLocalStart(url + ".val." + String(mode_select), val_now[mode_select]);

    if (mode[mode_select] == 1)
    {
      val_old[mode_select] = val_now[mode_select];
      pub_value_t(addr[mode_select], val_now[mode_select]);
    }

    pub_value_t(mqtt_out, val_now[mode_select]);
  };

  if (mqtt_down == mqtt_str)
  {
    float val = StringToFloat(val_now[mode_select]);
    val = val - val_delta[mode_select];
    if (val < val)
      val = val_min[mode_select];
    val_now[mode_select] = String(val);

    ModelSetLocalStart(url + ".val." + String(mode_select), val_now[mode_select]);

    if (mode[mode_select] == 1)
    {
      val_old[mode_select] = val_now[mode_select];
      pub_value_t(addr[mode_select], val_now[mode_select]);
    }

    pub_value_t(mqtt_out, val_now[mode_select]);
  };
}

void MODES_init()
{
  const String NAME_[] = MODES_NAME;

  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++)
  {
    addModel(new MODES(i, NAME_[i]));
  }
}