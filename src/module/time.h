#include <WiFiUdp.h>
#include <NTPClient.h>

#if (TIME_C > 0)
#include "uRTCLib.h"
#endif

class TIME_Module : public BaseModule
{
public:
  TIME_Module();
  void loop();
  void loopSecond();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String, String, byte);
  String get_name() { return url; };

private:
  void configJson();
  void load();
  void init();
  boolean save();
  void parseDateTime(String);
  unsigned int parseTime(String, unsigned int);
  unsigned int parseDate(String, unsigned int);
  unsigned int TimeToTs(byte, byte, byte);
  unsigned int DateToTs(byte, byte, int);

  boolean neadUpdateRTC = true;
  //void printRTC();
  String url = "clock";
  String name = "clock";

  byte summer_time = 1;
  byte zone = 2 * 60;

  String time_addr = "m/clock/time";
  String time_short_addr = "m/clock/time_short";
  String date_addr = "m/clock/date";
  String datetime_addr = "m/clock/datetime";
  String timestamp_addr = "m/clock/timestamp";
  String set_addr = "m/clock/set";
  String temp_addr = "m/clock/temp";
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

TIME_Module::TIME_Module()
{
  configJson();
  load();
  init();
}

#if (TIME_C > 0)
void TIME_Module::updateRTC()
{
  to_debug(3, "set RTC");
  timeClient.fixedTime(false);
  timeClient.getFormattedDate();
  //printRTC();
  rtc.set(timeClient.getSeconds(), timeClient.getMinutes(), timeClient.getHours(), timeClient.Wday + 1, timeClient.date, timeClient.month, timeClient.year - 2000);
}
#endif

void TIME_Module::configJson()
{
  File configFile = FileFS.open("/pages_base/time.json", "r");
  if (!configFile)
  {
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
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

unsigned int TIME_Module::TimeToTs(byte h, byte m, byte s)
{
  return (h * 60 + m) * 60 + s;
}

unsigned int TIME_Module::DateToTs(byte d, byte m, int y)
{
  if (y < 100)
    y += 2000;
  y -= 1970;
  m -= 1;
  d -= 1;
  byte leap = y % 4;
  unsigned int d_ = y / 4 * (365 * 4 + 1) + (y % 4) * 365 + (leap > 2 ? 1 : 0) + d;
  for (; m > 0; m--)
  {
    d_ += timeClient.getDayInMonth(m - 1, leap == 2);
  }

  return d_;
}

unsigned int TIME_Module::parseTime(String str, unsigned int t)
{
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

  if (str.length() == 8)
  {
    it = str.indexOf(":", 3);
    if (it != 5)
      return t;
    s = StringToInt(str.substring(6, 7));
  }

  return TimeToTs(h, m, s);
}

unsigned int TIME_Module::parseDate(String str, unsigned int d_)
{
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

void TIME_Module::parseDateTime(String str)
{
  timeClient.fixedTime();

  unsigned int t = timeClient.getTimestamp() % 86400;
  unsigned int d = timeClient.getTimestamp() / 86400;

  str.replace("-", "/");
  int i = str.indexOf(" ");
  int it = str.indexOf(":");
  int id = str.indexOf("/");

  if (i > 0)
  {
    if (i > it && i < id)
    {
      t = parseTime(str.substring(0, i), t);
      d = parseDate(str.substring(i + 1), d);
    }
    else if (i < it && i > id)
    {
      t = parseTime(str.substring(i + 1), t);
      d = parseDate(str.substring(0, i), d);
    }
    d = d * 86400 + t;
    timeClient.setLocalTimeStamp(d);
#if (TIME_C > 0)
    updateRTC();
#endif
    return;
  }
  else if (it > 0)
  {
    t = parseTime(str, t);
    d = d * 86400 + t;
    timeClient.setLocalTimeStamp(d);
#if (TIME_C > 0)
    updateRTC();
#endif
    return;
  }
  else if (id > 0)
  {
    d = parseDate(str, d);
    d = d * 86400 + t;
    timeClient.setLocalTimeStamp(d);
#if (TIME_C > 0)
    updateRTC();
#endif
    return;
  }
  else
  {
    d = strtoul(StringToChar(str), 0, 10);
    timeClient.setTimeStamp(d);
#if (TIME_C > 0)
    updateRTC();
#endif
    return;
  }
}

void TIME_Module::load()
{
  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open Clock config file for reding");
    return;
  }

  DynamicJsonDocument root(1024);

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "Clock read cofig", "parseObject() failed");
    return;
  }

  time_addr = root["time_addr"].as<String>();
  time_short_addr = root["time_short_addr"].as<String>();
  date_addr = root["date_addr"].as<String>();
  datetime_addr = root["datetime_addr"].as<String>();
  timestamp_addr = root["timestamp_addr"].as<String>();
  set_addr = root["set_addr"].as<String>();
  server_url = root["server"].as<String>();
  temp_addr = root["temp_addr"].as<String>();
  summer_time = StringToInt(root["summer_time"].as<String>());
  if (summer_time > 2 or summer_time < 0)
    summer_time = 1;
  zone = StringToInt(root["time_zone"].as<String>());
  updateInterval = StringToInt(root["updateInterval"].as<String>());
}

