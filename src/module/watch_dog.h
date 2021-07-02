#ifdef ESP32
#include <ESP32Ping.h>
#else
#include <ESP8266Ping.h>
#endif

class WATCH_DOG_Model : public BaseModule
{
public:
  WATCH_DOG_Model(String _name = "WatchDog", byte j = 0);
  boolean sensor();
  void loop();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);
  String get_name() { return url; };
  void initAddrArhive();

private:
  unsigned long prev_period;

  boolean configJson();
  boolean load();
  void init();
  boolean save();

  String baseJson = "/pages_base/watch_dog.json";

  String url = "watchdog-";
  String name;

  String addr_out = "off_btn";
  unsigned int off_time = 5;
  unsigned int stop_time = 120;
  byte log_mode = 0;
  byte task_cnt = 0;
  String task[maxLineCount];
  String task_addr[maxLineCount];
  byte task_method[maxLineCount];
  byte task_todo[maxLineCount];

  int task_params[maxLineCount];
  unsigned long task_timer_wd[maxLineCount];

  byte task_st[maxLineCount];
  unsigned long task_timer = 0;
  byte task_out = 0;

  byte start_init = 10;

  byte reset_cnt = 0;
};

WATCH_DOG_Model::WATCH_DOG_Model(String _name, byte j)
{
  name = _name;
  url += String(j);

  configJson();
  load();
  init();
}

void WATCH_DOG_Model::initAddrArhive()
{
  addAddrArhive("lclock.datetime");
}

