class Progressbar : public BaseModule
{
public:
  Progressbar(uint8_t p, String name_ = "Progress bar");
  void loop();
  //void loopFast();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);

  String get_name() { return url; };

private:
  void configJson();
  void load();
  void init();

  void update_p(byte, int);
  void renderMode();

  String baseJson = "/pages_base/progressbar.json";
  uint8_t pin;
  String name;
  String url;

  byte led_cnt = 8;
  byte led_d = 0;

  String mqtt_status = "m/modes/status";
  String addr_out = "m/modes/out";
  String addr_br = "m/modes/br";

  byte mode_cnt = 0;
  byte mode_active = 0;

  byte mode[maxLineCount];
  String addr[maxLineCount];
  float val_min[maxLineCount];
  float val_max[maxLineCount];
  int color_min[maxLineCount];
  int color_max[maxLineCount];
  int color_val[maxLineCount];
  float val_mode[maxLineCount];
  byte br = 7;
};

Progressbar::Progressbar(uint8_t p, String name_)
{
  name = name_;
  pin = p;
  url = "progressbar-" + String(pin);

  //#ifdef MQTT_CLIENT

  //#endif

  configJson();
  load();

  ///pixels.setPin(pin);
  //pixels.begin();
  init();
}

void Progressbar::configJson()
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
  addProtocolList(JSON);
  setMaxListLen(JSON, maxLineCount);

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
};

void Progressbar::load()
{
  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open PROGRESSBAR config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "parseObject() failed");
    return;
  }

  loadStr(addr_out, "addr_out", root);
  loadStr(addr_br, "addr_br", root);
  loadStr(mqtt_status, "mqtt_status", root);
  loadInt(br, "br", root);
  loadInt(led_cnt, "led_cnt", root);

  mode_cnt = root["addr"].size();
  for (byte i = 0; i < mode_cnt; i++)
  {
    mode[i] = StringToInt(root["mode"][i].as<String>());
    addr[i] = root["addr"][i].as<String>();
    val_max[i] = StringToFloat(root["mode_max"][i].as<String>());
    val_min[i] = StringToFloat(root["mode_min"][i].as<String>());
    color_min[i] = StringToInt(root["color_min"][i].as<String>());
    color_max[i] = StringToInt(root["color_max"][i].as<String>());
    color_val[i] = StringToInt(root["color_val"][i].as<String>());
  }
};

void Progressbar::loop()
{
}

void Progressbar::init(){
    //Разослать значение яркости
};

void Progressbar::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

bool Progressbar::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;
  uint8_t i;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id"))
  {
    mode_cnt = 0;

    serverGetStr(addr_out, "addr_out");
    serverGetStr(addr_br, "addr_br");
    serverGetStr(mqtt_status, "mqtt_status");
    serverGetInt(br, "br");
    serverGetInt(led_cnt, "led_cnt");

    byte cnt_mode = 0;
    byte cnt_a = 0;
    byte cnt_b = 0;
    byte cnt_c1 = 0;
    byte cnt_c2 = 0;
    byte cnt_c3 = 0;
    String value_t;
    String name_t;
    for (i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);
      //to_debug(3,name_t,value_t);
      if (server.argName(i) == "mode" || server.argName(i) == "mode[]")
      {
        addr[mode_cnt] = (String)server.arg(i);
        mode_cnt++;
      }

      if (name_t == "mode_mode" || name_t == "mode_mode[]")
      {
        mode[cnt_mode] = StringToInt(value_t);
        cnt_mode++;
      }

      if (name_t == "mode_min" || name_t == "mode_min[]")
      {
        if (value_t.length() == 0)
        {
          val_min[cnt_a] = 0;
        }
        else
        {
          val_min[cnt_a] = StringToFloat(value_t);
        }
        cnt_a++;
      }

      if (name_t == "mode_max" || name_t == "mode_max[]")
      {
        if (value_t.length() == 0)
        {
          val_max[cnt_b] = 100;
        }
        else
        {
          val_max[cnt_b] = StringToFloat(value_t);
        }
        cnt_b++;
      }

      if (name_t == "mode_cmin" || name_t == "mode_cmin[]")
      {
        if (value_t.length() == 0)
        {
          color_min[cnt_c1] = -1;
        }
        else
        {
          color_min[cnt_c1] = StringHEXToInt(value_t);
        }
        cnt_c1++;
      }

      if (name_t == "mode_cmax" || name_t == "mode_cmax[]")
      {
        if (value_t.length() == 0)
        {
          color_max[cnt_c2] = -1;
        }
        else
        {
          color_max[cnt_c2] = StringHEXToInt(value_t);
        }
        cnt_c2++;
      }

      if (name_t == "mode_cval" || name_t == "mode_cval[]")
      {
        if (value_t.length() == 0)
        {
          color_val[cnt_c3] = -1;
        }
        else
        {
          color_val[cnt_c3] = StringHEXToInt(value_t);
        }
        cnt_c3++;
      }
    }
    init();
  }

  varToDict(addr_out, "addr_out", root);
  varToDict(addr_br, "addr_br", root);
  varToDict(mqtt_status, "mqtt_status", root);
  varToDict(br, "br", root);
  varToDict(led_cnt, "led_cnt", root);

  JsonArray mode_min = root.createNestedArray("mode_min");
  JsonArray mode_max = root.createNestedArray("mode_max");
  JsonArray mode_s = root.createNestedArray("mode");
  JsonArray mode_a = root.createNestedArray("addr");
  JsonArray color1 = root.createNestedArray("color_min");
  JsonArray color2 = root.createNestedArray("color_max");
  JsonArray color3 = root.createNestedArray("color_val");
  for (i = 0; i < mode_cnt; i++)
  {
    mode_min.add(val_min[i]);
    mode_max.add(val_max[i]);
    mode_s.add(mode[i]);
    mode_a.add(addr[i]);
    color1.add(color_min[i]);
    color2.add(color_max[i]);
    color3.add(color_val[i]);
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

    if (mode_active >= mode_cnt)
    {
      mode_active = 0;
      renderMode();
    }
  }

  JsonArray data = root.createNestedArray("mode");
  JsonArray data_m = root.createNestedArray("mode_mode");
  JsonArray mode_color1 = root.createNestedArray("mode_cmin");
  JsonArray mode_color2 = root.createNestedArray("mode_cmax");
  JsonArray mode_color3 = root.createNestedArray("mode_cval");
  for (int j = 0; j < mode_cnt; j++)
  {
    data.add(addr[j]);
    data_m.add(mode[j]);
    mode_color1.add(color_min[j]);
    mode_color2.add(color_max[j]);
    mode_color3.add(color_val[j]);
  }
  varToDict(addr_out, "addr_out", root);
  varToDict(addr_br, "addr_br", root);
  varToDict(mqtt_status, "mqtt_status", root);
  varToDict(br, "br", root);
  varToDict(led_cnt, "led_cnt", root);

  root["id"] = "progressbar";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void Progressbar::val(JsonDocument &root)
{
}

