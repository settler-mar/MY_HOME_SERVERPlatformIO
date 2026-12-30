
/**
 * logs module.  In-RAM/FS log of local variable changes.
 *
 * Dependencies: ESP32, GS_LINE_IN_BATCH
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#ifdef ESP8266
#include <WiFiClientSecureBearSSL.h>
#include <CertStoreBearSSL.h>
#endif
#include <limits.h>
#include <memory>

HTTPClient http;
#ifndef GS_LINE_IN_BATCH
#define GS_LINE_IN_BATCH 10
#endif
class LOGSModel : public BaseModule
{
public:
  LOGSModel();
  void loopSecond();
  bool config_http(String url);
  String valStr();
  void dataIn(const String &, const String &, const String &, byte);
  void dataIn(const String &, const String &);

private:
  boolean configJson();
  boolean load();
  void init();
  int applySettings(JsonDocument &root, bool persist);
  int updateSettings();
  void save_log(byte, String, String);
  bool sendLog();
  void send_file();
  void httpStart();
  bool httpBegin(const String &request);
  void httpEnd();
  String addFileList();

  String baseJson = "/pages_base/blank.json";

  String t_time = "";

  int count_out = 0;
  SignalAddress time_addr = "lclock.datetime";
  String apps_script = "";
  SignalAddress send_addr = "llogs.send";
  SignalAddress logs_addr[MAX_LOGS_TASK];
  String logs_val[MAX_LOGS_TASK];
  String logs_prev_val[MAX_LOGS_TASK];
  bool logs_prev_val_is_set[MAX_LOGS_TASK];
  byte logs_time_type[MAX_LOGS_TASK];
  byte logs_save_type[MAX_LOGS_TASK];
  String logs_file_name[MAX_LOGS_TASK];
  byte log_type[MAX_LOGS_TASK];
  byte log_send_gs[MAX_LOGS_TASK];

  static constexpr size_t settingsTextCapacity = 4096;
  static size_t settingsCapacity(size_t count, size_t text = settingsTextCapacity) {
    return JSON_OBJECT_SIZE(5) + JSON_ARRAY_SIZE(count) + count * JSON_OBJECT_SIZE(7) + text;
  }
  bool recovered = false;
  bool settingsInvalid = false;

  byte is_loading = 5;
};

LOGSModel::LOGSModel()
{
  to_debug(2, "LOGS init");
  name = LOGS;
  url = "logs";

  configJson();
  load();
  init();
}

boolean LOGSModel::configJson()
{
  tryLoad("LOGS page", baseJson, JSON, 3068);

  JSON["title"] = name;
  JSON["url"] = "/" + url;
  JSON["ports"] = true;

  JsonObject types = JSON.createNestedObject("types");
  {
    JsonArray item_type = types.createNestedArray("log_param");
    {
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "signal";
        item["title"] = "Log source";
        item["direction"] = "in";
        item["empty"] = "Not selected";
        item["preserve"] = true;
        item["name"] = "@parent";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "only val";
        item["name"] = "val";
      }
      {
        JsonObject data = item_type.createNestedObject();
        data["type"] = "select";
        data["title"] = "time_type";
        data["name"] = "time_type";
        JsonObject variant = data.createNestedObject("variant");
        variant["0"] = "time addr";
        variant["1"] = "millis";
        variant["2"] = "all";
      }
      {
        JsonObject data = item_type.createNestedObject();
        data["type"] = "select";
        data["title"] = "save type";
        data["name"] = "save_type";
        JsonObject variant = data.createNestedObject("variant");
        variant["0"] = "all";
        variant["1"] = "change";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "file_name";
        item["name"] = "file_name";
      }
      {
        JsonObject data = item_type.createNestedObject();
        data["type"] = "select";
        data["title"] = "log_type";
        data["name"] = "type";
        JsonObject variant = data.createNestedObject("variant");
        variant["0"] = "addr: value";
        variant["1"] = "value";
        variant["2"] = "addr";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "select";
        item["title"] = "send GS";
        item["name"] = "gs";
        JsonObject variant = item.createNestedObject("variant");
        variant["0"] = "no";
        variant["1"] = "yes";
      }
    }
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "hidden";
    data["title"] = "";
    data["name"] = "url";
  }
  {
    JsonObject item = JSON["data"].createNestedObject();
    item["type"] = "hidden";
    item["name"] = "local_addresses";
  }
  {
    JsonObject item = JSON["data"].createNestedObject();
    item["type"] = "signal";
    item["title"] = "Time source";
    item["direction"] = "in";
    item["empty"] = "Not selected";
    item["preserve"] = true;
    item["name"] = "time_addr";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "multiinput";
    data["title"] = "Chenal params";
    data["name"] = "out";
    data["maxLine"] = MAX_LOGS_TASK;
    data["subtype"] = "log_param";
  }
  {
    JsonObject item = JSON["data"].createNestedObject();
    item["type"] = "input";
    item["title"] = "apps script code";
    item["name"] = "apps_script";
  }
  {
    JsonObject item = JSON["data"].createNestedObject();
    item["type"] = "signal";
    item["title"] = "addr to start save logs to google sheet";
    item["direction"] = "in";
    item["empty"] = "Not selected";
    item["preserve"] = true;
    item["name"] = "send_addr";
  }

  return saveJsonFileAtomic("/pages/" + url + ".json", JSON);
}

boolean LOGSModel::load()
{
  const String path = "/config/" + url + ".json";
  const bool stored = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (!stored) { settingsInvalid = false; return false; }
  size_t length = 0;
  const String candidates[] = {path, path + ".bak"};
  for (const String &candidate : candidates) {
    File file = FileFS.open(candidate, "r");
    if (file && file.size() > length) length = file.size();
  }
  const size_t maximum = settingsCapacity(MAX_LOGS_TASK);
  const size_t overhead = JSON_OBJECT_SIZE(5) + JSON_ARRAY_SIZE(MAX_LOGS_TASK) + 512;
  const size_t capacity = length > (maximum - overhead) / 4 ? maximum : overhead + length * 4;
  DynamicJsonDocument root(capacity);
  if (!loadJsonFile(path, root, &recovered)) {
    settingsInvalid = true;
    return false;
  }
  settingsInvalid = applySettings(root, false) != 200;
  return !settingsInvalid;
}

int LOGSModel::applySettings(JsonDocument &root, bool persist)
{
  if (root.overflowed()) return 500;
  if (!root.is<JsonObject>() || (root.containsKey("logs") && !root["logs"].is<JsonArray>()) ||
      root["logs"].size() > MAX_LOGS_TASK)
    return 400;
  const bool canonical = root.containsKey("local_addresses");
  if (canonical && root["local_addresses"] != 1) return 400;
  if (persist && !canonical) return 409;

  SignalAddress nextTime, nextSend;
  String nextScript;
  if (!root.containsKey("apps_script")) {
    nextScript = apps_script;
    if (nextScript.length() != apps_script.length()) return 500;
  }
  const auto readText = [](JsonVariantConst field, String &text) {
    if (field.isNull()) return true;
    JsonString value = field.as<JsonString>();
    if (value.isNull() || value.size() != strlen(value.c_str())) return false;
    text = value.c_str();
    return text.length() == value.size();
  };
  const auto readAddress = [&](const char *key, const SignalAddress &old, SignalAddress &next) {
    if (!root.containsKey(key)) return next.tryCopy(old);
    String value;
    return readText(root[key], value) && next.set(value);
  };
  if (!readAddress("time_addr", time_addr, nextTime) || !readAddress("send_addr", send_addr, nextSend) ||
      !readText(root["apps_script"], nextScript)) return 400;
  if (nextSend == "llog_send") nextSend = "llogs.send";

  struct Row {
    SignalAddress addr;
    String val, file;
    byte time_type, save_type, type, gs;
  };
  const size_t count = root["logs"].size();
  std::unique_ptr<Row[]> next(count ? new (std::nothrow) Row[count] : nullptr);
  if (count && !next) return 500;
  String source;
  for (size_t i = 0; i < count; i++)
  {
    JsonObject row = root["logs"][i].as<JsonObject>();
    if (row.isNull()) return 400;
    Row &setting = next[i];
    source = "";
    if (!readText(row["addr"], source) || !readText(row["val"], setting.val) ||
        !readText(row["file"], setting.file)) return 400;
    if (!canonical && source.length()) {
      // Старый файл содержит код без префикса l, даже если код начинается с l.
      String local = "l" + source;
      if (local.length() != source.length() + 1) return 500;
      source = std::move(local);
    }
    if (source.length() && (SignalAddress::route(source) != SignalAddress::Route::Local ||
        !SignalAddress::valid(source, 192))) return 400;
    if (!setting.addr.set(source)) return 500;
    const char *keys[] = {"time_type", "save_type", "type", "gs"};
    byte *values[] = {&setting.time_type, &setting.save_type, &setting.type, &setting.gs};
    const byte limits[] = {2, 1, 2, 1};
    for (byte k = 0; k < 4; k++) {
      if (!row.containsKey(keys[k])) { *values[k] = 0; continue; }
      if (!row[keys[k]].is<byte>() || row[keys[k]].as<byte>() > limits[k]) return 400;
      *values[k] = row[keys[k]].as<byte>();
    }
  }

  // Старый файл остаётся без изменений до следующего успешного сохранения.
  if (persist && !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered))
    return 500;
  if (persist) recovered = false;
  time_addr = std::move(nextTime);
  send_addr = std::move(nextSend);
  apps_script = std::move(nextScript);
  for (size_t i = 0; i < count; i++) {
    Row &setting = next[i];
    if (i >= count_out || logs_addr[i] != setting.addr || logs_val[i] != setting.val ||
        logs_file_name[i] != setting.file || logs_time_type[i] != setting.time_type ||
        logs_save_type[i] != setting.save_type || log_type[i] != setting.type || log_send_gs[i] != setting.gs)
      logs_prev_val_is_set[i] = false;
    logs_addr[i] = std::move(setting.addr);
    logs_val[i] = std::move(setting.val);
    logs_file_name[i] = std::move(setting.file);
    logs_time_type[i] = setting.time_type;
    logs_save_type[i] = setting.save_type;
    log_type[i] = setting.type;
    log_send_gs[i] = setting.gs;
  }
  for (size_t i = count; i < (size_t)count_out; i++) {
    logs_addr[i].clear();
    logs_val[i] = "";
    logs_file_name[i] = "";
    logs_prev_val[i] = "";
    logs_prev_val_is_set[i] = false;
  }
  count_out = count;
  return 200;
}

void LOGSModel::init()
{
  for (byte i = 0; i < MAX_LOGS_TASK; i++)
  {
    logs_prev_val_is_set[i] = false;
  }
  if (FileFS.mkdir("/logs/"))
  {
    Serial.println("Dir created logs - OK");
  }
  else
  {
    Serial.println("Dir created logs - failed");
  }
}

void LOGSModel::loopSecond()
{
  if (is_loading)
  {
    is_loading--;
    return;
  }
}

String urlencode(String str)
{
  String encodedString = "";
  char c;
  char code0;
  char code1;
  char code2;
  for (int i = 0; i < str.length(); i++)
  {
    c = str.charAt(i);
    if (c == ' ')
    {
      encodedString += '+';
    }
    else if (isalnum(c))
    {
      encodedString += c;
    }
    else
    {
      code1 = (c & 0xf) + '0';
      if ((c & 0xf) > 9)
      {
        code1 = (c & 0xf) - 10 + 'A';
      }
      c = (c >> 4) & 0xf;
      code0 = c + '0';
      if (c > 9)
      {
        code0 = c - 10 + 'A';
      }
      code2 = '\0';
      encodedString += '%';
      encodedString += code0;
      encodedString += code1;
      // encodedString+=code2;
    }
    yield();
  }
  return encodedString;
}

void LOGSModel::httpStart()
{
  http.setReuse(true);
#ifdef ESP32
  http.clearAllCookies();
#endif
}

bool LOGSModel::httpBegin(const String &request)
{
#ifdef ESP8266
  // Создаём индекс только при первой отправке после запуска.
  static BearSSL::CertStore certs;
  static const int count = FileFS.exists("/certs.ar") ?
      certs.initCertStore(FileFS, "/certs.idx", "/certs.ar") : 0;
  if (count <= 0)
  {
    to_debug(2, "Cannot send logs: no trusted certificates in /certs.ar");
    return false;
  }
  static BearSSL::WiFiClientSecure client;
  client.setCertStore(&certs);
  return http.begin(client, request);
#else
  return http.begin(request);
#endif
}

void LOGSModel::httpEnd()
{
#ifdef ESP32
  http.clearAllCookies();
#endif
  http.end();
  http.setReuse(false);
}

bool LOGSModel::sendLog()
{
  if (!wifiIsConnected)
    return false;
  for (byte i = 0; i < count_out; i++)
  {
    if (log_send_gs[i] == 0)
    {
      // Serial.println("skip: " + logs_addr[i]);
      continue;
    }

    httpStart();
    // Serial.println("send: " + logs_addr[i]);
    to_debug(3, "send: " + logs_addr[i]);

    String url_base = "https://script.google.com/macros/s/" + apps_script + "/exec?" +
                      "sheet=" + logs_file_name[i] +
                      "&transaction=" + GetMacAddress();

    // send file to GS
    String path = "/logs/" + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt";
    File tempLog = FileFS.open(path, "r");
    if (!tempLog)
    {
      to_debug(3, "Failed to open file for reading: " + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt");
      httpEnd();
      if (FileFS.exists(path)) return false;
      continue;
    }

    /*
        // send start transaction to GS
        http.begin(url_base + "&function=transaction_start");
        // Serial.println(url_base + "&function=transaction_start");
        to_debug(3, url_base + "&function=transaction_start");
        http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        int httpCode = http.GET();
        if (httpCode == 200)
        {
          String payload = http.getString();
          Serial.println(httpCode);
          // Serial.println(payload);
        }
        else
        {
          // Serial.println("Failed");
          to_debug(2, "Failed save log to GS -0");
          return false;
        }*/
    //
    // send get count transaction to GS
    int skip_lines = 0;
    int tot_cnt = 0;
    if (!httpBegin(url_base + "&function=transaction_status"))
    {
      httpEnd();
      return false;
    }
    // Serial.println(url_base + "&function=transaction_status");
    to_debug(3, url_base + "&function=transaction_status");
    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    int httpCode = http.GET();
    if (httpCode == 200)
    {
      String payload = http.getString();
      payload.trim();
      if (!payload.length())
      {
        httpEnd();
        return false;
      }
      for (size_t k = 0; k < payload.length(); k++)
      {
        int digit = payload[k] - '0';
        if (digit < 0 || digit > 9 || skip_lines > (INT_MAX - digit) / 10)
        {
          httpEnd();
          return false;
        }
        skip_lines = skip_lines * 10 + digit;
      }
      tot_cnt = skip_lines;
      if (skip_lines > 0)
      {
        to_debug(3, "skip lines: " + String(skip_lines));
      }
    }
    else
    {
      to_debug(2, "Failed save log to GS(-4). Response code: " + String(httpCode));
      httpEnd();
      return false;
    }
