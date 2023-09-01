// модуль на основании прерываний выполняет подсчет импульсов на входе
// После потсчесчета импульсов конвертирует их в значение величины
// Раз в заданный период происходит сохранение в пямяти значения величины
#include "FunctionalInterrupt.h"

class CounterModule : public BaseModule
{
public:
  CounterModule(uint8_t pin, String name_ = "counter", int mode = FALLING);

  void loop();
  bool sensor();
  bool config_http(String url);
  void val(JsonDocument &root);

private:
  bool load();
  bool save();
  bool configJson();
  void init();
  void inc_count();

  byte is_loading = 2;

  int interval = 3;
  float division = 1;
  String addr_counter = "";
  String addr_reacalc = "";
  float reacalc = 0;

  unsigned int min_delta = 0;
  unsigned int max_delta = 1000;
  unsigned int min_delta_to_save = 1000;
  unsigned int min_time_to_save = 10;

  unsigned long _count = 0;
  unsigned long _count_last = 0;

  unsigned long last_time = 0;
  unsigned last_save_counter = 0;

  unsigned long last_send = 0;
};

CounterModule::CounterModule(uint8_t pin, String name_, int mode)
{
  name = name_;
  url = "counter-" + String(pin);

  addr_counter = "m/" + url + "/counter";
  addr_reacalc = "m/" + url + "/reacalc";

  pinMode(pin, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(pin), std::bind(&CounterModule::inc_count, this), mode);

  FileFS.mkdir("/values");
  init();
  configJson();

  load();
  to_debug(2, "Counter init", name_);
}

