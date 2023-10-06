class LOGSModel : public BaseModule
{
public:
  LOGSModel();
  void loop();
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String, String, byte);
  void dataIn(String, String);

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save();
  void save_log(byte, String, String);

  String baseJson = "/pages_base/blank.json";

  String t_time = "";

  int count_out = 0;
  String time_addr = "lclock.datetime";
  String logs_addr[MAX_LOGS_TASK];
  String logs_val[MAX_LOGS_TASK];
  byte logs_time_type[MAX_LOGS_TASK];
  String logs_file_name[MAX_LOGS_TASK];
  byte log_type[MAX_LOGS_TASK];

  byte is_loading = 50;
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
  count_out = root["logs"].size();
  for (byte k = 0; k < count_out; k++)
  {
    loadStr(logs_addr[k], "addr", root["logs"][k]);
    loadStr(logs_val[k], "val", root["logs"][k]);
    loadInt(logs_time_type[k], "time_type", root["logs"][k]);
    loadStr(logs_file_name[k], "file", root["logs"][k]);
    loadInt(log_type[k], "type", root["logs"][k]);
  }
  return true;
}

bool LOGSModel::save()
{
  DynamicJsonDocument root(2048);

  varToDict(time_addr, "time_addr", root);

  JsonArray out_var = root.createNestedArray("logs");
  for (byte i = 0; i < count_out; i++)
  {
    JsonObject vals = out_var.createNestedObject();

    varToDict(logs_addr[i], "addr", vals);
    varToDict(logs_val[i], "val", vals);
    varToDict(logs_time_type[i], "time_type", vals);
    varToDict(logs_file_name[i], "file", vals);
    varToDict(log_type[i], "type", vals);
  }

  trySave("LOGS save config", "/config/" + url + ".json", root);
  return true;
}

void LOGSModel::init()
{
  if (FileFS.mkdir("/logs/"))
  {
    Serial.println("Dir created logs - OK");
  }
  else
  {
    Serial.println("Dir created logs - failed");
  }
}

void LOGSModel::loop()
{
  if (is_loading)
    is_loading--;
}

bool LOGSModel::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(4096);

  if (server.hasArg("url"))
  {
    time_addr = server.arg("time_addr");
    String value_t;
    String name_t;

    count_out = 0;
    byte ch_i0 = 0;
    byte ch_i1 = 0;
    byte ch_i2 = 0;
    byte ch_i3 = 0;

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

  JsonArray out_ = root.createNestedArray("out");
  JsonArray out_val = root.createNestedArray("out_val");
  JsonArray out_time_type = root.createNestedArray("out_time_type");
  JsonArray out_file_name = root.createNestedArray("out_file_name");
  JsonArray out_type = root.createNestedArray("out_type");

  for (byte i = 0; i < count_out; i++)
  {
    out_.add(logs_addr[i]);
    out_val.add(logs_val[i]);
    out_time_type.add(logs_time_type[i]);
    out_file_name.add(logs_file_name[i]);
    out_type.add(log_type[i]);
  }

  root["url"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void LOGSModel::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["type"] = "file_list";

  JsonArray out_files = data.createNestedArray("values");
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
}

void LOGSModel::save_log(byte i, String addr, String val)
{
  if (is_loading)
    return;

  if (logs_val[i] == "" or logs_val[i] == val)
  {
    if ((logs_time_type[i] == 0 or logs_time_type[i] == 2) and t_time == "")
      return;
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