#ifdef ESP32
    Serial.println("[APP] Free memory: " + String(esp_get_free_heap_size()) + " bytes");
#else
    Serial.println("[APP] Free memory: " + String(ESP.getFreeHeap()) + " bytes");
#endif
    String lines = "";
    byte n = 0; // send file by 10 lines
    while (tempLog.available())
    {
      String line = tempLog.readStringUntil('\n');
      if (line == "")
      {
        continue;
      }
      if (skip_lines > 0)
      {
        skip_lines--;
        continue;
      }
      if (n > 0)
        lines += "\n";
      lines += line;
      tot_cnt++;
      if (++n >= GS_LINE_IN_BATCH or !tempLog.available())
      {
        // Serial.println("URL: " + url_base + "&data=" + urlencode(lines));
        to_debug(3, "URL: " + url_base + "&data=" + urlencode(lines));
        if (!httpBegin(url_base + "&data=" + urlencode(lines)))
        {
          httpEnd();
          return false;
        }
        http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        int httpCode = http.GET();
        if (httpCode == 200)
        {
          String payload = http.getString();
          // Serial.println(httpCode);
          // Serial.println(payload);
          if (payload == "ok")
          {

            to_debug(2, "send log to GS - " + String(httpCode));
          }
          else
          {
            to_debug(2, "Failed save log to GS(-2). Response: " + String(payload));
            httpEnd();
            return false;
          }
        }
        else
        {
          to_debug(2, "Failed save log to GS(-1): " + String(httpCode));
          httpEnd();
          return false;
        }
        httpEnd();
        lines = "";
        n = 0;
      }
    }
    tempLog.close();
    if (skip_lines || n)
    {
      httpEnd();
      return false;
    }

    {
      // close transaction
      if (!httpBegin(url_base + "&function=transaction_end&count=" + String(tot_cnt)))
      {
        httpEnd();
        return false;
      }
      // Serial.println(url_base + "&function=transaction_end&count=" + String(tot_cnt));
      to_debug(3, url_base + "&function=transaction_end&count=" + String(tot_cnt));
      http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
      int httpCode = http.GET();
      if (httpCode == 200)
      {
        String payload = http.getString();
        to_debug(2, "send log to GS - " + payload);
        // Serial.println(payload);
        if (payload == "ok")
        {
          to_debug(2, "remove file: " + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt");
          if (!FileFS.remove(path))
          {
            httpEnd();
            return false;
          }
        }
        else
        {
          httpEnd();
          return false;
        }
      }
      else
      {
        to_debug(2, "Failed save log to GS -1");
        httpEnd();
        return false;
      }
      httpEnd();
    }
  }
  return true;
}