bool CounterModule::configJson()
{
  tryLoad("COUNTER page", "/pages_base/blank.json", JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "hidden";
    data["title"] = "";
    data["name"] = "url";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Count"; // зназвание счетчика
    data["name"] = "count";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "reculc"; // зназвание счетчика
    data["name"] = "reacalc";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "reculc_set"; // зназвание счетчика
    data["name"] = "reculc_set";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "send interval"; // через сколько секунд отправлять данные
    data["name"] = "interval";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "division"; // для пересчета величины
    data["name"] = "division";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "min_delta"; // минимальное значение импульсов которое будет учитываться
    data["name"] = "min_delta";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "max_delta"; // максимальное значение импульсов которое будет учитываться
    data["name"] = "max_delta";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_in";
    data["title"] = "addr_counter"; // адрес для отправки количества импульсов
    data["name"] = "addr_counter";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_in";
    data["title"] = "addr_reacalc"; // адрес для отправки пересчитанного значения
    data["name"] = "addr_reacalc";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "min_delta_to_save"; // минимальное значение импульсов для сохранения
    data["name"] = "min_delta_to_save";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "min_time_to_save"; // минимальное время для сохранения
    data["name"] = "min_time_to_save";
  }

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

void CounterModule::init()
{
  File configFile = FileFS.open("/values/" + url + ".txt", "r");
  if (!configFile)
  {
    to_debug(3, name, "Failed to open value file for reding");
  }
  else
  {
    reacalc = configFile.readStringUntil('\n').toFloat();
    configFile.close();
  }
}

void CounterModule::inc_count()
{
  _count++;
}

bool CounterModule::save()
{
  DynamicJsonDocument root(1024);

  root["interval"] = interval;
  root["division"] = division;
  root["min_delta"] = min_delta;
  root["max_delta"] = max_delta;
  root["min_delta_to_save"] = min_delta_to_save;
  root["min_time_to_save"] = min_time_to_save;
  root["addr_counter"] = addr_counter;
  root["addr_reacalc"] = addr_reacalc;

  trySave("Counter save config", "/config/" + url + ".json", root);
  return true;
}

bool CounterModule::load()
{
  tryLoad("Counter load config", "/config/" + url + ".json", root, 1024);

  loadInt(interval, "interval", root);
  loadFloat(division, "division", root);
  loadInt(min_delta, "min_delta", root);
  loadInt(max_delta, "max_delta", root);
  loadInt(min_delta_to_save, "min_delta_to_save", root);
  loadInt(min_time_to_save, "min_time_to_save", root);
  loadStr(addr_counter, "addr_counter", root);
  loadStr(addr_reacalc, "addr_reacalc", root);

  if (interval < MIN_INTERVAL)
    interval = MIN_INTERVAL;
  if (division == 0)
    division = 1;

  return true;
}

void CounterModule::loop()
{
  if (is_loading > 0)
  {
    is_loading--;
    if (is_loading == 0)
    {
      pub_value(addr_reacalc, String(reacalc));
      pub_value(addr_counter, String(_count));

      ModelSetLocalStart(url + ".counter", String(_count));
      ModelSetLocalStart(url + ".reacalc", String(reacalc));
    }
  }
}

bool CounterModule::sensor()
{

  if (last_send > millis())
    return false;

  if (
      ((last_time > 0) && (last_time + min_time_to_save * 1000 < millis())) ||
      (_count > last_save_counter + min_delta_to_save))
  {
    last_time = 0;
    last_save_counter = _count;

    File configFile = FileFS.open("/values/" + url + ".txt", "w");
    if (!configFile)
    {
      to_debug(3, name, "Failed to open value file for write");
    }
    else
    {
      configFile.println(reacalc);
      configFile.close();
    }
  }

  if (_count_last == _count)
    return false;
  unsigned long cnt_delta = _count - _count_last;
  _count_last = _count;

  if (cnt_delta < min_delta)
    return false;
  if (cnt_delta > max_delta)
    return false;
  last_time = millis();

  reacalc += cnt_delta / division;

  last_send = millis() + interval * 1000;

  pub_value(addr_reacalc, String(reacalc));
  pub_value(addr_counter, String(_count));

  ModelSetLocalStart(url + ".counter", String(_count));
  ModelSetLocalStart(url + ".reacalc", String(reacalc));

  return true;
}

bool CounterModule::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(2048);

  if (server.hasArg("interval"))
  {
    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = MIN_INTERVAL;

    division = StringToFloat(server.arg("division"));
    min_delta = StringToInt(server.arg("min_delta"));
    max_delta = StringToInt(server.arg("max_delta"));
    min_delta_to_save = StringToInt(server.arg("min_delta_to_save"));
    min_time_to_save = StringToInt(server.arg("min_time_to_save"));
    addr_counter = server.arg("addr_counter");
    addr_reacalc = server.arg("addr_reacalc");

    if (server.arg("reculc_set").length() > 0)
    {
      last_time = millis();
      reacalc = StringToFloat(server.arg("reculc_set"));
    }
  }

  root["title"] = name;
  root["url"] = "/" + url;
  root["interval"] = interval;
  root["division"] = division;
  root["min_delta"] = min_delta;
  root["max_delta"] = max_delta;
  root["min_delta_to_save"] = min_delta_to_save;
  root["min_time_to_save"] = min_time_to_save;
  root["addr_counter"] = addr_counter;
  root["addr_reacalc"] = addr_reacalc;
  root["count"] = _count;
  root["reacalc"] = reacalc;

  if (server.hasArg("interval"))
  {
    if (!save())
    {
      root["err"] = "Data updated error.";
    }
    else
    {
      root["msg"] = "Data updated.";
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void CounterModule::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;

  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".counter";
    data["type"] = "in.analog";
    data["val"] = _count;
    data["mqtt"] = addr_counter;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".reacalc";
    data["type"] = "in.analog";
    data["val"] = reacalc;
    data["mqtt"] = addr_reacalc;
  }
}

void CounterModel_init()
{
  const uint8_t counter_pins[] = COUNTER_PINS;
#ifdef COUNTER_NAME
  const String counter_name[] = COUNTER_NAME;
#endif
#ifdef COUNTER_MODE
  const int counter_mode[] = COUNTER_MODE;
#endif

  for (uint8_t i = 0; i < COUNT(counter_pins); i++)
  {
#ifdef COUNTER_NAME
#ifdef COUNTER_MODE
    addModel(new CounterModule(counter_pins[i], counter_name[i], counter_mode[i]));
#else
    addModel(new CounterModule(counter_pins[i], counter_name[i]));
#endif
#else
#ifdef COUNTER_MODE
    addModel(new CounterModule(counter_pins[i], "counter", counter_mode[i]));
#else
    addModel(new CounterModule(counter_pins[i]));
#endif
#endif
  }
}