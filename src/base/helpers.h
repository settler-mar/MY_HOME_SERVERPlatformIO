
#ifndef HELPERS_H
#define HELPERS_H

#ifndef COUNT
#define COUNT(a) sizeof(a) / sizeof(*a)
#endif

#ifndef elif
#define elif else if
#endif

// Check the Values is between 0-255
boolean checkRange(String Value)
{
  if (Value.toInt() < 0 || Value.toInt() > 255)
  {
    return false;
  }
  else
  {
    return true;
  }
}

//format bytes
String formatBytes(size_t bytes)
{
  if (bytes < 1024)
  {
    return String(bytes) + "B";
  }
  else if (bytes < (1024 * 1024))
  {
    return String(bytes / 1024.0) + "KB";
  }
  else if (bytes < (1024 * 1024 * 1024))
  {
    return String(bytes / 1024.0 / 1024.0) + "MB";
  }
  else
  {
    return String(bytes / 1024.0 / 1024.0 / 1024.0) + "GB";
  }
}

void setMaxListLen(DynamicJsonDocument &root, int l)
{
  JsonArray array = root["data"];
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++)
  {
    if (array[i].containsKey("maxLine"))
    {
      array[i]["maxLine"] = l;
    }
  }
}

void setParamToInput(DynamicJsonDocument &root, String name, String param, String value)
{
  JsonArray array = root["data"];
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++)
  {
    if (array[i]["name"] == name)
    {
      array[i][param] = value;
    }
  }
}

void setParamToInput(DynamicJsonDocument &root, String name, String param, int value)
{
  JsonArray array = root["data"];
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++)
  {
    if (array[i]["name"] == name)
    {
      array[i][param] = value;
    }
  }
}

void setParamToInput(DynamicJsonDocument &root, String name, String param, float value)
{
  JsonArray array = root["data"];
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++)
  {
    if (array[i]["name"] == name)
    {
      array[i][param] = value;
    }
  }
}

void removeItemByName(JsonVariant root, String name)
{
  JsonArray array = root;
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++)
  {
    String name_ = array[i]["name"];
    if (name_ == name)
    {
      array.remove(i);
    }
  }
}

void removeItemByValue(JsonVariant root, String name)
{
  JsonArray array = root;
  int arraySize = array.size();
  for (int i = 0; i < arraySize; i++)
  {
    String name_ = array[i];
    if (name_ == name)
    {
      array.remove(i);
    }
  }
  return;
}

String stringIP(IPAddress addr)
{
  String out;
  for (uint8_t i = 0; i < 4; i++)
  {
    out += String(addr[i]);
    if (i < 3)
      out += '.';
  }
  return out;
}

/*String PrintBytes(byte addr) {
  String out;
  out = String(addr >> 4, HEX);
  out += String(addr & 0x0f, HEX);
  return out;
}*/

String PrintBytes(uint8_t addr)
{
  String out;
  out = String(addr >> 4, HEX);
  out += String(addr & 0x0f, HEX);
  return out;
}

String PrintBytes(uint8_t *addr, uint8_t i, uint8_t count)
{
  String out;
  for (; i < count; i++)
  {
    out += PrintBytes(addr[i]);
    if (i < count - 1)
      out += '-';
  }
  return out;
}

String PrintBytes(uint8_t *addr, uint8_t count)
{
  return PrintBytes(addr, 0, count);
}

void string_to_addr(String txt, byte *addr)
{
  //byte addr[8];
  byte a, b;
  for (int i = 0; i < 8; i++)
  {
    a = h2int(txt[i * 3]);
    b = h2int(txt[i * 3 + 1]);
    a = (a << 4);
    addr[i] = a + b;
  }
  return;
}
#endif

#undef max
#define max(a, b) ((a) > (b) ? (a) : (b))

#undef min
#define min(a, b) ((a) < (b) ? (a) : (b))

#undef mapW
#define mapW(x, in_min, in_max, out_min, out_max) ((x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min)

String Sfloat(String x, byte n = 2)
{
  if (x == "-")
    return "-";
  if (x == "*")
    return "*";
  float v = StringToFloat(x);
  return String(v, n);
  ;
}
String Sfloat(float x, byte n = 2)
{
  return String(x, n);
}