int LOGSModel::updateSettings()
{
  const char *headers[] = {"url", "local_addresses", "time_addr", "apps_script", "send_addr"};
  const char *columns[] = {"out", "out_val", "out_time_type", "out_save_type", "out_file_name", "out_type", "out_gs"};
  const char *arrayColumns[] = {"out[]", "out_val[]", "out_time_type[]", "out_save_type[]", "out_file_name[]", "out_type[]", "out_gs[]"};
  const char *keys[] = {"addr", "val", "time_type", "save_type", "file", "type", "gs"};
  const byte limits[] = {0, 0, 2, 1, 0, 2, 1};
  const auto columnIndex = [&](const String &key) -> int {
    if (key == "out_send_gs[]") return 6;
    for (byte j = 0; j < 7; j++)
      if (key == columns[j] || key == arrayColumns[j]) return j;
    return -1;
  };

  byte seen = 0;
  size_t counts[7] = {};
  size_t textSize = 0;
  for (int i = 0; i < server.args(); i++) {
    String key = server.argName(i);
    String value = server.arg(i);
    const int column = columnIndex(key);
    if (column >= 0) {
      if (++counts[column] > MAX_LOGS_TASK) return 400;
      if (column == 2 || column == 3 || column == 5 || column == 6) {
        byte number;
        if (!parseByteField(value, 0, value.length(), limits[column], number)) return 400;
        continue;
      }
    } else {
      byte header = 0;
      for (; header < 5; header++) if (key == headers[header]) break;
      if (header == 5 || (seen & (1 << header))) return 400;
      seen |= 1 << header;
      if (header == 0 && value != url) return 400;
      if (header == 1 && value != "1") return 409;
    }
    if (value.length() >= settingsTextCapacity - textSize) return 400;
    textSize += value.length() + 1;
  }
  if (!(seen & 2)) return 409;
  if (seen != 31) return 400;
  for (byte j = 1; j < 7; j++) if (counts[j] != counts[0]) return 400;

  DynamicJsonDocument root(settingsCapacity(counts[0], textSize + 128));
  root["local_addresses"] = 1;
  for (byte j = 2; j < 5; j++)
    if (!root[headers[j]].set(server.arg(headers[j]))) return 500;
  JsonArray rows = root.createNestedArray("logs");
  for (size_t i = 0; i < counts[0]; i++) rows.createNestedObject();
  size_t index[7] = {};
  for (int i = 0; i < server.args(); i++) {
    const int column = columnIndex(server.argName(i));
    if (column < 0) continue;
    String value = server.arg(i);
    JsonObject row = rows[index[column]++].as<JsonObject>();
    if (column == 2 || column == 3 || column == 5 || column == 6) {
      byte number;
      if (!parseByteField(value, 0, value.length(), limits[column], number)) return 400;
      if (!row[keys[column]].set(number)) return 500;
    } else if (!row[keys[column]].set(value)) return 500;
  }
  if (root.overflowed()) return 500;
  return applySettings(root, true);
}