void Progressbar::update_p(byte j, int val)
{
  if (val < 0)
  {
    pub_value(addr_br, j, String(0));
  }
  else
  {
    pub_value(addr_br, j, String(br));
    pub_value(addr_out, j, String(br));
  }
}

void Progressbar::renderMode()
{
  int index = 0;
  byte q = led_cnt;
  if (color_val[mode_active] != -1)
  {
    q--;
  }

  if (val_mode[mode_active] > val_max[mode_active])
  {
    index = q;
  }
  else if (val_mode[mode_active] < val_min[mode_active])
  {
    index = 0;
  }
  else
  {
    float d = val_max[mode_active] - val_min[mode_active];
    float d2 = val_mode[mode_active] - val_min[mode_active];

    d = q * (d2 / d);
    index = round(d);
    if (index > q)
    {
      index = q;
    }
    else if (index < 0)
    {
      index = 0;
    }
  }

  //color_min[maxLineCount];
  //color_max[maxLineCount];
  //color_val[maxLineCount];
  int j = 0;
  for (; j < index; j++)
  {
    if (color_min[mode_active] != -1)
    {
      update_p(j, color_min[mode_active]);
      // pixels->setPixelColor(j, color_min[mode_active]);
    }
    else
    {
      update_p(j, -1);
      // pixels->setPixelColor(j, 0);
    }
  }

  if (color_val[mode_active] != -1)
  {
    update_p(j, color_val[mode_active]);
    // pixels->setPixelColor(j, color_val[mode_active]);
    j++;
  }

  for (; j < led_cnt; j++)
  {
    if (color_max[mode_active] != -1)
    {
      update_p(j, color_val[mode_active]);
      // pixels->setPixelColor(j, color_max[mode_active]);
    }
    else
    {
      update_p(j, -1);
      // pixels->setPixelColor(j, 0);
    }
  }
  // to_debug(3,"progress",index);
}

void Progressbar::dataIn(String mqtt_str, String val_s)
{
  for (int j = 0; j < mode_cnt; j++)
  {
    if (addr[j] == mqtt_str)
    {
      float v = StringToInt(val_s);
      if (val_mode[j] != v)
      {
        val_mode[j] = v;
        if (j == mode_active)
        {
          renderMode();
        }
      }
      //local_pub(url+".val."+String(j),val_mode[j]);
    }
  }

  if (mqtt_status == mqtt_str)
  {
    int v = StringToInt(val_s);
    if (mode_active != v)
    {
      mode_active = v;
      if (mode_active >= mode_cnt)
      {
        mode_active = 0;
      }
      renderMode();
    }
  };
}

void Progressbar_Model_init()
{
  const String NAME_[] = PROGRESS_BAR_NAME;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++)
  {
    addModel(new Progressbar(i, NAME_[i]));
  }
}