
/**
 * time module.  NTP-synced wall-clock time.
 *
 * Parameters:
 *   TIME_C_ADDR                  — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <WiFiUdp.h>
#include <NTPClient.h>

#if (TIME_C > 0)
#include "uRTCLib.h"
#endif

class TIME_Module : public BaseModule {
public:
  TIME_Module();
  void loop();
  void loopSecond();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &) override;
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    out.add(set_addr);
  }
#endif

private:
  enum OutputIndex { TimeOut, TimeShortOut, DateOut, DateTimeOut, TimestampOut, TempOut, OutputCount };
  struct Output {
    const char *key;
    const char *local;
    SignalAddress TIME_Module::*address;
    const char *legacy;
  };
  static const Output outputs[OutputCount];
  void writeOutputs(JsonDocument &root, bool local);
  void writeSettings(JsonDocument &root, const SignalAddress &addr, byte summer, byte timeZone,
                     const String &serverName, unsigned long interval);
  JsonObject addOutput(JsonArray array, OutputIndex index);
  bool recovered = false;
  bool migrationPending = false;
  void configJson();
  void load();
  void init();
  boolean save(JsonDocument &root);
  void parseDateTime(String);
  unsigned int parseTime(String, unsigned int);
  unsigned int parseDate(String, unsigned int);
  unsigned int TimeToTs(byte, byte, byte);
  unsigned int DateToTs(byte, byte, int);

  boolean neadUpdateRTC = true;
  //void printRTC();

  byte summer_time = 1;
  byte zone = 2 * 60;

  SignalAddress time_addr;
  SignalAddress time_short_addr;
  SignalAddress date_addr;
  SignalAddress datetime_addr;
  SignalAddress timestamp_addr;
  SignalAddress set_addr;
  SignalAddress temp_addr;
  String server_url = "pool.ntp.org";

  String old_time_short = "";
  String old_date = "";

  WiFiUDP ntpUDP;
  NTPClient timeClient = NTPClient(ntpUDP);

  unsigned long updateInterval = 60000;
  byte upd, upd_last = 0;

  boolean first_init = true;
  byte errUpd = 0;

#if (TIME_C > 0)
  byte upd_t = 0;
  uRTCLib rtc;
  void updateRTC();
#endif
};

const TIME_Module::Output TIME_Module::outputs[OutputCount] = {
  {"time_addr", "lclock.time", &TIME_Module::time_addr, "m/clock/time"},
  {"time_short_addr", "lclock.time_sh", &TIME_Module::time_short_addr, "m/clock/time_short"},
  {"date_addr", "lclock.date", &TIME_Module::date_addr, "m/clock/date"},
  {"datetime_addr", "lclock.datetime", &TIME_Module::datetime_addr, "m/clock/datetime"},
  {"timestamp_addr", "lclock.timestamp", &TIME_Module::timestamp_addr, "m/clock/timestamp"},
  {"temp_addr", "lclock.temp", &TIME_Module::temp_addr, "m/clock/temp"},
};

TIME_Module::TIME_Module() {
  url = "clock";
  name = "clock";

  configJson();
  load();
  init();
}

#if (TIME_C > 0)
void TIME_Module::updateRTC() {
  to_debug(3, "set RTC");
  timeClient.fixedTime(false);
  timeClient.getFormattedDate();
  //printRTC();
  rtc.set(timeClient.getSeconds(), timeClient.getMinutes(), timeClient.getHours(), timeClient.Wday + 1, timeClient.date, timeClient.month, timeClient.year - 2000);
}
#endif

void TIME_Module::configJson() {
  File configFile = FileFS.open("/pages_base/time.json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(3070);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

#if (TIME_C < 2)
  JsonArray root = JSON["data"];
  removeItemByName(root, "temp_val");
  removeItemByName(root, "temp_addr");
#endif

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }serializeJson(JSON, configFile);
  return;
}

unsigned int TIME_Module::TimeToTs(byte h, byte m, byte s) {
  return (h * 60 + m) * 60 + s;
}

unsigned int TIME_Module::DateToTs(byte d, byte m, int y) {
  if (y < 100)
    y += 2000;
  y -= 1970;
  m -= 1;
  d -= 1;
  byte leap = y % 4;
  unsigned int d_ = y / 4 * (365 * 4 + 1) + (y % 4) * 365 + (leap > 2 ? 1 : 0) + d;
  for (; m > 0; m--) {
    d_ += timeClient.getDayInMonth(m - 1, leap == 2);
  }

  return d_;
}

unsigned int TIME_Module::parseTime(String str, unsigned int t) {
  if (str.length() != 8 && str.length() != 5)
    return t;
  int h = 0;
  int m = 0;
  int s = 0;

  int it = str.indexOf(":");
  if (it != 2)
    return t;
  h = StringToInt(str.substring(0, 2));
  m = StringToInt(str.substring(3, 5));

  if (str.length() == 8) {
    it = str.indexOf(":", 3);
    if (it != 5)
      return t;
    s = StringToInt(str.substring(6, 7));
  }

  return TimeToTs(h, m, s);
}

unsigned int TIME_Module::parseDate(String str, unsigned int d_) {
  if (str.length() != 8 && str.length() != 10)
    return d_;
  int d = 0;
  int m = 0;
  int y = 0;

  int it = str.indexOf("/");
  if (it != 2)
    return d_;
  it = str.indexOf("/", 3);
  if (it != 5)
    return d_;

  d = StringToInt(str.substring(0, 2));
  m = StringToInt(str.substring(3, 5));
  y = StringToInt(str.substring(6));
  return DateToTs(d, m, y);
}

void TIME_Module::parseDateTime(String str) {
  timeClient.fixedTime();

  unsigned int t = timeClient.getTimestamp() % 86400;
  unsigned int d = timeClient.getTimestamp() / 86400;

  str.replace("-", "/");
  int i = str.indexOf(" ");
  int it = str.indexOf(":");
  int id = str.indexOf("/");

  if (i > 0) {
    if (i > it && i < id) {
      t = parseTime(str.substring(0, i), t);
      d = parseDate(str.substring(i + 1), d);
    } elif(i < it&& i > id) {
      t = parseTime(str.substring(i + 1), t);
      d = parseDate(str.substring(0, i), d);
    }  d = d * 86400 + t;
    timeClient.setLocalTimeStamp(d);
#if (TIME_C > 0)
    updateRTC();
#endif
    return;
  } elif(it > 0) {
    t = parseTime(str, t);
    d = d * 86400 + t;
    timeClient.setLocalTimeStamp(d);
#if (TIME_C > 0)
    updateRTC();
#endif
    return;
  } elif(id > 0) {
    d = parseDate(str, d);
    d = d * 86400 + t;
    timeClient.setLocalTimeStamp(d);
#if (TIME_C > 0)
    updateRTC();
#endif
    return;
  }
  else {
    d = strtoul(StringToChar(str), 0, 10);
    timeClient.setTimeStamp(d);
#if (TIME_C > 0)
    updateRTC();
#endif
    return;
  }
}

void TIME_Module::load() {
  DynamicJsonDocument root(1024);
  if (!loadJsonFile("/config/" + url + ".json", root, &recovered)) {
    to_debug(3, "Clock read cofig", "parseObject() failed");
    return;
  }

  bool migrated = root.containsKey("legacy_set_mqtt");
  root.remove("legacy_set_mqtt");
  for (const Output &output : outputs) {
    SignalAddress &address = this->*output.address;
    loadStr(address, output.key, root);
    if (address == output.legacy || address == output.legacy + 1) {
      address.clear();
      root[output.key] = "";
      migrated = true;
    }
  }
  loadStr(set_addr, "set_addr", root);
  if (set_addr == "m/clock/set" || set_addr == "/clock/set") {
    set_addr.clear();
    root["set_addr"] = "";
    migrated = true;
  }
  loadStr(server_url, "server", root);
  loadInt(summer_time, "summer_time", root);
  if (summer_time > 2 or summer_time < 0)
    summer_time = 1;
  loadInt(zone, "time_zone", root);
  loadInt(updateInterval, "updateInterval", root);
  if (migrated) {
    if (!save(root)) {
      migrationPending = true;
      to_debug(3, "Failed to migrate clock settings");
    }
  }
}

bool TIME_Module::save(JsonDocument &root) {
  if (!saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered))
    return false;
  recovered = false;
  migrationPending = false;
  return true;
}

/*
void TIME_Module::printRTC(){
  Serial.print("RTC DateTime: ");

  Serial.print(rtc.year());
  Serial.print('/');
  Serial.print(rtc.month());
  Serial.print('/');
  Serial.print(rtc.day());

  Serial.print(' ');

  Serial.print(rtc.hour());
  Serial.print(':');
  Serial.print(rtc.minute());
  Serial.print(':');
  Serial.print(rtc.second());

  Serial.print(" - Temp: ");
  Serial.print((float) rtc.temp() / 100);

  Serial.println();
}*/

