#define btn_max_list 3

class BUTTON_LONG_Model : public BaseModule
{
public:
  BUTTON_LONG_Model(String _name = "button long", byte i = 0);
  void loop();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);
  String get_name() { return url; };

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save();
  void print(byte i);

  String baseJson = "/pages_base/buttons_long.json";

  String url = "btn-lg";
  String name;

  byte btn_cnt = 0;
  String off_str[btn_max_list];
  String btn_addr[btn_max_list];
  byte long_after = 10;
  byte long_period = 5;
  byte method_send = 0;
  byte start_send = 1;

  String addr_out = "m/button/st";
  String out = "";

  long is_pressed[btn_max_list];
  byte has_pressed = 0;
};

BUTTON_LONG_Model::BUTTON_LONG_Model(String _name, byte i)
{
  name = _name;
  url = url + "" + String(i);
  configJson();
  load();
  init();
}

boolean BUTTON_LONG_Model::configJson()
{
  tryLoad("BUTTON page", baseJson, JSON, 3042);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing", url);
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

boolean BUTTON_LONG_Model::load()
{
  btn_cnt = 0;
  tryLoad("BUTTONS load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_out, "addr_out", root);
  loadInt(long_after, "long_after", root);
  loadInt(long_period, "long_period", root);
  loadInt(method_send, "method_send", root);
  loadInt(start_send, "start_send", root);

  btn_cnt = root["buttons"].size();
  for (byte i = 0; i < btn_cnt; i++)
  {
    JsonObject btn = root["buttons"][i];
    loadStr(btn_addr[i], "addr", btn);
    loadStr(off_str[i], "off", btn);
  }
}

bool BUTTON_LONG_Model::save()
{
  DynamicJsonDocument root(1024);

  varToDict(addr_out, "addr_out", root);
  varToDict(long_after, "long_after", root);
  varToDict(long_period, "long_period", root);
  varToDict(method_send, "method_send", root);
  varToDict(start_send, "start_send", root);

  JsonArray tasks = root.createNestedArray("buttons");

  for (int j = 0; j < btn_cnt; j++)
  {
    JsonObject data = tasks.createNestedObject();
    data["addr"] = btn_addr[j];
    data["off"] = off_str[j];
  }

  trySave("BUTTONS save config", "/config/" + url + ".json", root);
  return true;
}

void BUTTON_LONG_Model::init()
{
  for (int j = 0; j < btn_max_list; j++)
  {
    is_pressed[j] = -1;
  }
}

void BUTTON_LONG_Model::print(byte i)
{
  ModelSetLocalStart(url, i);
  if (method_send == 0)
  {
    pub_value(addr_out + String(i), 255);
  }
  else
  {
    pub_value(addr_out, i);
  }
}

void BUTTON_LONG_Model::loop()
{
  if (has_pressed == 0)
    return;

  for (byte i = 0; i < btn_cnt; i++)
  {
    if (is_pressed[i])
    {
      is_pressed[i]--;
      if (is_pressed[i] == 0)
      {
        print(i);
        is_pressed[i] = long_period;
      }
    }
  }
}

menuItemAdd(BUTTON_LONG_Model)

    bool BUTTON_LONG_Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("addr_out"))
  {
    addr_out = server.arg("addr_out");
    //dot = StringToInt(server.arg("dot"));
    serverGetInt(long_after, "long_after");
    serverGetInt(long_period, "long_period");
    serverGetInt(method_send, "method_send");
    serverGetInt(start_send, "start_send");

    btn_cnt = 0;
    byte cnt_a = 0;
    String value_t;
    String name_t;

    for (byte i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);

      if (name_t == "input" || name_t == "input[]")
      {
        if (btn_cnt == btn_max_list)
          continue;
        btn_addr[btn_cnt] = value_t;
        btn_cnt++;
        continue;
      }
      if (name_t == "input_off_st" || name_t == "input_off_st[]")
      {
        if (cnt_a == btn_max_list)
          continue;
        off_str[cnt_a] = value_t;
        cnt_a++;
        continue;
      }
    }
  }

  varToDict(addr_out, "addr_out", root);
  varToDict(long_after, "long_after", root);
  varToDict(long_period, "long_period", root);
  varToDict(method_send, "method_send", root);
  varToDict(start_send, "start_send", root);

  JsonArray input_ = root.createNestedArray("input");
  JsonArray input_off_ = root.createNestedArray("input_off_st");

  for (byte i = 0; i < btn_cnt; i++)
  {
    input_.add(btn_addr[i]);
    input_off_.add(off_str[i]);
  }

  if (server.hasArg("addr_out"))
  {
    if (!save())
    {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else
    {
      init();
      root["msg"] = "Data updated.";
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void BUTTON_LONG_Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = out;
  data["mqtt"] = addr_out;
}

void BUTTON_LONG_Model::dataIn(String addr, String val)
{
  for (byte i = 0; i < btn_cnt; i++)
  {
    if (addr == btn_addr[i])
    {
      if (val == off_str[i])
      {
        is_pressed[i] = 0;
        has_pressed--;
      }
      else
      {
        if (start_send)
        {
          print(i);
        }
        is_pressed[i] = long_after;
        has_pressed++;
      }
    }
  }
}

void BUTTON_LONG_Model_init()
{
  const String NAME_[] = BUTTON_LONG;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++)
  {
    addModel(new BUTTON_LONG_Model(NAME_[i], i));
  }
}