bool TIME_Module::save()
{
  DynamicJsonDocument root(1024);

  root["time_addr"] = time_addr;
  root["time_short_addr"] = time_short_addr;
  root["date_addr"] = date_addr;
  root["datetime_addr"] = datetime_addr;
  root["timestamp_addr"] = timestamp_addr;
  root["set_addr"] = set_addr;
  root["summer_time"] = summer_time;
  root["time_zone"] = zone;
  root["server"] = server_url;
  root["updateInterval"] = updateInterval;
#if (TIME_C > 0)
  root["temp_addr"] = temp_addr;
#endif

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

  init();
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

void TIME_Module::init()
{
  timeClient.setPoolServerName(StringToCharH(server_url));
  timeClient.setUpdateInterval(updateInterval * 60);
  timeClient.hasSammerTime = summer_time;
  timeClient.setTimeOffset(zone);
  neadUpdateRTC = true;

  if (first_init)
  {
#if (TIME_C > 0)
#ifdef TIME_C_ADDR
    rtc.set_rtc_address(TIME_C_ADDR);
#endif
    rtc.set_model(TIME_C);
    rtc.refresh();

    unsigned int t = TimeToTs(rtc.hour(), rtc.minute(), rtc.second());
    unsigned int d = DateToTs(rtc.day(), rtc.month(), rtc.year());
    d = d * 86400 + t;
    if (rtc.month() < 13 && rtc.day() < 32)
    {
      to_debug(3, "load RTC", d);
      //printRTC();
      timeClient.setTimeStamp(d);
    }
#endif

    first_init = false;
  }
}

void TIME_Module::loopSecond()
{
  if (!wifiIsConnected)
  {
    return;
  }

  if (neadUpdateRTC)
  {
    timeClient.setPoolServerName(StringToCharH(server_url));
    ETS_GPIO_INTR_DISABLE();
    timeClient.forceUpdate();
    neadUpdateRTC = false;
    ETS_GPIO_INTR_ENABLE();
  }
  else
  {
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

void TIME_Module::loop()
{
  upd = millis() / 1000;
  if (upd != upd_last)
  {
    upd_last = upd;
    timeClient.fixedTime();

    String t = timeClient.getFormattedTime();
    ModelSetLocalStart(url + ".time", t);
    pub_value(time_addr, t);

    String d = timeClient.getFormattedDate();
    if (old_date != d)
    {
      ModelSetLocalStart(url + ".date", d);
      pub_value(date_addr, d);
      old_date = d;
    }

    ModelSetLocalStart(url + ".datetime", d + " " + t);
    pub_value(datetime_addr, d + " " + t);

    t = t.substring(0, 5);
    if (old_time_short != t)
    {
      ModelSetLocalStart(url + ".time_sh", t);
      pub_value(time_short_addr, t);
      old_time_short = t;
    }

    ModelSetLocalStart(url + ".timestamp", String(timeClient.getTimestamp()));
    pub_value(timestamp_addr, timeClient.getTimestamp());
#if (TIME_C > 0)
    upd_t++;
    if (upd_t >= 10)
    {
      upd_t = 0;

      float d = rtc.temp() / 100;
      ModelSetLocalStart(url + ".temp", d);
      pub_value(temp_addr, d);
    }
#endif
  }
}

void TIME_Module::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

bool TIME_Module::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(2048);

  if (server.hasArg("summer_time"))
  {
    time_addr = server.arg("time_addr");
    time_short_addr = server.arg("time_short_addr");
    date_addr = server.arg("date_addr");
    datetime_addr = server.arg("datetime_addr");
    timestamp_addr = server.arg("timestamp_addr");
    set_addr = server.arg("set_addr");
    server_url = server.arg("server");
#if (TIME_C > 0)
    temp_addr = server.arg("temp_addr");
#endif
    summer_time = StringToInt(server.arg("summer_time"));
    if (summer_time > 2 or summer_time < 0)
      summer_time = 1;
    zone = StringToInt(server.arg("time_zone"));
    updateInterval = StringToInt(server.arg("updateInterval"));
  }

  if (server.hasArg("set") && server.arg("set") != "")
  {
    parseDateTime(server.arg("set"));
    timeClient.fixedTime();
  }

  //задаем параметры с хначениями в массив
  root["time"] = timeClient.getFormattedTime();
  root["time_addr"] = time_addr;
  root["time_short_addr"] = time_short_addr;
  root["date"] = timeClient.getFormattedDate();
  root["date_addr"] = date_addr;
  root["datetime_addr"] = datetime_addr;
  root["datetime"] = timeClient.getFormattedDate() + " " + timeClient.getFormattedTime();
  root["timestamp_addr"] = datetime_addr;
  root["timestamp"] = timeClient.getTimestamp();
  root["set"] = "";
  root["set_addr"] = set_addr;
  root["summer_time"] = summer_time;
  root["time_zone"] = zone;
  root["server"] = server_url;
  root["updateInterval"] = updateInterval;
#if (TIME_C > 0)
  root["temp_addr"] = temp_addr;
  root["temp_val"] = rtc.temp() / 100;
#endif

  if (server.hasArg("summer_time"))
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

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void TIME_Module::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;

  timeClient.fixedTime();

  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".time";
    data["type"] = "in.text";
    data["val"] = timeClient.getFormattedTime();
    data["mqtt"] = time_addr;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".time_sh";
    data["type"] = "in.text";
    data["val"] = timeClient.getFormattedTime().substring(0, 5);
    data["mqtt"] = time_short_addr;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".date";
    data["type"] = "in.text";
    data["val"] = timeClient.getFormattedDate();
    data["mqtt"] = date_addr;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".datetime";
    data["type"] = "in.text";
    data["val"] = timeClient.getFormattedDate() + " " + timeClient.getFormattedTime();
    data["mqtt"] = datetime_addr;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".timestamp";
    data["type"] = "in.text";
    data["val"] = timeClient.getTimestamp();
    data["mqtt"] = timestamp_addr;
  }
#if (TIME_C > 1)
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".temp";
    data["type"] = "in.text";
    data["val"] = rtc.temp() / 100;
    data["mqtt"] = temp_addr;
  }
#endif
}

void TIME_Module::dataIn(String addr, String val, String addr08, byte j)
{
  if (addr == set_addr)
  {
    parseDateTime(val);
    return;
  }
}

void TIME_Model_init()
{
  addModel(new TIME_Module());
}