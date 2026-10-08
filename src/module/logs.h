
/**
 * logs module.  In-RAM/FS log of local variable changes.
 *
 * Dependencies: ESP32, GS_LINE_IN_BATCH
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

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
  void dataIn(String, String, String, byte);
  void dataIn(String, String);

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save();
  void save_log(byte, String, String);
  void sendLog();
  void send_file();
  void httpStart();
  void httpEnd();
  String addFileList();

  String baseJson = "/pages_base/blank.json";

  String t_time = "";

  int count_out = 0;
  String time_addr = "lclock.datetime";
  String apps_script = "";
  String send_addr = "llog_send";
  String logs_addr[MAX_LOGS_TASK];
  String logs_val[MAX_LOGS_TASK];
  String logs_prev_val[MAX_LOGS_TASK];
  bool logs_prev_val_is_set[MAX_LOGS_TASK];
  byte logs_time_type[MAX_LOGS_TASK];
  byte logs_save_type[MAX_LOGS_TASK];
  String logs_file_name[MAX_LOGS_TASK];
  byte log_type[MAX_LOGS_TASK];
  byte log_send_gs[MAX_LOGS_TASK];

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

  JsonObject types = JSON.createNestedObject("types");
  {
    JsonArray item_type = types.createNestedArray("log_param");
    {
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "local_addr";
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
    item["type"] = "addr_in";
    item["title"] = "time_addr";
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
    item["type"] = "addr_in";
    item["title"] = "addr to start save logs to google sheet";
    item["name"] = "send_addr";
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

boolean LOGSModel::load()
{
  tryLoad("LOGS load config", "/config/" + url + ".json", root, 3064);

  loadStr(time_addr, "time_addr", root);
  loadStr(apps_script, "apps_script", root);
  loadStr(send_addr, "send_addr", root);
  count_out = root["logs"].size();
  for (byte k = 0; k < count_out; k++)
  {
    loadStr(logs_addr[k], "addr", root["logs"][k]);
    loadStr(logs_val[k], "val", root["logs"][k]);
    loadInt(logs_time_type[k], "time_type", root["logs"][k]);
    loadInt(logs_save_type[k], "save_type", root["logs"][k]);
    loadStr(logs_file_name[k], "file", root["logs"][k]);
    loadInt(log_type[k], "type", root["logs"][k]);
    loadInt(log_send_gs[k], "gs", root["logs"][k]);
  }
  return true;
}

bool LOGSModel::save()
{
  DynamicJsonDocument root(2048);

  varToDict(time_addr, "time_addr", root);
  varToDict(apps_script, "apps_script", root);
  varToDict(send_addr, "send_addr", root);

  JsonArray out_var = root.createNestedArray("logs");
  for (byte i = 0; i < count_out; i++)
  {
    JsonObject vals = out_var.createNestedObject();

    varToDict(logs_addr[i], "addr", vals);
    varToDict(logs_val[i], "val", vals);
    varToDict(logs_time_type[i], "time_type", vals);
    varToDict(logs_save_type[i], "save_type", vals);
    varToDict(logs_file_name[i], "file", vals);
    varToDict(log_type[i], "type", vals);
    varToDict(log_send_gs[i] ? 1 : 0, "gs", vals);
  }

  trySave("LOGS save config", "/config/" + url + ".json", root);
  return true;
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
  http.clearAllCookies();
}

void LOGSModel::httpEnd()
{
  http.clearAllCookies();
  http.end();
  http.setReuse(false);
}

void LOGSModel::sendLog()
{
  if (!wifiIsConnected)
    return;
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
    File tempLog = FileFS.open("/logs/" + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt", "r");
    if (!tempLog)
    {
      to_debug(3, "Failed to open file for reading: " + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt");
      // Serial.print("Failed to open file for reading: ");
      // Serial.println("/logs/" + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt");
      continue;
    }

    /*
        // send start transaction to GS
        http.begin(url_base + "&function=transaction_start");
        // Serial.println(url_base + "&function=transaction_start");
        to_debug(3, url_base + "&function=transaction_start");
        http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        int httpCode = http.GET();
        if (httpCode > 0)
        {
          String payload = http.getString();
          Serial.println(httpCode);
          // Serial.println(payload);
        }
        else
        {
          // Serial.println("Failed");
          to_debug(2, "Failed save log to GS -0");
          return;
        }*/
    //
    // send get count transaction to GS
    int skip_lines = 0;
    int tot_cnt = 0;
    http.begin(url_base + "&function=transaction_status");
    // Serial.println(url_base + "&function=transaction_status");
    to_debug(3, url_base + "&function=transaction_status");
    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    int httpCode = http.GET();
    if (httpCode == 200)
    {
      String payload = http.getString();
      skip_lines = StringToInt(payload);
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
      return;
    }
    Serial.println("[APP] Free memory: " + String(esp_get_free_heap_size()) + " bytes");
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
      if (n >= GS_LINE_IN_BATCH or !tempLog.available())
      {
        // Serial.println("URL: " + url_base + "&data=" + urlencode(lines));
        to_debug(3, "URL: " + url_base + "&data=" + urlencode(lines));
        http.begin((url_base + "&data=" + urlencode(lines)).c_str());
        http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        int httpCode = http.GET();
        if (httpCode > 0)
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
            return;
          }
        }
        else
        {
          to_debug(2, "Failed save log to GS(-1): " + String(httpCode));
          httpEnd();
          return;
        }
        httpEnd();
        lines = "";
        n = 0;
      }
      else
      {
        n++;
      }
    }
    tempLog.close();

    {
      // close transaction
      http.begin(url_base + "&function=transaction_end&count=" + String(tot_cnt));
      // Serial.println(url_base + "&function=transaction_end&count=" + String(tot_cnt));
      to_debug(3, url_base + "&function=transaction_end&count=" + String(tot_cnt));
      http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
      int httpCode = http.GET();
      if (httpCode > 0)
      {
        String payload = http.getString();
        to_debug(2, "send log to GS - " + payload);
        // Serial.println(payload);
        if (payload == "ok")
        {
          to_debug(2, "remove file: " + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt");
          FileFS.remove("/logs/" + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt");
        }
      }
      else
      {
        to_debug(2, "Failed save log to GS -1");
        httpEnd();
        return;
      }
      httpEnd();
    }
  }
}

