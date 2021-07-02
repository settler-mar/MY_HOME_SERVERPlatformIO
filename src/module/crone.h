#include "ccronexpr.h"

class CRONE : public BaseModule
{
public:
  CRONE(String _name);
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void dataIn(String, String);
  String get_name() { return url; };

private:
  void configJson();
  void load();
  void init();
  boolean save();
  void test_crome(String);
  boolean testValue(byte, String);
  boolean parsePattren(byte);

  String url = "crone";
  String name;

  String time_addr = "lclock.datetime";
  byte mode_cnt = 0;
  String pattern[maxLineCount];
  String pattern_d[maxLineCount][6];
  String addr_out[maxLineCount];
  String vals[maxLineCount];
};

CRONE::CRONE(String _name)
{
  name = _name;

  configJson();
  load();
  init();
}

void CRONE::configJson()
{
  File configFile = FileFS.open("/pages_base/crone.json", "r");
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

void CRONE::load()
{
  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open WS-DIDGI config file for reding");
    return;
  }

  DynamicJsonDocument root(1024);

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "WS didgi read cofig", "parseObject() failed");
    return;
  }

  time_addr = root["time_addr"].as<String>();

  mode_cnt = root["tasks"].size();
  for (byte i = 0; i < mode_cnt; i++)
  {
    JsonObject task = root["tasks"][i];
    pattern[i] = task["pattern"].as<String>();
    addr_out[i] = task["addr"].as<String>();
    vals[i] = task["val"].as<String>();
    parsePattren(i);
  }
}

bool CRONE::save()
{
  DynamicJsonDocument root(1024);

  //генерируем массив
  root["time_addr"] = time_addr;
  JsonArray tasks = root.createNestedArray("tasks");

  for (int j = 0; j < mode_cnt; j++)
  {
    JsonObject data = tasks.createNestedObject();
    data["pattern"] = pattern[j];
    if (not parsePattren(j))
      return false;
    data["addr"] = addr_out[j];
    data["val"] = vals[j];
  }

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

void CRONE::init()
{
}

void CRONE::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

bool CRONE::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id"))
  {
    time_addr = server.arg("time_addr");

    mode_cnt = 0;
    byte cnt_a = 0;
    byte cnt_b = 0;
    String value_t;
    String name_t;

    for (byte i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);

      if (name_t == "mode" || name_t == "mode[]")
      {
        pattern[mode_cnt] = value_t;
        mode_cnt++;
        continue;
      }

      if (name_t == "mode_addr_to" || name_t == "mode_addr_to[]")
      {
        addr_out[cnt_a] = value_t;
        cnt_a++;
      }

      if (name_t == "mode_val" || name_t == "mode_val[]")
      {
        vals[cnt_b] = value_t;
        cnt_b++;
      }
    }
  }

  //задаем параметры с хначениями в массив

  if (server.hasArg("id"))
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

  root["id"] = url;
  root["time_addr"] = time_addr;
  JsonArray mode_ = root.createNestedArray("mode");
  JsonArray mode_addr = root.createNestedArray("mode_addr_to");
  JsonArray mode_val = root.createNestedArray("mode_val");

  for (byte i = 0; i < mode_cnt; i++)
  {
    mode_.add(pattern[i]);
    mode_addr.add(addr_out[i]);
    mode_val.add(vals[i]);
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}
/*
void CRONE::val(JsonDocument& root){
  JsonObject data = root.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".color";
  data["type"]="out.color";
  data["val"]=15;
  //data["mqtt"]=addr;
}*/

boolean CRONE::parsePattren(byte i)
{
  byte k = 0;
  String pat = pattern[i];
  int p = pat.indexOf(" ");
  while (p > 0)
  {
    pattern_d[i][k] = pat.substring(0, p);
    pat = pat.substring(p + 1);
    p = pat.indexOf(" ");
    k++;
    if (p <= 0)
    {
      pattern_d[i][k] = pat;
      break;
    }
    if (k > 4)
      return false;
  }
  if (k != 5)
    return false;
  return true;
};

void CRONE::dataIn(String addr, String val)
{
  if (addr == time_addr)
  {
    test_crome(val);
    return;
  }
}

void CRONE::test_crome(String str)
{
  str.replace("-", "/");

  int i = str.indexOf(" ");
  byte j;

  boolean st[maxLineCount];
  for (byte j = 0; j < mode_cnt; j++)
  {
    st[j] = true;
  }

  //01-01-1970 02:00:56
  for (byte k = 0; k < 3; k++)
  {
    byte t = StringToInt(str.substring(i + 7 - k * 3, i + 9 - k * 3));
    boolean t_st = false;
    for (byte j = 0; j < mode_cnt; j++)
    {
      if (!st[j])
      {
        continue;
      }
      st[j] = st[j] and testValue(t, pattern_d[j][k]);
      t_st = t_st or st[j];
    }
    if (not t_st)
      return;
  }
  byte m, d;
  for (byte k = 0; k < 2; k++)
  {
    byte t = StringToInt(str.substring(k * 3, k * 3 + 2));
    if (k == 0)
    {
      d = t;
    }
    else
    {
      m = t;
    }
    boolean t_st = false;
    for (byte j = 0; j < mode_cnt; j++)
    {
      if (!st[j])
        continue;
      st[j] = st[j] and testValue(t, pattern_d[j][k + 3]);
      t_st = t_st or st[j];
    }
    if (not t_st)
      return;
  }
  int y = StringToInt(str.substring(i - 4, i));
  byte wd = doWeekCalc(y, m, d);

  for (byte j = 0; j < mode_cnt; j++)
  {
    if (!st[j])
      continue;
    if (testValue(wd, pattern_d[j][5]))
    {
      pub_value_t(addr_out[j], vals[j]);
    }
  }
}

boolean CRONE::testValue(byte t, String patern)
{
  if (patern == "*")
    return true; // *
  if (patern.length() < 3)
    return StringToInt(patern) == t; // единичная цифра

  // наличие запятой
  int p = patern.indexOf(",");
  if (p > 0)
  {
    while (p > 0)
    {
      byte n = StringToInt(patern.substring(0, p));
      if (n == t)
        return true;
      patern = patern.substring(p + 1);
      p = patern.indexOf(",");
    }
    return false;
  }

  // наличие периода
  int slesh = patern.indexOf("/");
  byte period = 1;
  if (slesh > 0)
  {
    period = StringToInt(patern.substring(slesh + 1));
    patern = patern.substring(0, slesh);
  }

  //для */5
  if (patern == "*")
    return (t % period) == 0;

  //наличие дипазона
  int defis = patern.indexOf("-");
  if (defis > 0)
  {
    byte a = StringToInt(patern.substring(0, defis));
    if (t < a)
      return false;
    byte b = StringToInt(patern.substring(defis + 1));
    if (t > b)
      return false;
    t -= a;
    if (period > 1)
    {
      return (t % period) == 0;
    }
    else
    {
      return true;
    }
  }
  else
  {
    byte a = StringToInt(patern);
    if (period > 1)
    {
      if (t < a)
        return false;
      t -= a;
      return (t % period) == 0;
    }
    else
    {
      return a == t;
    }
  }
  return false;
}

void CRONE_Model_init()
{
  addModel(new CRONE(CRONE_NAME));
}