bool LOGSModel::config_http(String url_)
{
  if (url_ == "/" + url + "/send_gs")
  {
    if (server.method() != HTTP_POST) server.send(405, "text/plain", "POST required");
    else if (sendLog()) server.send(200, "text/html", "ok");
    else server.send(503, "text/plain", "Log delivery failed");
    return true;
  }

  if (url_ != "/" + url)
    return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored LOGS settings.\"}");
    return true;
  }
  const bool post = server.method() == HTTP_POST;
  if (post) {
    const int status = updateSettings();
    if (status != 200) {
      server.send(status, "application/json", status == 409 ?
          "{\"err\":\"Reload LOGS form.\"}" : "{\"err\":\"Data updated error.\"}");
      return true;
    }
  } else if (server.method() != HTTP_GET) {
    server.send(405, "text/plain", "GET or POST required");
    return true;
  }

  DynamicJsonDocument root(JSON_OBJECT_SIZE(16) + 7 * JSON_ARRAY_SIZE(count_out) + settingsTextCapacity);
  if (post) root["msg"] = "Data updated.";
  root["local_addresses"] = 1;

  JsonArray out_files = root.createNestedArray("files");
#ifdef ESP32
  File dir = FileFS.open("/logs/");
#else
  Dir dir = FileFS.openDir("/logs/");