/*word mapW(word x, word in_min, word in_max, word out_min, word out_max)
{
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}*/

unsigned int f_div(unsigned int x, unsigned int y)
{
  unsigned int result;
  result = (x - (x % y)) / y;
  return result;
}

byte doWeekCalc(int year, byte month, byte day)
{
  if (month < 3)
  {
    year -= 1;
    month += 10;
  }
  else
  {
    month -= 2;
  }

  return (day + f_div(31 * month, 12) + year + f_div(year, 4) - f_div(year, 100) + f_div(year, 400)) % 7;
}

boolean comparison(float v1, String symbol, float v2)
{
  if (symbol == "=")
  {
    return abs(v1 - v2) < 0.1;
  }
  if (symbol == "!=" or symbol == "<>")
  {
    return abs(v1 - v2) > 0.1;
  }
  if (symbol == ">")
  {
    return v1 > v2;
  }
  if (symbol == "<")
  {
    return v1 < v2;
  }
  if (symbol == ">=")
  {
    return v1 - v2 > -0.1;
  }
  if (symbol == "<=")
  {
    return v1 - v2 < 0.1;
  }
  return false;
}

#ifndef StrToMemory
#define StrToMemory(a) (a.is<float>() ? a.as<float>() : getAddrArhiveF(a.as<String>()))
#endif

#ifndef StrToMemoryWithValidate
#define StrToMemoryWithValidate(a, key, d) a.containsKey(key) ? StrToMemory(a[key]) : d
#endif

#ifndef ArrAddAddrArhiveIfStr
#define ArrAddAddrArhiveIfStr(a)   \
  if (a.is<char *>())              \
  {                                \
    addAddrArhive(a.as<String>()); \
  }
#endif

#ifndef ArrAddAddrArhiveIfStrTestKey
#define ArrAddAddrArhiveIfStrTestKey(a, k) \
  if (a.containsKey(k))                    \
  {                                        \
    ArrAddAddrArhiveIfStr(a[k]);           \
  }
#endif

#ifndef loadStr
#define loadStr(var, param, arr) \
  if (arr.containsKey(param))    \
    var = arr[param].as<String>();
#endif

#ifndef loadFloat
#define loadFloat(var, param, arr) \
  if (arr.containsKey(param))      \
    var = arr[param].as<float>();
#endif

#ifndef loadInt
#define loadInt(var, param, arr) \
  if (arr.containsKey(param))    \
    var = arr[param].as<int>();
#endif

#ifndef loadIntMin
#define loadIntMin(var, param, arr, minV) \
  if (arr.containsKey(param))             \
  {                                       \
    var = arr[param].as<int>();           \
    if (var < minV)                       \
      var = minV;                         \
  }
#endif

#ifndef varToDict
#define varToDict(var, param, arr) arr[param] = var;
#endif

#ifndef varToDictArr
#define varToDictArr(var, param, cnt, arr)           \
  {                                                  \
    JsonArray param_ = arr.createNestedArray(param); \
    for (byte i = 0; i < cnt; i++)                   \
    {                                                \
      param_.add(var[i]);                            \
    }                                                \
  }
#endif

#ifndef serverGetInt
#define serverGetInt(var, param) var = StringToInt(server.arg(param));
#endif

#ifndef serverGetIntMin
#define serverGetIntMin(var, param, minV) \
  var = StringToInt(server.arg(param));   \
  if (var < minV)                         \
    var = minV;
#endif

#ifndef serverGetStr
#define serverGetStr(var, param) var = server.arg(param);
#endif

#ifndef serverGetArrInt
#define serverGetArrInt(var, name, name2, var_cnt)               \
  var_cnt = 0;                                                   \
  for (byte i = 0; i < server.args(); i++)                       \
  {                                                              \
    if (server.argName(i) == name || server.argName(i) == name2) \
    {                                                            \
      var[var_cnt] = StringToInt(server.arg(i));                 \
      var_cnt++;                                                 \
    }                                                            \
  }
#endif

