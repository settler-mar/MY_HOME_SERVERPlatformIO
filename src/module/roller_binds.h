// https://www.mikrocontroller.net/attachment/378394/Problems_with_external_Interrupts.pdf
struct ROLLER_BLINDS_STRUCT
{
  uint8_t counter_pin;
  byte counter_type;
  uint8_t end_pin;
  byte end_type;
  String name;
};

#define ROLLER_BLINDS_INTERRUPT_CB(i)                                                                              \
  void ISR_PREFIX ROLLER_BLINDS_MODULE::_interrupt_counter##i() { roller_blinds_models[i]->interrupt_counter(); }; \
  void ISR_PREFIX ROLLER_BLINDS_MODULE::_interrupt_end##i() { roller_blinds_models[i]->interrupt_end(); };

#define ROLLER_BLINDS_INTERRUPT_SETUP(i)                                                                  \
  case i:                                                                                                 \
    if (data.counter_type)                                                                                \
    {                                                                                                     \
      attachInterrupt(digitalPinToInterrupt(data.counter_pin), _interrupt_counter##i, data.counter_type); \
    }                                                                                                     \
    if (data.end_type)                                                                                    \
    {                                                                                                     \
      attachInterrupt(digitalPinToInterrupt(data.end_pin), _interrupt_end##i, data.end_type);             \
    }                                                                                                     \
    break;

class ROLLER_BLINDS_MODULE : public BaseModule
{
public:
  ROLLER_BLINDS_MODULE(ROLLER_BLINDS_STRUCT, byte);
  void loop();
  void loopFast();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);

  static void _interrupt_counter0();
  void static _interrupt_end0();
#if ROLLER_BLINDS_COUNT > 1
  static void _interrupt_counter1();
  void static _interrupt_end1();
#endif
#if ROLLER_BLINDS_COUNT > 2
  static void _interrupt_counter2();
  void static _interrupt_end2();
#endif

  void interrupt_counter();
  void interrupt_end();
  String get_name() { return url; };

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save();
  void stop();
  void move(boolean);
  void setPos(byte pos, bool from_local = false);

  String baseJson = "/pages_base/roller_binds.json";
  String url = "roller_binds";
  String name;

  uint8_t counter_pin;
  byte counter_type;
  byte counter_cnt = 0;
  uint8_t end_pin;
  byte end_type;
  byte end_cnt = 0;
  uint8_t moto_dir;
  uint8_t moto_on;

  byte moto_dir_invert = 0;
  byte moto_on_invert = 0;

  volatile long count = 0; // текущая позиция
  byte pos = 0;
  volatile long end_pos = 0; // ожидаемая позиция
  volatile long max_pos = 0; // максимальная позиция
  volatile byte dir = true;  // направление

  volatile boolean has_move = false; // было перемещение
  volatile boolean on_test = false;  //режим калибровки
  volatile boolean is_move = false;  //идет движение
  bool nead_stop = true;             // ожидает остановки

  String addr_up = "lgpio-20.6";
  String addr_down = "lgpio-20.7";
  String addr_pos = "lroller.pr";

  /*    byte color = 0;
    String value = "0000";
    byte dot = 0;

    String addr_val = "m/ROLLER_BLINDS_MODULE/val";
    String addr_color = "m/ROLLER_BLINDS_MODULE/color";
    */
};

ROLLER_BLINDS_MODULE::ROLLER_BLINDS_MODULE(ROLLER_BLINDS_STRUCT data, byte index)
{
  name = data.name;
  url = "roller-binds-" + PrintBytes(index);

  counter_pin = data.counter_pin;
  counter_type = data.counter_type;
  end_pin = data.end_pin;
  end_type = data.end_type;

  //moto_dir = data.moto_dir;
  //moto_on = data.moto_on;

  //pinMode (data.moto_dir, OUTPUT);
  //pinMode (data.moto_on, OUTPUT);
  pinMode(data.counter_pin, INPUT);
  pinMode(data.end_pin, INPUT);

  switch (index)
  {
    ROLLER_BLINDS_INTERRUPT_SETUP(0)
#if ROLLER_BLINDS_COUNT > 1
    ROLLER_BLINDS_INTERRUPT_SETUP(1)
#endif
#if ROLLER_BLINDS_COUNT > 2
    ROLLER_BLINDS_INTERRUPT_SETUP(2)
#endif
  }

  configJson();
  load();
  init();
}

void ROLLER_BLINDS_MODULE::stop()
{
  pub_value(addr_up, 0);
  pub_value(addr_down, 0);
  is_move = false;
}

void ROLLER_BLINDS_MODULE::interrupt_counter()
{
  if (!is_move)
    return;

  has_move = true;
  if (dir)
  {
    count++;
    if (count >= end_pos)
    {
      //Serial.println("at pos. dir down");
      //stop();
      nead_stop = true;
    }
  }
  else
  {
    count--;
    if (on_test)
    {
      if (count < 0)
      {
        max_pos -= count;
        count = 0;
      }
      return;
    }
    if (count <= end_pos)
    {
      //Serial.println("at pos. dir up");
      //stop();
      nead_stop = true;
    }
  }
}

void ROLLER_BLINDS_MODULE::interrupt_end()
{
  //Serial.println("interrupt_end");
  if (on_test)
  {
    max_pos -= count;
  }
  count = 0;
  nead_stop = true;
  //stop();
}

void ROLLER_BLINDS_MODULE::move(boolean dir_)
{
  is_move = true;
  dir = dir_;
  pub_value(addr_up, dir ? 255 : 0);
  pub_value(addr_down, dir ? 0 : 255);
  //digitalWrite(moto_dir, dir^moto_on_invert);
  //digitalWrite(moto_on, !moto_on_invert);
}

boolean ROLLER_BLINDS_MODULE::configJson()
{
  tryLoad("ROLLER BLINDS page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;
  setParamToInput(JSON, "max_pos", "update", url + ".mp");

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

boolean ROLLER_BLINDS_MODULE::load()
{
  tryLoad("ROLLER_BLINDS load config", "/config/" + url + ".json", root, 1024);

  //loadStr(mqtt,"max_pos",root);
  loadInt(max_pos, "max_pos", root);
  loadInt(pos, "pos", root);
  loadStr(addr_up, "addr_up", root);
  loadStr(addr_down, "addr_down", root);
  loadStr(addr_pos, "addr_pos", root);
  end_pos = max_pos * pos / 255;
  count = end_pos;
}

bool ROLLER_BLINDS_MODULE::save()
{
  DynamicJsonDocument root(2048);

  varToDict(max_pos, "max_pos", root);
  varToDict(pos, "pos", root);
  varToDict(addr_up, "addr_up", root);
  varToDict(addr_down, "addr_down", root);
  varToDict(addr_pos, "addr_pos", root);
  //varToDict(mqtt,"mqtt",root);
  //varToDict(interval,"interval",root);

  trySave("ROLLER_BLINDS save config", "/config/" + url + ".json", root);
  return true;
}

void ROLLER_BLINDS_MODULE::init()
{
}

void ROLLER_BLINDS_MODULE::loopFast()
{
  if (!counter_type)
  {
    byte d = digitalRead(counter_pin);
    if (!d)
    {
      counter_cnt = 0;
    }
    else
    {
#ifdef UN_drebizg
      if (counter_cnt < UN_drebizg)
      {
        counter_cnt++;
        if (counter_cnt == UN_drebizg)
        {
          interrupt_counter();
        }
      }
#else
      if (counter_cnt == 0)
      {
        counter_cnt = 1;
        interrupt_counter();
      }
#endif
    }
  }
  if (!end_type)
  {
    byte d = digitalRead(end_pin);
    if (!d)
    {
      end_cnt = 0;
    }
    else
    {
#ifdef UN_drebizg
      if (end_cnt < UN_drebizg)
      {
        end_cnt++;
        if (end_cnt == UN_drebizg)
        {
          interrupt_end();
        }
      }
#else
      if (end_cnt == 0)
      {
        end_cnt = 1;
        interrupt_end();
      }
#endif
    }
  }
  if (nead_stop)
  {
    nead_stop = false;
    stop();
  }
}

void ROLLER_BLINDS_MODULE::loop()
{
  if (has_move)
  {
    //Serial.println(count);
    if (on_test)
    {
      ModelSendSocket(url + ".mp", String(max_pos));
    }
    has_move = false;
  }
  if (!is_move && on_test)
  {
    on_test = false;
    //Serial.println("END COLEBRATION");
    save();
  }
}

menuItemAdd(ROLLER_BLINDS_MODULE)

    bool ROLLER_BLINDS_MODULE::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("max_pos"))
  {
    //mqtt = server.arg("mqtt");
    serverGetInt(max_pos, "max_pos");
    serverGetInt(pos, "pos");
    serverGetStr(addr_up, "addr_up");
    serverGetStr(addr_down, "addr_down");
    serverGetStr(addr_pos, "addr_pos");
  }

  if (server.hasArg("calibration") && server.arg("calibration") == "1")
  {
    move(false);
    on_test = true;
    end_pos = max_pos;
    to_debug(2, "Start roller calibration");
  }

  //root["pos"] = count;
  varToDict(addr_up, "addr_up", root);
  varToDict(pos, "pos", root);
  varToDict(addr_down, "addr_down", root);
  varToDict(max_pos, "max_pos", root);
  varToDict(addr_pos, "addr_pos", root);
  root["calibration"] = 0;
  //root["interval"]=interval;

  if (server.hasArg("max_pos"))
  {
    if (!save())
    {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else
    {
      root["msg"] = "Data updated.";
      setPos(pos);
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void ROLLER_BLINDS_MODULE::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url + ".pos";
  data["type"] = "out.analog";
  data["val"] = pos;
  data["mqtt"] = addr_pos;
  data["min"] = 0;
  data["max"] = 255;
}

void ROLLER_BLINDS_MODULE::dataIn(String addr, String val)
{
  if (addr == addr_pos or addr == "l" + url + ".pos")
  {
    setPos(StringToInt(val), addr != addr_pos);
  }
}

void ROLLER_BLINDS_MODULE::setPos(byte pos_, bool from_local)
{
  // Serial.print("New pos: ");
  // Serial.println(pos_);
  pos = pos_;
  long new_pos = max_pos * pos / 255;
  /*Serial.print(max_pos);
  Serial.print("*");
  Serial.print(pos);
  Serial.print("/255 = ");
  Serial.println(new_pos);
  Serial.print("end_pos = ");
  Serial.println(end_pos);
  Serial.print("count = ");
  Serial.println(count);*/
  if (end_pos == new_pos or count == new_pos)
  {
    return;
  }
  save();
  end_pos = new_pos;
  move(end_pos > count);
  if (not from_local)
  {
    ModelSetLocalStart(url + ".pos", pos);
  }
}

ROLLER_BLINDS_MODULE *roller_blinds_models[ROLLER_BLINDS_COUNT];

ROLLER_BLINDS_INTERRUPT_CB(0)
#if ROLLER_BLINDS_COUNT > 1
ROLLER_BLINDS_INTERRUPT_CB(1)
#endif
#if ROLLER_BLINDS_COUNT > 2
ROLLER_BLINDS_INTERRUPT_CB(2)
#endif

void ROLLER_BLINDS_init()
{
  //{3,RISING,4,RISING,"roller blinds"}
  ROLLER_BLINDS_STRUCT data[] = ROLLER_BLINDS;

  int cnt = COUNT(data);
  for (int i = 0; i < cnt; i++)
  {
    roller_blinds_models[i] = new ROLLER_BLINDS_MODULE(data[i], i);

    addModel(roller_blinds_models[i]);
  }
}