bool LOGSModel::config_http(String url_)
{
  if (url_ == "/" + url + "/send_gs")
  {
    sendLog();
    server.send(200, "text/html", "ok");
    return true;
  }

  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(4096);

  if (server.hasArg("url"))
  {
    time_addr = server.arg("time_addr");
    apps_script = server.arg("apps_script");
    send_addr = server.arg("send_addr");
    String value_t;
    String name_t;

    count_out = 0;
    byte ch_i0 = 0;
    byte ch_i1 = 0;
    byte ch_i2 = 0;
    byte ch_i3 = 0;
    byte ch_i4 = 0;
    byte ch_i5 = 0;

    for (byte i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);

      if (name_t == "out" || name_t == "out[]")
      {
        logs_addr[count_out] = value_t;
        count_out++;
        continue;
      }
      if (name_t == "out_val" || name_t == "out_val[]")
      {
        logs_val[ch_i0] = value_t;
        ch_i0++;
        continue;
      }
      if (name_t == "out_time_type" || name_t == "out_time_type[]")
      {
        logs_time_type[ch_i1] = StringToInt(value_t);
        ch_i1++;
        continue;
      }
      if (name_t == "out_save_type" || name_t == "out_save_type[]")
      {
        logs_save_type[ch_i5] = StringToInt(value_t);
        ch_i5++;
        continue;
      }
      if (name_t == "out_file_name" || name_t == "out_file_name[]")
      {
        logs_file_name[ch_i2] = value_t;
        ch_i2++;
        continue;
      }
      if (name_t == "out_type" || name_t == "out_type[]")
      {
        log_type[ch_i3] = StringToInt(value_t);
        ch_i3++;
        continue;
      }
      if (name_t == "out_gs" || name_t == "out_send_gs[]")
      {
        log_send_gs[ch_i4] = StringToInt(value_t);
        ch_i4++;
        continue;
      }
    }

    if (!save())
    {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
      init();
    }
    else
    {
      root["msg"] = "Data updated.";
    }
  }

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
  dir.close();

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
  serializeJson(root, out);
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
  dir.close();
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
    logs_prev_val[i] = val;
    logs_prev_val_is_set[i] = true;

    File tempLog = FileFS.open("/logs/" + (logs_file_name[i] == "" ? url : logs_file_name[i]) + ".txt", "a");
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
    if (log_type[i] == 0 or log_type[i] == 2)
    {
      n++;
      if (n > 1)
        tempLog.print(",\t");
      tempLog.print(val);
    }
    tempLog.println();
    tempLog.close();
  }
}

void LOGSModel::dataIn(String addr, String val, String addr08, byte j)
{
  for (byte i = 0; i < count_out; i++)
  {
    if ("l" + logs_addr[i] == addr08)
    {
      save_log(i, addr, val);
    }
  }
}

void LOGSModel::dataIn(String addr, String val)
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
    if ("l" + logs_addr[i] == addr)
    {
      save_log(i, addr, val);
    }
  }
}

void LOGSModel_init()
{
  addModel(new LOGSModel());
}