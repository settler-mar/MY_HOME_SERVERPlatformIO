
/**
 * watch_dog module.  Software/hardware watchdog.
 *
 * Dependencies: ESP32
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#ifdef ESP32
#include <ESP32Ping.h>
#else
#include <ESP8266Ping.h>
#endif

class WATCH_DOG_Model : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    for (byte j = 0; j < task_cnt; j++)
      if (task_method[j] == 3)
        out.add(task[j]);
  }
#endif
  WATCH_DOG_Model(String _name = "WatchDog", byte j = 0);
  boolean sensor();
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);
  void initAddrArhive();

private:
  unsigned long prev_period = 0;

  boolean configJson();
  boolean load();
  void init();
  boolean save();

  String baseJson = "/pages_base/watch_dog.json";

  SignalAddress addr_out;
  unsigned int off_time = 5;
  unsigned int stop_time = 120;
  byte log_mode = 0;
  byte task_cnt = 0;
  SignalAddress task[maxLineCount];
  String host[maxLineCount];
  SignalAddress task_addr[maxLineCount];
  byte task_method[maxLineCount] = {};
  byte task_todo[maxLineCount];

  int task_params[maxLineCount];
  unsigned long task_timer_wd[maxLineCount];

  byte task_st[maxLineCount];
  unsigned long task_timer = 0;
  byte task_out = 0;

  byte start_init = 10;

  byte reset_cnt = 0;
};

WATCH_DOG_Model::WATCH_DOG_Model(String _name, byte j) {
  name = _name;
  url = "watchdog-" + String(j);

  configJson();
  load();
  init();
}

void WATCH_DOG_Model::initAddrArhive() {
  addAddrArhive("lclock.datetime");
}

boolean WATCH_DOG_Model::configJson() {
  tryLoad("WATCH_DOG page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;
  setMaxListLen(JSON, maxLineCount);

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

boolean WATCH_DOG_Model::load() {
  tryLoad("WatchDog load config", "/config/" + url + ".json", root, 2048);

  loadStr(addr_out, "addr_out", root);
  if (addr_out == "off_btn" || addr_out == "loff_btn") addr_out.clear();
  loadIntMin(off_time, "off_time", root, 1);
  loadIntMin(stop_time, "stop_time", root, off_time * 10);
  loadIntMin(log_mode, "log", root, 0);

  if (root["tasks"].size() > maxLineCount) return false;
  task_cnt = root["tasks"].size();
  for (byte i = 0; i < task_cnt; i++) {
    JsonObject taskEl = root["tasks"][i];
    loadInt(task_method[i], "method", taskEl);
    if (task_method[i] == 3) {
      const char *key = taskEl.containsKey("source_addr") ? "source_addr" : "name";
      loadStr(task[i], key, taskEl);
    } else {
      loadStr(host[i], "name", taskEl);
    }
    loadInt(task_todo[i], "todo", taskEl);
    loadStr(task_addr[i], "addr", taskEl);
    loadInt(task_params[i], "param", taskEl);
  }
  return true;
}

bool WATCH_DOG_Model::save() {
  DynamicJsonDocument root(2048);

  varToDict(addr_out, "addr_out", root);
  varToDict(off_time, "off_time", root);
  varToDict(stop_time, "stop_time", root);
  varToDict(log_mode, "log", root);

  JsonArray tasks = root.createNestedArray("tasks");
  for (byte i = 0; i < task_cnt; i++) {
    JsonObject taskEl = tasks.createNestedObject();

    if (task_method[i] == 3)
      taskEl["source_addr"] = task[i];
    else
      taskEl["name"] = host[i];
    varToDict(task_method[i], "method", taskEl);
    varToDict(task_todo[i], "todo", taskEl);
    varToDict(task_addr[i], "addr", taskEl);
    varToDict(task_params[i], "param", taskEl);
  }

  trySave("WatchDog save config", "/config/" + url + ".json", root);
  return true;
}

void WATCH_DOG_Model::init() {
  // подписаться если method = addr(3)
  for (byte j = 0; j < task_cnt; j++) {
    task_st[j] = 3;
  }

  if (!addr_out.empty()) ModelSetLocalStart(addr_out, 255);
  ModelSetLocalStart(url + ".out", 255);
  ModelSetLocalStart(url + ".cnt", reset_cnt);
  task_out = 1;
  task_timer = millis() + stop_time * 1000;
  mqttRequestTopics();

  for (byte j = 0; j < task_cnt; j++) {
    if (task_method[j] == 3) {
      task_timer_wd[j] = millis() + task_params[j] * 1000;
    }
  }
}

void WATCH_DOG_Model::loop() {
  if (start_init && task_out) {
    start_init--;
    if (start_init % 3) {
      if (!addr_out.empty()) ModelSetLocalStart(addr_out, 255);
    }
  }

  if (task_out or millis() < task_timer)
    return;
  if (!addr_out.empty()) ModelSetLocalStart(addr_out, 255);
  ModelSetLocalStart(url + ".out", 255);
  task_out = 1;
  start_init = 6;
  task_timer = millis() + stop_time * 1000;
}

boolean WATCH_DOG_Model::sensor() {
  sensor_test(2);
  bool result_enable = true;
  bool result_on = true;
  for (byte j = 0; j < task_cnt; j++) {
    byte new_st = 0;
    if (task_method[j] == 0) {
      new_st = wifiIsConnected ? 1 : 0;
    } elif(task_method[j] == 1) {
      new_st = wifiIsConnected && Ping.ping(StringToIp(host[j]), 2);
    } elif(task_method[j] == 2) {
      new_st = wifiIsConnected && Ping.ping(StringToChar(host[j]), 2);
    } elif(task_method[j] == 3) {
      new_st = task_timer_wd[j] > millis();
    } elif(task_method[j] == 4) {
#ifdef MQTT_CLIENT
      new_st = mqtt_connect;
#endif
    }

    if (task_todo[j] == 0) { // обычное отслеживание
      result_on = result_on & new_st;
    } elif(task_todo[j] == 1) { // только для индикации
    } elif(task_todo[j] == 2) { // отмена отслеживания если false
      result_enable = result_enable & new_st;
    } elif(task_todo[j] == 3) { // отмена отслеживания если true
      result_enable = result_enable & !new_st;
    }

    if (task_st[j] != new_st) {
      task_st[j] = new_st;
      if (task_addr[j] != "")
        ModelSetLocalStart(task_addr[j], new_st ? 255 : 0);
      ModelSetLocalStart(url + ".st_" + String(j), new_st ? 255 : 0);
    }

    //Дополнительная задержка если нужна при появлении сбоя
    if (task_method[j] != 3 && task_params[j] != 0) {
      if (new_st) {
        task_timer_wd[j] = millis() + task_params[j] * 1000;
      }
      else {
        new_st = task_timer_wd[j] > millis();
      }
    }
  }if (!result_enable) {
     // сброс таймера ожидания
    task_timer = millis() + off_time * 1000;
    return false;
  }

  if (task_out && !result_on && millis() > task_timer) {
    if (!addr_out.empty()) ModelSetLocalStart(addr_out, 0);
    ModelSetLocalStart(url + ".out", 0);
    task_out = 0;
    reset_cnt++;
    ModelSetLocalStart(url + ".cnt", reset_cnt);
    task_timer = millis() + off_time * 1000;

    String st = "";
    for (byte j = 0; j < task_cnt; j++) {
      st += (String)task_st[j];
    }  to_debug(3, "WD reset:", st);

    if (log_mode == 1) {
      add_log((String)millis(), "reset", st);
    } elif(log_mode == 2) {
      add_log(getAddrArhive("lclock.datetime"), "reset", st);
    }
  }
  return true;
}

bool WATCH_DOG_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(2048);

  if (server.hasArg("id")) {
    const char *keys[] = {"task", "task_method", "task_todo", "task_addr", "task_params"};
    byte counts[5] = {};
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      if (key.endsWith("[]")) key.remove(key.length() - 2);
      for (byte j = 0; j < 5; j++) {
        if (key != keys[j]) continue;
        if (++counts[j] > maxLineCount) {
          server.send(400, "application/json", "{\"err\":\"Too many tasks.\"}");
          return true;
        }
      }
    }
    for (byte j = 1; j < 5; j++) {
      if (counts[j] != counts[0] || server.args() > 255) {
        server.send(400, "application/json", "{\"err\":\"Invalid task list.\"}");
        return true;
      }
    }

    serverGetStr(addr_out, "addr_out");
    serverGetIntMin(off_time, "off_time", 2);
    serverGetIntMin(stop_time, "stop_time", off_time * 10);
    serverGetIntMin(log_mode, "log", 0);

    serverGetArrStr(host, "task", "task[]", task_cnt);
    byte serverGetArrInt(task_method, "task_method", "task_method[]", task_cnt_t);
    serverGetArrInt(task_todo, "task_todo", "task_todo[]", task_cnt_t);
    serverGetArrStr(task_addr, "task_addr", "task_addr[]", task_cnt_t);
    serverGetArrInt(task_params, "task_params", "task_params[]", task_cnt_t);
    for (byte j = 0; j < task_cnt; ++j) {
      if (task_method[j] == 3) {
        task[j] = host[j];
        host[j] = "";
      } else {
        task[j] = "";
      }
    }
  }

  if (server.hasArg("id")) {
    mqttRequestTopics();
    if (!save()) {
      init();
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      root["msg"] = "Data updated.";
    }
  }

  varToDict(url, "id", root);
  varToDict(addr_out, "addr_out", root);
  varToDict(off_time, "off_time", root);
  varToDict(stop_time, "stop_time", root);
  varToDict(log_mode, "log", root);

  JsonArray tasks = root.createNestedArray("task");
  for (byte j = 0; j < task_cnt; ++j) {
    if (task_method[j] == 3) tasks.add(task[j]);
    else tasks.add(host[j]);
  }
  varToDictArr(task_method, "task_method", task_cnt, root);
  varToDictArr(task_todo, "task_todo", task_cnt, root);
  varToDictArr(task_addr, "task_addr", task_cnt, root);
  varToDictArr(task_params, "task_params", task_cnt, root);

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void WATCH_DOG_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".out";
    data["type"] = "in.didgi";
    data["val"] = task_out ? 255 : 0;
    if (!addr_out.empty()) data["mqtt"] = addr_out.route() == SignalAddress::Route::Local ? addr_out.text() : "l" + addr_out;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".cnt";
    data["type"] = "in.analog";
    data["val"] = reset_cnt;
  }

  for (byte j = 0; j < task_cnt; j++) {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".st_" + String(j);
    data["type"] = "in.didgi";
    data["val"] = task_st[j] ? 255 : 0;
    if (!task_addr[j].empty()) data["mqtt"] = task_addr[j].route() == SignalAddress::Route::Local ? task_addr[j].text() : "l" + task_addr[j];
  }
}

void WATCH_DOG_Model::dataIn(const String &addr, const String &val) {
  for (byte j = 0; j < task_cnt; j++) {
    if (task_method[j] == 3 && task[j].matches(addr)) {
      task_timer_wd[j] = millis() + task_params[j] * 1000;
    }
  }
}

void WATCH_DOG_Model_init() {
  const String NAME_[] = WATCH_DOG;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new WATCH_DOG_Model(NAME_[i], i));
  }
}