boolean WATCH_DOG_Model::configJson()
{
  tryLoad("WATCH_DOG page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;
  setMaxListLen(JSON, maxLineCount);

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

boolean WATCH_DOG_Model::load()
{
  tryLoad("WatchDog load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_out, "addr_out", root);
  loadIntMin(off_time, "off_time", root, 1);
  loadIntMin(stop_time, "stop_time", root, off_time * 10);
  loadIntMin(log_mode, "log", root, 0);

  task_cnt = root["tasks"].size();
  for (byte i = 0; i < task_cnt; i++)
  {
    JsonObject taskEl = root["tasks"][i];
    loadStr(task[i], "name", taskEl);
    loadInt(task_method[i], "method", taskEl);
    loadInt(task_todo[i], "todo", taskEl);
    loadStr(task_addr[i], "addr", taskEl);
    loadInt(task_params[i], "param", taskEl);
  }
}

bool WATCH_DOG_Model::save()
{
  DynamicJsonDocument root(1024);

  varToDict(addr_out, "addr_out", root);
  varToDict(off_time, "off_time", root);
  varToDict(stop_time, "stop_time", root);
  varToDict(log_mode, "log", root);

  JsonArray tasks = root.createNestedArray("tasks");
  for (byte i = 0; i < task_cnt; i++)
  {
    JsonObject taskEl = tasks.createNestedObject();

    varToDict(task[i], "name", taskEl);
    varToDict(task_method[i], "method", taskEl);
    varToDict(task_todo[i], "todo", taskEl);
    varToDict(task_addr[i], "addr", taskEl);
    varToDict(task_params[i], "param", taskEl);
  }

  trySave("WatchDog save config", "/config/" + url + ".json", root);
  return true;
}

void WATCH_DOG_Model::init()
{
  // подписаться если method = addr(3)
  for (byte j = 0; j < task_cnt; j++)
  {
    task_st[j] = 3;
  }

  ModelSetLocalStart(addr_out, 255);
  ModelSetLocalStart(url + ".out", 255);
  task_out = 1;
  task_timer = millis() + stop_time * 1000;

  for (byte j = 0; j < task_cnt; j++)
  {
    if (task_method[j] == 3)
    {
      task_timer_wd[j] = millis() + task_params[j] * 1000;
      subscribe_value(task[j]);
    }
  }
}

void WATCH_DOG_Model::loop()
{
  if (start_init && task_out)
  {
    start_init--;
    if (start_init % 3)
    {
      ModelSetLocalStart(addr_out, 255);
    }
  }

  if (task_out or millis() < task_timer)
    return;
  ModelSetLocalStart(addr_out, 255);
  ModelSetLocalStart(url + ".out", 255);
  task_out = 1;
  start_init = 6;
  task_timer = millis() + stop_time * 1000;
}

boolean WATCH_DOG_Model::sensor()
{
  sensor_test(2);
  bool result_enable = true;
  bool result_on = true;
  for (byte j = 0; j < task_cnt; j++)
  {
    byte new_st;
    if (task_method[j] == 0)
    {
      new_st = wifiIsConnected ? 1 : 0;
    }
    else if (task_method[j] == 1)
    {
      new_st = wifiIsConnected && Ping.ping(StringToIp(task[j]), 2);
    }
    else if (task_method[j] == 2)
    {
      new_st = wifiIsConnected && Ping.ping(StringToChar(task[j]), 2);
    }
    else if (task_method[j] == 3)
    {
      new_st = task_timer_wd[j] > millis();
    }
    else if (task_method[j] == 4)
    {
      new_st = mqtt_connect;
    }

    if (task_todo[j] == 0)
    { // обычное отслеживание
      result_on = result_on & new_st;
    }
    else if (task_todo[j] == 1)
    { // только для индикации
    }
    else if (task_todo[j] == 2)
    { // отмена отслеживания если false
      result_enable = result_enable & new_st;
    }
    else if (task_todo[j] == 3)
    { // отмена отслеживания если true
      result_enable = result_enable & !new_st;
    }

    if (task_st[j] != new_st)
    {
      task_st[j] = new_st;
      if (task_addr[j] != "")
        ModelSetLocalStart(task_addr[j], new_st ? 255 : 0);
      ModelSetLocalStart(url + ".st_" + String(j), new_st ? 255 : 0);
    }

    //Дополнительная задержка если нужна при появлении сбоя
    if (task_method[j] != 3 && task_params[j] != 0)
    {
      if (new_st)
      {
        task_timer_wd[j] = millis() + task_params[j] * 1000;
      }
      else
      {
        new_st = task_timer_wd[j] > millis();
      }
    }
  }
  if (!result_enable)
  {
    // сброс таймера ожидания
    task_timer = millis() + off_time * 1000;
    return false;
  }

  if (task_out && !result_on && millis() > task_timer)
  {
    ModelSetLocalStart(addr_out, 0);
    ModelSetLocalStart(url + ".out", 0);
    task_out = 0;
    reset_cnt++;
    task_timer = millis() + off_time * 1000;

    String st = "";
    for (byte j = 0; j < task_cnt; j++)
    {
      st += (String)task_st[j];
    }
    to_debug(3, "WD reset:", st);

    if (log_mode == 1)
    {
      add_log((String)millis(), "reset", st);
    }
    else if (log_mode == 2)
    {
      add_log(getAddrArhive("lclock.datetime"), "reset", st);
    }
  }
}

menuItemAdd(WATCH_DOG_Model)

    bool WATCH_DOG_Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(2048);

  if (server.hasArg("id"))
  {
    serverGetStr(addr_out, "addr_out");
    serverGetIntMin(off_time, "off_time", 2);
    serverGetIntMin(stop_time, "stop_time", off_time * 10);
    serverGetIntMin(log_mode, "log", 0);

    serverGetArrStr(task, "task", "task[]", task_cnt);
    byte serverGetArrInt(task_method, "task_method", "task_method[]", task_cnt_t);
    serverGetArrInt(task_todo, "task_todo", "task_todo[]", task_cnt_t);
    serverGetArrStr(task_addr, "task_addr", "task_addr[]", task_cnt_t);
    serverGetArrInt(task_params, "task_params", "task_params[]", task_cnt_t);
  }

  if (server.hasArg("id"))
  {
    if (!save())
    {
      init();
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else
    {
      root["msg"] = "Data updated.";
    }
  }

  varToDict(url, "id", root);
  varToDict(addr_out, "addr_out", root);
  varToDict(off_time, "off_time", root);
  varToDict(stop_time, "stop_time", root);
  varToDict(log_mode, "log", root);

  varToDictArr(task, "task", task_cnt, root);
  varToDictArr(task_method, "task_method", task_cnt, root);
  varToDictArr(task_todo, "task_todo", task_cnt, root);
  varToDictArr(task_addr, "task_addr", task_cnt, root);
  varToDictArr(task_params, "task_params", task_cnt, root);

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void WATCH_DOG_Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".out";
    data["type"] = "in.didgi";
    data["val"] = task_out ? 255 : 0;
    data["mqtt"] = "l" + addr_out;
  }

  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".cnt";
    data["type"] = "in.analog";
    data["val"] = reset_cnt;
  }

  for (byte j = 0; j < task_cnt; j++)
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".st_" + String(j);
    data["type"] = "in.didgi";
    data["val"] = task_st[j] ? 255 : 0;
    data["mqtt"] = "l" + task_addr[j];
  }
}

void WATCH_DOG_Model::dataIn(String addr, String val)
{
  for (byte j = 0; j < task_cnt; j++)
  {
    if (task_method[j] == 3 && addr == task[j])
    {
      task_timer_wd[j] = millis() + task_params[j] * 1000;
    }
  }
}

void WATCH_DOG_Model_init()
{
  const String NAME_[] = WATCH_DOG;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++)
  {
    addModel(new WATCH_DOG_Model(NAME_[i], i));
  }
}