#endif
  while_dir()
  {
    getEntry;
    out_files.add("/logs/" + String(dir_name()));
#ifdef ESP32
    file = dir.openNextFile();
#endif
  }
#ifdef ESP32
  dir.close();
#endif

  root["time_addr"] = time_addr;
  root["apps_script"] = apps_script;
  root["send_addr"] = send_addr;

  JsonArray out_ = root.createNestedArray("out");
  JsonArray out_val = root.createNestedArray("out_val");
  JsonArray out_time_type = root.createNestedArray("out_time_type");
  JsonArray out_save_type = root.createNestedArray("out_save_type");
  JsonArray out_file_name = root.createNestedArray("out_file_name");
  JsonArray out_type = root.createNestedArray("out_type");
  JsonArray out_send_gs = root.createNestedArray("out_gs");

  for (byte i = 0; i < count_out; i++)
  {
    out_.add(logs_addr[i]);
    out_val.add(logs_val[i]);
    out_time_type.add(logs_time_type[i]);
    out_save_type.add(logs_save_type[i]);
    out_file_name.add(logs_file_name[i]);
    out_type.add(log_type[i]);
    out_send_gs.add(log_send_gs[i]);
  }

  root["url"] = url;
  String out;
  if (root.overflowed() || serializeJson(root, out) != measureJson(root)) {
    // POST already saved the settings. Do not report that the write failed.
    if (post) server.send(200, "application/json", "{\"msg\":\"Data updated. Reload LOGS form for readback.\"}");
    else server.send(507, "application/json", "{\"err\":\"LOGS settings response too large.\"}");
    return true;
  }

  server.send(200, "text/html", out);
  return true;
}