void TIME_Module::init() {
#ifdef MQTT_CLIENT
  mqttRequestTopics();
#endif
  timeClient.setPoolServerName(StringToCharH(server_url));
  timeClient.setUpdateInterval(updateInterval * 60);
  timeClient.hasSammerTime = summer_time;
  timeClient.setTimeOffset(zone);
  neadUpdateRTC = true;

  if (first_init) {
#if (TIME_C > 0)
#ifdef TIME_C_ADDR
    rtc.set_rtc_address(TIME_C_ADDR);
#endif
    rtc.set_model(TIME_C);
    rtc.refresh();

    unsigned int t = TimeToTs(rtc.hour(), rtc.minute(), rtc.second());
    unsigned int d = DateToTs(rtc.day(), rtc.month(), rtc.year());
    d = d * 86400 + t;
    if (rtc.month() < 13 && rtc.day() < 32) {
      to_debug(3, "load RTC", d);
      //printRTC();
      timeClient.setTimeStamp(d);
    }
#endif

    first_init = false;
  }
}

void TIME_Module::loopSecond() {
  if (!wifiIsConnected) {
    return;
  }

  if (neadUpdateRTC) {
    timeClient.setPoolServerName(StringToCharH(server_url));
    ETS_GPIO_INTR_DISABLE();
    timeClient.forceUpdate();
    neadUpdateRTC = false;
    ETS_GPIO_INTR_ENABLE();
  }
  else {
    ETS_GPIO_INTR_DISABLE();
    timeClient.setPoolServerName(StringToCharH(server_url));
#if (TIME_C > 0)
    if (timeClient.update())
      updateRTC();
#else
    timeClient.update();
#endif
    ETS_GPIO_INTR_ENABLE();
  }
}

