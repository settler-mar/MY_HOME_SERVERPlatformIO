#ifndef elif
#define elif else if
#endif

#ifndef COUNT
#define COUNT(a) sizeof(a) / sizeof(*a)
#endif

#undef max
#define max(a, b) ((a) > (b) ? (a) : (b))

#undef min
#define min(a, b) ((a) < (b) ? (a) : (b))

#undef mapW
#define mapW(x, in_min, in_max, out_min, out_max) ((x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min)

#ifndef StrToMemory
#define StrToMemory(a) (a.is<float>() ? a.as<float>() : getAddrArhiveF(a.as<String>()))
#endif

#ifndef StrToMemoryWithValidate
#define StrToMemoryWithValidate(a, key, d) a.containsKey(key) ? StrToMemory(a[key]) : d
#endif

#ifndef ArrAddAddrArhiveIfStr
#define ArrAddAddrArhiveIfStr(a)   \
  if (a.is<const char*>()) {            \
    addAddrArhive(a.as<String>()); \
  }
#endif

#ifndef ArrAddAddrArhiveIfStrTestKey
#define ArrAddAddrArhiveIfStrTestKey(a, k) \
  if (a.containsKey(k)) {                  \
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
  if (arr.containsKey(param)) {           \
    var = arr[param].as<int>();           \
    if (var < minV)                       \
      var = minV;                         \
  }
#endif

#ifndef varToDict
#define varToDict(var, param, arr) arr[param] = var;
#endif

#ifndef varToDictArr
#define varToDictArr(var, param, cnt, arr) {         \
    JsonArray param_ = arr.createNestedArray(param); \
    for (byte i = 0; i < cnt; i++){                  \
      param_.add(var[i]);                            \
    }                                                \
  }
#endif

#ifndef serverGetInt
#define serverGetInt(var, param) var = StringToInt(server.arg(param));
#endif

#ifndef serverGetFloat
#define serverGetFloat(var, param) var = StringToFloat(server.arg(param));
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
  for (byte i = 0; i < server.args(); i++) {                     \
    if (server.argName(i) == name || server.argName(i) == name2){\
      var[var_cnt] = StringToInt(server.arg(i));                 \
      var_cnt++;                                                 \
    }                                                            \
  }
#endif

#ifndef serverGetArrStr
#define serverGetArrStr(var, name, name2, var_cnt)               \
  var_cnt = 0;                                                   \
  for (byte i = 0; i < server.args(); i++) {                     \
    if (server.argName(i) == name || server.argName(i) == name2){\
      var[var_cnt] = server.arg(i);                              \
      var_cnt++;                                                 \
      continue;                                                  \
    }                                                            \
  }
#endif

#ifndef menuItemAdd
#define menuItemAdd(module)                      \
  void module::menuItem(JsonDocument &root) {    \
    JsonObject data = root.createNestedObject(); \
    data["title"] = name;                        \
    data["url"] = "/#" + url;                    \
  }
#endif

#ifndef tryLoad
#define tryLoad(name, file, json, size)                         \
  DynamicJsonDocument json(size);                               \
  if (!FileFS.exists(file)) {                                   \
    to_debug(3, name, file);                                    \
    to_debug(3, name, "config file does not exist");            \
    return false;                                               \
  }                                                             \
  File configFile = FileFS.open(file, "r");                     \
  if (!configFile) {                                            \
    to_debug(3, name, file);                                    \
    to_debug(3, name, "Failed to open config file for reding"); \
    return false;                                               \
  }                                                             \
  deserializeJson(json, configFile);                            \
  if (json.isNull()) {                                          \
    to_debug(3, name, file);                                    \
    to_debug(3, name, "parseObject() failed");                  \
    return false;                                               \
  }                                                             \
  configFile.close();
#endif

#ifndef trySave
#define trySave(name, file, json)                              \
  File configFileSave = FileFS.open(file, "w");                \
  if (!configFileSave) {                                       \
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

#ifndef jsonSort
#define jsonSort(arr, size, key)                                                            \
  for (byte i = 1; i < size; i++){                                                          \
    for (byte j = i; j > 0 && arr[j - 1][key].as<double>() > arr[j][key].as<double>(); j--){\
      String tmp;                                                                           \
      serializeJson(arr[j - 1], tmp);                                                       \
      arr[j - 1].set(arr[j]);                                                               \
      DynamicJsonDocument tmp_(512);                                                        \
      deserializeJson(tmp_, tmp);                                                           \
      arr[j].set(tmp_);                                                                     \
    }                                                                                       \
  }
#endif

#if defined(ESP32) && defined(ETHERNET_ONLY)
#define GetMacAddress() getEthernetMacAddress()
#else
#define GetMacAddress() WiFi.macAddress()
#endif