String LOGSModel::valStr()
{
  String out = "{\"title\":\"" + name + "\",\"href\":\"/#" + url + "\"";
  // JsonObject data = root.createNestedObject();
  // data["title"] = name;
  // data["href"] = "/#" + url;

  return out + addFileList() + "}";
}

String LOGSModel::addFileList()
{
  String out = ",\"type\":\"file_list\",\"values\":[";
  // data["type"] = "file_list";
  bool is_first = true;
  // JsonArray out_files = data.createNestedArray("values");
#ifdef ESP32
  File dir = FileFS.open("/logs/");
#else
  Dir dir = FileFS.openDir("/logs/");
#endif
  while_dir()
  {
    getEntry;
    if (!is_first)
      out += ",";
    is_first = false;
    // out_files.add("/logs/" + String(dir_name()));
    out += "\"/logs/" + String(dir_name()) + "\"";
#ifdef ESP32
    file = dir.openNextFile();
#endif
  }
#ifdef ESP32
  dir.close();
#endif
  out += "]";
  return out;
}

void LOGSModel::save_log(byte i, String addr, String val)
{
  if (is_loading)
    return;

  if (logs_val[i] == "" or logs_val[i] == val)
  {
    if ((logs_time_type[i] == 0 or logs_time_type[i] == 2) and t_time == "")
      return;

    if (logs_save_type[i] == 1 and logs_prev_val_is_set[i] and logs_prev_val[i] == val)
      return;
    File tempLog = FileFS.open("/logs/" + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt", "a");
    if (!tempLog) return;
    byte n = 0;
    if (logs_time_type[i] == 1 or logs_time_type[i] == 2)
    {
      n++;
      tempLog.print(millis());
    }
    if (logs_time_type[i] == 0 or logs_time_type[i] == 2)
    {
      n++;
      if (n > 1)
        tempLog.print(",\t");
      tempLog.print(t_time);
    } 

    if (log_type[i] == 0 or log_type[i] == 2)
    {
      n++;
      if (n > 1)
        tempLog.print(",\t");
      tempLog.print(addr);
    }
    if (log_type[i] == 0 or log_type[i] == 1)
    {
      n++;
      if (n > 1)
        tempLog.print(",\t");
      tempLog.print(val);
    }
    if (tempLog.println() && !tempLog.getWriteError())
    {
      logs_prev_val[i] = val;
      logs_prev_val_is_set[i] = true;
    }
    tempLog.close();
  }
}

void LOGSModel::dataIn(const String &addr, const String &val, const String &addr08, byte j)
{
  for (byte i = 0; i < count_out; i++)
  {
    if (!logs_addr[i].empty() && logs_addr[i].matches(addr08))
    {
      save_log(i, addr, val);
    }
  }
}

void LOGSModel::dataIn(const String &addr, const String &val)
{
  if (addr == time_addr)
  {
    t_time = val;
    return;
  }

  if (addr == send_addr)
  {
    sendLog();
    return;
  }

  for (byte i = 0; i < count_out; i++)
  {
    if (!logs_addr[i].empty() && logs_addr[i].matches(addr))
    {
      save_log(i, addr, val);
    }
  }
}

void LOGSModel_init()
{
  addModel(new LOGSModel());
}