void TIME_Module::loop() {
  upd = millis() / 1000;
  if (upd != upd_last) {
    upd_last = upd;
    timeClient.fixedTime();

    String t = timeClient.getFormattedTime();
    ModelSetLocalStart(url + ".time", t);
    pub_value(time_addr, t);

    String d = timeClient.getFormattedDate();
    if (old_date != d) {
      ModelSetLocalStart(url + ".date", d);
      pub_value(date_addr, d);
      old_date = d;
    }

    ModelSetLocalStart(url + ".datetime", d + " " + t);
    pub_value(datetime_addr, d + " " + t);

    t = t.substring(0, 5);
    if (old_time_short != t) {
      ModelSetLocalStart(url + ".time_sh", t);
      pub_value(time_short_addr, t);
      old_time_short = t;
    }

    ModelSetLocalStart(url + ".timestamp", String(timeClient.getTimestamp()));
    pub_value(timestamp_addr, timeClient.getTimestamp());
#if (TIME_C > 0)
    upd_t++;
    if (upd_t >= 10) {
      upd_t = 0;

      float d = rtc.temp() / 100;
      ModelSetLocalStart(url + ".temp", d);
      pub_value(temp_addr, d);
    }
#endif
  }
}

__attribute__((noinline)) void TIME_Module::writeOutputs(JsonDocument &root, bool local) {
  for (byte i = 0; i < (TIME_C > 0 ? OutputCount : TempOut); ++i) {
    const Output &output = outputs[i];
    if (local)
      root[output.key] = output.local;
    else
      root[output.key] = this->*output.address;
  }
}

__attribute__((noinline)) void TIME_Module::writeSettings(JsonDocument &root, const SignalAddress &addr,
    byte summer, byte timeZone, const String &serverName, unsigned long interval) {
  root["set_addr"] = addr;
  root["summer_time"] = summer;
  root["time_zone"] = timeZone;
  root["server"] = serverName;
  root["updateInterval"] = interval;
}