#ifndef serverGetArrStr
#define serverGetArrStr(var, name, name2, var_cnt)               \
  var_cnt = 0;                                                   \
  for (byte i = 0; i < server.args(); i++)                       \
  {                                                              \
    if (server.argName(i) == name || server.argName(i) == name2) \
    {                                                            \
      var[var_cnt] = server.arg(i);                              \
      var_cnt++;                                                 \
      continue;                                                  \
    }                                                            \
  }
#endif

#ifndef menuItemAdd
#define menuItemAdd(module)                      \
  void module::menuItem(JsonDocument &root)      \
  {                                              \
    JsonObject data = root.createNestedObject(); \
    data["title"] = name;                        \
    data["url"] = "/#" + url;                    \
  }
#endif

#ifndef tryLoad
#define tryLoad(name, file, json, size)                         \
  DynamicJsonDocument json(size);                               \
  File configFile = FileFS.open(file, "r");                     \
  if (!configFile)                                              \
  {                                                             \
    to_debug(3, name, file);                                    \
    to_debug(3, name, "Failed to open config file for reding"); \
    return false;                                               \
  }                                                             \
  deserializeJson(json, configFile);                            \
  if (json.isNull())                                            \
  {                                                             \
    to_debug(3, name, file);                                    \
    to_debug(3, name, "parseObject() failed");                  \
    return false;                                               \
  }                                                             \
  configFile.close();
#endif

#ifndef trySave
#define trySave(name, file, json)                              \
  File configFileSave = FileFS.open(file, "w");                \
  if (!configFileSave)                                         \
  {                                                            \
    to_debug(3, name, "Failed to open JSON file for writing"); \
    return false;                                              \
  }                                                            \
  serializeJson(json, configFileSave);                         \
  configFileSave.close();
#endif

#ifndef sensor_test
#define sensor_test(interval)                                           \
  if (interval == 0)                                                    \
    return false;                                                       \
  if (t_sec - prev_period < interval * T_PERIOD && t_sec > prev_period) \
    return false;                                                       \
  prev_period = t_sec;
#endif

#ifndef add_log
#define add_log(actualTime, type, txt)                      \
  File tempLog = FileFS.open("/logs/" + url + ".txt", "a"); \
  tempLog.print(actualTime);                                \
  tempLog.print(',');                                       \
  tempLog.println(txt);                                     \
  tempLog.close();
#endif

boolean isFloat(String tString)
{
  String tBuf;
  boolean decPt = false;

  if (tString.charAt(0) == '+' || tString.charAt(0) == '-')
    tBuf = &tString[1];
  else
    tBuf = tString;

  for (int x = 0; x < tBuf.length(); x++)
  {
    if (tBuf.charAt(x) == '.')
    {
      if (decPt)
        return false;
      else
        decPt = true;
    }
    else if (tBuf.charAt(x) < '0' || tBuf.charAt(x) > '9')
      return false;
  }
  return true;
}

#ifndef jsonSort
#define jsonSort_(arr, size, key)                                  \
  for (byte i = 1; i < size; i++)                                  \
  {                                                                \
    serializeJson(arr, Serial);                                    \
    for (byte j = i; j > 0; j--)                                   \
      if (arr[j - 1][key].as<double>() > arr[j][key].as<double>()) \
      {                                                            \
        JsonVariant tmp;                                           \
        tmp.set(arr[j - 1]);                                       \
        arr[j - 1].set(arr[j]);                                    \
        arr[j].set(tmp);                                           \
      }                                                            \
  }

#define jsonSort(arr, size, key)                                                            \
  for (byte i = 1; i < size; i++)                                                           \
  {                                                                                         \
    for (byte j = i; j > 0 && arr[j - 1][key].as<double>() > arr[j][key].as<double>(); j--) \
    {                                                                                       \
      String tmp;                                                                           \
      serializeJson(arr[j - 1], tmp);                                                       \
      arr[j - 1].set(arr[j]);                                                               \
      DynamicJsonDocument tmp_(512);                                                        \
      deserializeJson(tmp_, tmp);                                                           \
      arr[j].set(tmp_);                                                                     \
    }                                                                                       \
  }
#endif