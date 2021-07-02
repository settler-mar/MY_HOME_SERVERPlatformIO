#define btn_max_list 3
#ifndef BTN_MIN_INTERVAL
#define BTN_MIN_INTERVAL 2
#endif

class BUTTON_Model : public BaseModule
{
public:
  BUTTON_Model(String _name = "button", byte i = 0);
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
  void print();

  String baseJson = "/pages_base/buttons.json";

  String url = "button";
  String name;

  byte btn_cnt = 0;
  String off_str[btn_max_list];
  String btn_addr[btn_max_list];
  byte long_after = 10;
  byte long_period = 5;
  byte max_pause = 5;
  byte method_send = 0;
  byte method_long = 0;

  byte processed_i = 0;
  byte has_pressed = 0;
  byte key_map[3];
  byte last_key = 0;
  bool long_map[3];
  int is_pressed[btn_max_list];
  int time_click;
  bool isLong = false;
  bool isPress = false;
  byte wait_pause = 0;
  bool isDouble = false;

  String addr_out = "m/button/st";
  String out = "";
};

BUTTON_Model::BUTTON_Model(String _name, byte i)
{
  name = _name;
  url = url + "" + String(i);
  configJson();
  load();
  init();
}

void BUTTON_Model::print()
{
  out = "";
  if (isDouble)
  {
    out += "W";
    if (isLong && method_long != 2)
      out += "L";
    out += min(key_map[0], key_map[1]);
    out += max(key_map[0], key_map[1]);
  }
  else
  {
    if (method_long == 1 && isLong)
    {
      out += "L";
    }
    for (byte i = 0; i < processed_i; i++)
    {
      if (i > 0)
        out += "_";
      if (method_long == 0 && long_map[i])
      {
        out += "L";
      }
      out += key_map[i];
    }
  }
  ModelSetLocalStart(url, out);
  if (method_send == 0)
  {
    pub_value(addr_out + out, 255);
  }
  else
  {
    pub_value(addr_out, out);
  }
  //Serial.println(out);
}

boolean BUTTON_Model::configJson()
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

boolean BUTTON_Model::load()
{
  btn_cnt = 0;
  tryLoad("BUTTONS load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_out, "addr_out", root);
  loadInt(long_after, "long_after", root);
  loadInt(long_period, "long_period", root);
  loadInt(max_pause, "max_pause", root);
  loadInt(method_send, "method_send", root);
  loadInt(method_long, "method_long", root);

  btn_cnt = root["buttons"].size();
  for (byte i = 0; i < btn_cnt; i++)
  {
    JsonObject btn = root["buttons"][i];
    loadStr(btn_addr[i], "addr", btn);
    loadStr(off_str[i], "off", btn);
  }
}

bool BUTTON_Model::save()
{
  DynamicJsonDocument root(1024);

  varToDict(addr_out, "addr_out", root);
  varToDict(long_after, "long_after", root);
  varToDict(long_period, "long_period", root);
  varToDict(max_pause, "max_pause", root);
  varToDict(method_send, "method_send", root);
  varToDict(method_long, "method_long", root);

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

void BUTTON_Model::init()
{
  processed_i = 0;
  has_pressed = 0;
  time_click = 0;
  isLong = false;
  isPress = false;
  isDouble = false;
  for (int j = 0; j < btn_max_list; j++)
  {
    is_pressed[j] = -1;
  }
}

void BUTTON_Model::loop()
{
  if (wait_pause > 0)
  {
    wait_pause--;
    if (wait_pause == 0)
    {
      if (has_pressed == 0)
      {
        if (isPress or isLong)
        {
          //  Serial.print("!"); //не нужно слать
        }
        else
        {
          // Serial.print("end: ");
          print();
        }
        init();
        // Serial.println();
      }
      else
      {
        // Serial.print("start_press: ");
        isPress = true;
        print();
      }
    }
  }
  if (has_pressed == 0)
    return;

  if (is_pressed[last_key] != -1)
  {
    time_click++;
    if (time_click > long_after)
    {
      time_click -= long_period;
      long_map[processed_i - 1] = true;
      isLong = true;
      // Serial.print("long:");
      print();
    }
  }
}

menuItemAdd(BUTTON_Model)

    bool BUTTON_Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("addr_out"))
  {
    addr_out = server.arg("addr_out");
    serverGetInt(long_after, "long_after");
    serverGetInt(long_period, "long_period");
    serverGetInt(max_pause, "max_pause");
    serverGetInt(method_send, "method_send");
    serverGetInt(method_long, "method_long");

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
  varToDict(max_pause, "max_pause", root);
  varToDict(method_send, "method_send", root);
  varToDict(method_long, "method_long", root);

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

void BUTTON_Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = out;
  data["mqtt"] = addr_out;
}

void BUTTON_Model::dataIn(String addr, String val)
{
  for (byte i = 0; i < btn_cnt; i++)
  {
    if (addr == btn_addr[i])
    {
      if (val == off_str[i])
      {
        // Serial.print("up:");
        // Serial.print(is_pressed[i]!=-1?"+":"-");
        // Serial.println(i);
        if (is_pressed[i] != -1)
        {
          is_pressed[i] = -1;
          wait_pause = max_pause;
          if (has_pressed > 0)
            has_pressed--;
          if (has_pressed > 0 && isPress && last_key == i)
          {
            if (isLong)
            {
              isLong = false;
            }
            else
            {
              //Serial.print("press:");
              print();
            }
          }
        }
      }
      else
      {
        if (is_pressed[i] == -1 && processed_i < BTN_MIN_INTERVAL)
        {
          if (isPress)
          {
            processed_i--;
          }
          if (isDouble)
            return;
          // Serial.print("down:");
          // Serial.println(i);
          last_key = i;
          is_pressed[i] = processed_i;
          time_click = 0;
          wait_pause = 0;
          key_map[processed_i] = i;
          long_map[processed_i] = false;
          if (processed_i && has_pressed && !isLong)
          {
            isDouble = true;
          }
          processed_i++;
          has_pressed++;
          if (isLong)
          {
            isLong = 0;
          }
        }
      }
    }
  }
}

void BUTTON_Model_init()
{
  const String NAME_[] = BUTTON_CTRL;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++)
  {
    addModel(new BUTTON_Model(NAME_[i], i));
  }
}