bool TIME_Module::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(2048);

  const bool settings = server.method() == HTTP_POST && server.hasArg("summer_time");
  if (server.method() == HTTP_POST) {
    byte seen = 0;
    for (int i = 0; i < server.args(); ++i) {
      String key = server.argName(i);
      bool array = key.endsWith("[]");
      if (array)
        key.remove(key.length() - 2);
      for (byte j = 0; j < OutputCount; ++j) {
        const Output &output = outputs[j];
        if (key != output.key)
          continue;
        const String value = server.arg(i);
        if (array || (seen & (1 << j)) ||
            (!(this->*output.address).matches(value) && value != output.local)) {
          server.send(400, "application/json", "{\"err\":\"Clock addresses are read-only.\"}");
          return true;
        }
        seen |= 1 << j;
        break;
      }
    }
  }

  bool saved = false;
  if (settings) {
    SignalAddress nextSet;
    bool valid = nextSet.tryCopy(set_addr);
    if (server.hasArg("set_addr")) {
      String addr = server.arg("set_addr");
      if (addr == "m/clock/set" || addr == "/clock/set") addr = "";
      valid = nextSet.set(addr);
    }
    String nextServer = server.hasArg("server") ? server.arg("server") : server_url;
    byte nextSummer = StringToInt(server.arg("summer_time"));
    if (nextSummer > 2) nextSummer = 1;
    byte nextZone = server.hasArg("time_zone") ? StringToInt(server.arg("time_zone")) : zone;
    unsigned long nextInterval = server.hasArg("updateInterval") ? StringToInt(server.arg("updateInterval")) : updateInterval;

    writeOutputs(root, false);
    writeSettings(root, nextSet, nextSummer, nextZone, nextServer, nextInterval);
    if (valid && save(root)) {
      set_addr = std::move(nextSet);
      server_url = std::move(nextServer);
      summer_time = nextSummer;
      zone = nextZone;
      updateInterval = nextInterval;
      saved = true;
      init();
    }
    root.clear();
  }

  if ((!settings || saved) && server.hasArg("set") && server.arg("set") != "") {
    parseDateTime(server.arg("set"));
    timeClient.fixedTime();
  }

  //задаем параметры с хначениями в массив
  writeOutputs(root, true);
  writeSettings(root, set_addr, summer_time, zone, server_url, updateInterval);
  root["time"] = timeClient.getFormattedTime();
  root["date"] = timeClient.getFormattedDate();
  root["datetime"] = timeClient.getFormattedDate() + " " + timeClient.getFormattedTime();
  root["timestamp"] = timeClient.getTimestamp();
  root["set"] = "";
#if (TIME_C > 0)
  root["temp_val"] = rtc.temp() / 100;
#endif

  if (settings) {
    if (saved)
      root["msg"] = "Data updated.";
    else
      root["err"] = "Data updated error.";
  }
  if (migrationPending) root["err"] = "Clock migration not saved.";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

__attribute__((noinline)) JsonObject TIME_Module::addOutput(JsonArray array, OutputIndex index) {
  const Output &output = outputs[index];
  JsonObject data = array.createNestedObject();
  data["code"] = output.local + 1;
  data["type"] = "in.text";
  const SignalAddress &address = this->*output.address;
  if (address.route() != SignalAddress::Route::Unknown)
    data["mqtt"] = address;
  return data;
}

void TIME_Module::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;

  timeClient.fixedTime();

  JsonArray array2 = data.createNestedArray("data");
  addOutput(array2, TimeOut)["val"] = timeClient.getFormattedTime();
  addOutput(array2, TimeShortOut)["val"] = timeClient.getFormattedTime().substring(0, 5);
  addOutput(array2, DateOut)["val"] = timeClient.getFormattedDate();
  addOutput(array2, DateTimeOut)["val"] = timeClient.getFormattedDate() + " " + timeClient.getFormattedTime();
  addOutput(array2, TimestampOut)["val"] = timeClient.getTimestamp();
#if (TIME_C > 1)
  addOutput(array2, TempOut)["val"] = rtc.temp() / 100;
#endif
}

void TIME_Module::dataIn(const String &addr, const String &val) {
  if (!set_addr.empty() && set_addr.matches(addr)) {
    parseDateTime(val);
    return;
  }
}

void TIME_Model_init() {
  addModel(new TIME_Module());
}
