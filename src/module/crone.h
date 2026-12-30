
/**
 * crone module.  Cron-expression scheduler, publishes on a timetable.
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "ccronexpr.h"

class CRONE : public BaseModule
{
public:
  CRONE(String _name);
  bool config_http(String url);
  void dataIn(const String &, const String &);

private:
  void configJson();
  void load();
  int applyConfig(JsonDocument &, bool persist);
  void test_chron(String);
  void test_chron_str(String);
  static bool testValue(int, const String &, byte min = 0, byte max = 255);
  static bool readNumber(const char *&, byte &);
  static bool parsePattern(const String &, String *);

  bool isLeapYear(int year);
  int daysInMonth(int month, int year);
  String convertUnixTimeToString(unsigned long time);

  SignalAddress time_addr = "lclock.timestamp";
  byte mode_cnt = 0;
  struct Task {
    String pattern;
    String fields[6];
    SignalAddress addr;
    String val;
  };
  std::unique_ptr<Task[]> tasks;
  bool recovered = false;
  bool settingsInvalid = false;
  bool migrationPending = false;
  static constexpr size_t configCapacity = JSON_OBJECT_SIZE(2) + JSON_ARRAY_SIZE(maxLineCount) +
    maxLineCount * JSON_OBJECT_SIZE(3) + 2048;

  unsigned long prev_time_value = 0;
};

CRONE::CRONE(String _name)
{
  name = _name;
  url = "crone";

  configJson();
  load();
}

void CRONE::configJson()
{
  DynamicJsonDocument JSON(3072);
  if (!loadJsonFile("/pages_base/crone.json", JSON) || !JSON.is<JsonObject>())
  {
    to_debug(3, "Failed to read CRONE page");
    return;
  }

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  setMaxListLen(JSON, maxLineCount);

  if (!saveJsonFileAtomic("/pages/" + url + ".json", JSON))
    to_debug(3, "Failed to save CRONE page");
}

void CRONE::load()
{
  DynamicJsonDocument root(configCapacity);
  bool fromBackup = false;
  const String path = "/config/" + url + ".json";
  const bool loaded = loadJsonFile(path, root, &fromBackup);
  recovered = fromBackup;
  if (!loaded || applyConfig(root, false) != 200)
  {
    settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
    if (settingsInvalid) to_debug(3, "Invalid CRONE settings; scheduler disabled");
    return;
  }
}

int CRONE::applyConfig(JsonDocument &root, bool persist)
{
  if (root.overflowed() || !root.is<JsonObject>() ||
      (root.containsKey("tasks") && !root["tasks"].is<JsonArray>()) ||
      root["tasks"].size() > maxLineCount)
    return 400;

  SignalAddress input;
  if (root.containsKey("time_addr"))
  {
    JsonString addr = root["time_addr"].as<JsonString>();
    if (addr.isNull() || addr.size() != strlen(addr.c_str())) return 400;
    if (!input.set(addr.c_str())) return 500;
  }
  else if (!input.tryCopy(time_addr)) return 500;

  JsonArray rows = root["tasks"].as<JsonArray>();
  byte count = rows.size();
  bool migrated = false;
  if (count && rows[count - 1]["pattern"] == "" &&
      rows[count - 1]["addr"] == "" && rows[count - 1]["val"] == "")
  {
    rows.remove(--count);
  }
  std::unique_ptr<Task[]> next(count ? new (std::nothrow) Task[count] : nullptr);
  if (count && !next) return 500;

  for (byte i = 0; i < count; i++)
  {
    JsonObject row = rows[i].as<JsonObject>();
    JsonString pattern = row["pattern"].as<JsonString>();
    JsonString addr = row["addr"].as<JsonString>();
    JsonString val = row["val"].as<JsonString>();
    if (pattern.isNull() || pattern.size() != strlen(pattern.c_str()) ||
        addr.isNull() || addr.size() != strlen(addr.c_str()) ||
        (!val.isNull() && val.size() != strlen(val.c_str())) ||
        (val.isNull() && !row["val"].is<double>() && !row["val"].is<bool>()))
      return 400;

#ifdef WS_DIDGI_PINS
    if (!strcmp(addr.c_str(), "lws-didgi.color_")) {
      if (!row["addr"].set("lws-didgi.color")) return 500;
      addr = row["addr"].as<JsonString>();
      migrated = true;
    }
#endif
    Task &task = next[i];
    task.pattern = pattern.c_str();
    task.val = val.isNull() ? row["val"].as<String>() : String(val.c_str());
    if (task.pattern.length() != pattern.size() ||
        (val.isNull() ? !task.val.length() : task.val.length() != val.size()) ||
        !task.addr.set(addr.c_str()))
      return 500;
    if (!parsePattern(task.pattern, task.fields)) return 400;
  }

  if (persist || migrated)
  {
    if (!saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered))
    {
      if (persist) return 500;
      migrationPending = true;
      to_debug(3, "Failed to migrate CRONE settings");
    }
    else
    {
      recovered = false;
      migrationPending = false;
    }
  }

  time_addr = std::move(input);
  tasks = std::move(next);
  mode_cnt = count;
  return 200;
}

bool CRONE::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;
  if (settingsInvalid)
  {
    server.send(409, "application/json", "{\"err\":\"Invalid stored CRONE settings.\"}");
    return true;
  }

  DynamicJsonDocument root(configCapacity);

  if (server.method() == HTTP_POST && server.hasArg("id"))
  {
    const char *keys[] = {"mode", "mode_addr_to", "mode_val"};
    const char *arrayKeys[] = {"mode[]", "mode_addr_to[]", "mode_val[]"};
    const char *fields[] = {"pattern", "addr", "val"};
    root["time_addr"] = "";
    JsonArray rows = root.createNestedArray("tasks");
    byte counts[3] = {};
    int inputs = 0;
    bool valid = true;
    for (int i = 0; valid && i < server.args(); i++)
    {
      String key = server.argName(i);
      String value = server.arg(i);
      if (value.length() != strlen(value.c_str()))
      {
        valid = false;
        break;
      }
      if (key == "time_addr")
      {
        valid = ++inputs == 1 && root["time_addr"].set(value);
        continue;
      }
      for (byte j = 0; j < 3; j++)
      {
        if (key != keys[j] && key != arrayKeys[j]) continue;
        byte index = counts[j]++;
        if (index >= maxLineCount)
        {
          valid = false;
          break;
        }
        if (index == rows.size())
        {
          JsonObject row = rows.createNestedObject();
          for (byte k = 0; k < 3; k++) row[fields[k]] = "";
        }
        valid = rows[index][fields[j]].set(value);
        break;
      }
    }

    int status = valid && inputs == 1 && counts[1] == counts[0] && counts[2] == counts[0]
      ? applyConfig(root, true) : 400;
    if (status != 200)
    {
      server.send(status, "application/json", "{\"err\":\"Data updated error.\"}");
      return true;
    }
    root.clear();
    root["msg"] = "Data updated.";
  }

  if (migrationPending) root["err"] = "CRONE migration not saved.";
  root["id"] = url;
  String input = time_addr.text();
  root["time_addr"] = input;
  JsonArray mode_ = root.createNestedArray("mode");
  JsonArray mode_addr = root.createNestedArray("mode_addr_to");
  JsonArray mode_val = root.createNestedArray("mode_val");
  bool valid = input.length() == time_addr.length();

  for (byte i = 0; i < mode_cnt; i++)
  {
    String addr = tasks[i].addr.text();
    valid = valid && addr.length() == tasks[i].addr.length();
    mode_.add(tasks[i].pattern);
    mode_addr.add(addr);
    mode_val.add(tasks[i].val);
  }

  String out;
  const size_t expected = valid && !root.overflowed() ? measureJson(root) : 0;
  if (!expected || serializeJson(root, out) != expected || out.length() != expected)
  {
    server.send(500, "application/json", "{\"err\":\"Failed to read task list.\"}");
    return true;
  }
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

bool CRONE::parsePattern(const String &pattern, String *fields)
{
  static const byte mins[] = {0, 0, 0, 1, 1, 0};
  static const byte maxs[] = {59, 59, 23, 31, 12, 6};
  int start = 0;
  for (byte i = 0; i < 6; i++)
  {
    int end = pattern.indexOf(' ', start);
    if ((i == 5) != (end < 0)) return false;
    if (end < 0) end = pattern.length();
    if (end <= start) return false;
    fields[i] = pattern.substring(start, end);
    if (fields[i].length() != size_t(end - start) || !testValue(-1, fields[i], mins[i], maxs[i]))
      return false;
    start = end + 1;
  }
  return true;
}

void CRONE::dataIn(const String &addr, const String &val)
{
  if (time_addr.matches(addr))
  {
    test_chron(val);
    return;
  }
}

bool CRONE::isLeapYear(int year)
{
  return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int CRONE::daysInMonth(int month, int year)
{
  if (month == 2)
    return isLeapYear(year) ? 29 : 28;
  if (month == 4 || month == 6 || month == 9 || month == 11)
    return 30;
  return 31;
}

String CRONE::convertUnixTimeToString(unsigned long time)
{
  time_t t = time;
  struct tm *tm = localtime(&t);
  char buf[20];
  strftime(buf, sizeof(buf), "%d-%m-%Y %H:%M:%S", tm);
  return String(buf);
}

void CRONE::test_chron(String str)
{
  if (str.indexOf(" ") < 0) // числовое значение
  {
    unsigned long t = StringToInt(str);
    if (t - prev_time_value > 86400)
    {
      prev_time_value = t - 1;
    }
    if (prev_time_value >= t || prev_time_value < 86400)
    {
      prev_time_value = t;
      return;
    }

    prev_time_value++;
    for (; prev_time_value <= t; prev_time_value++)
    {
      String str = convertUnixTimeToString(prev_time_value);
      test_chron_str(str);
    }
    prev_time_value = t;
  }
  else
  {
    str.replace("-", "/");
    test_chron_str(str);
  }
}

void CRONE::test_chron_str(String str)
{
  int i = str.indexOf(" ");
  byte j;

  boolean st[maxLineCount];
  for (byte j = 0; j < mode_cnt; j++)
  {
    st[j] = true;
  }

  // 01-01-1970 02:00:56
  byte m = 0, d = 0;
  for (byte k = 0; k < 5; k++)
  {
    int pos = k < 3 ? i + 7 - k * 3 : (k - 3) * 3;
    byte t = StringToInt(str.substring(pos, pos + 2));
    if (k == 3) d = t;
    if (k == 4) m = t;
    boolean t_st = false;
    for (byte j = 0; j < mode_cnt; j++)
    {
      if (!st[j])
      {
        continue;
      }
      st[j] = testValue(t, tasks[j].fields[k]);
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
    if (testValue(wd, tasks[j].fields[5]))
    {
      pub_value_t(tasks[j].addr, tasks[j].val);
    }
  }
}

bool CRONE::readNumber(const char *&p, byte &value)
{
  unsigned n = 0;
  if (*p < '0' || *p > '9') return false;
  do
  {
    n = n * 10 + *p++ - '0';
    if (n > 255) return false;
  }
  while (*p >= '0' && *p <= '9');
  value = n;
  return true;
}

bool CRONE::testValue(int t, const String &pattern, byte min, byte max)
{
  const char *p = pattern.c_str();
  byte a = 0, b = 0, period = 1;
  bool wildcard = *p == '*';
  bool range = false;
  if (wildcard) ++p;
  else
  {
    if (!readNumber(p, a) || a < min || a > max) return false;
    if (*p == ',')
    {
      bool match = t == a;
      do
      {
        ++p;
        if (!readNumber(p, a) || a < min || a > max) return false;
        match = match || t == a;
      }
      while (*p == ',');
      return !*p && (t < 0 || match);
    }
    if (*p == '-')
    {
      ++p;
      if (!readNumber(p, b) || b < a || b > max) return false;
      range = true;
    }
  }
  if (*p == '/')
  {
    ++p;
    if (!readNumber(p, period) || !period) return false;
  }
  if (*p) return false;
  if (t < 0) return true;
  if (wildcard) return t % period == 0;
  if (t < a || (range && t > b)) return false;
  return (range || period > 1) ? (t - a) % period == 0 : t == a;
}

void CRONE_Model_init()
{
  addModel(new CRONE(CRONE_NAME));
}