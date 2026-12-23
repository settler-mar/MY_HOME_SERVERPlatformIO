
/**
 * resender module.  Forwards messages between addresses with conditions / logic.
 *
 * Parameters:
 *   RESENDER_DEFAULT_CONFIG      — enables this module (required)
 *   RESENDER_OUTPUTS             — transport-neutral metadata for computed
 *                                   outputs: {topic, name, unit, device_class}.
 *                                   Each entry is exposed via the generic
 *                                   EntityRegistry; bridges (HA Discovery,
 *                                   future REST) pick it up on their own.
 *
 * Dependencies: EntityRegistry (via entityExpose)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <base/delaySend.h>
#include <module/reSender/base.h>

// MQTT can re-enter a rule via a local publication on the other task.
#if defined(ESP32) && defined(TWO_CORE)
static StaticSemaphore_t ruleMutexStorage;
static SemaphoreHandle_t ruleMutex = xSemaphoreCreateRecursiveMutexStatic(&ruleMutexStorage);
struct RuleLock {
  RuleLock() { xSemaphoreTakeRecursive(ruleMutex, portMAX_DELAY); }
  ~RuleLock() { xSemaphoreGiveRecursive(ruleMutex); }
};
#else
struct RuleLock {};
#endif

class ReSender : public BaseModule {
public:
  ReSender(int, String);
  bool json(String url);
  bool config_http(String url);
  void dataIn(String addr, String val_s);
  void loop();
  void val(JsonDocument& root);
  bool socketValuesPage(JsonDocument& root, size_t page) override {
    RuleLock lock;
    ReSenderMod* rule = model;
    while (rule && page) {
      rule = rule->next();
      --page;
    }
    if (!rule)
      return false;
    if (rule->enabled())
      rule->appendVal(root);
    return true;
  }
  void haDiscovery(bool remove);

private:
  void configJson();
  void load();
  bool save(ReSenderMod* selected = nullptr, const char* replacement = nullptr);
  bool saveRules(const String& configs);
  bool init(JsonArray& root, const String* configs = nullptr);
  bool canReplaceGroup(bool& wrapped);
  bool config_http_root();
#ifdef ESP32
  bool config_http_editor();
#endif
#ifdef RESENDER_DEFAULT_EXTRA_RULE
  bool addDefaultRule(JsonArray configs);
#endif
  ReSenderMod* model = nullptr;

};

ReSender::ReSender(int i, String name_) {
  name = name_;
  url = "rewriter-" + String(i);

  configJson();
  load();
}

bool ReSender::init(JsonArray& root, const String* configs) {
  if (configs)
    for (ReSenderMod* rule = model; rule; rule = rule->next())
      if (rule->paused() || rule->locked()) return false;
  std::unique_ptr<ReSenderMod> prepared;
  ReSenderMod* last = nullptr;
  byte i = 0;
  for (JsonVariant param : root) {
    String addr = param["addr"].as<String>();
    ReSenderMod* res;
    CaseReSenderModule;
    if (!res)
      return false;
    if (last)
      last->next(res);
    else
      prepared.reset(res);
    last = res;
    String link = url + "-" + String(res->getType()) + ":id=" + String(i);
    res->setUrl(link);
    String params;
    if (param["param"].is<const char*>())
      params = param["param"].as<String>();
    else
      serializeJson(param["param"], params);
    if (configs) {
      const size_t length = param["param"].is<const char*>() ?
          param["param"].as<JsonString>().size() : measureJson(param["param"]);
      if (link.length() != url.length() + 5 + String(res->getType()).length() + String(i).length() ||
          addr.length() != param["addr"].as<JsonString>().size() || params.length() != length ||
          !res->setParams(params) || !res->ready(addr, link))
        return false;
    } else
      res->loadParams(std::move(params));
    i++;
  }
  // Keep the running rules and their timer state until the replacement is complete.
  if (configs && (i != root.size() || !saveRules(*configs)))
    return false;
  ReSenderMod* old = model;
  model = prepared.release();
  delete old;
  for (ReSenderMod* rule = model; rule; rule = rule->next())
    rule->activate();
  return true;
}

void ReSender::loop() {
  RuleLock lock;
  ReSenderLoop(model);
}

#ifdef RESENDER_DEFAULT_EXTRA_RULE
bool ReSender::addDefaultRule(JsonArray configs) {
  if (url != "rewriter-0" || configs.isNull())
    return false;

  DynamicJsonDocument rule(512);
  if (deserializeJson(rule, RESENDER_DEFAULT_EXTRA_RULE))
    return false;
  const int type = rule["type"];
  const String source = rule["addr"].as<String>();
  const String output = rule["param"]["addr_out"].as<String>();
  const String unit = rule["param"]["unit"].as<String>();
  DynamicJsonDocument saved(2048);
  for (JsonObject entry : configs) {
    JsonVariantConst param = entry["param"];
    if (param.is<const char*>()) {
      if (deserializeJson(saved, param.as<const char*>()))
        continue;
      param = saved.as<JsonVariantConst>();
    }
    if (param["addr_out"].as<String>() == output ||
        (entry["type"].as<int>() == type && entry["addr"].as<String>() == source &&
         param["unit"].as<String>() == unit))
      return false;
  }
  const size_t count = configs.size();
  if (configs.add(rule.as<JsonVariantConst>()))
    return true;
  if (configs.size() > count)
    configs.remove(count);
  return false;
}
#endif

void ReSender::load() {
  DynamicJsonDocument root(10000);
  const String path = "/config/" + url + ".json";

  if (!loadJsonFile(path, root)) {
#ifdef RESENDER_DEFAULT_CONFIG
    if (url == "rewriter-0" && !FileFS.exists(path) && !FileFS.exists(path + ".bak")) {
      deserializeJson(root, RESENDER_DEFAULT_CONFIG);
      JsonArray defaults = root.as<JsonArray>();
#ifdef RESENDER_DEFAULT_EXTRA_RULE
      addDefaultRule(defaults);
#endif
      if (!defaults.isNull())
        init(defaults);
      return;
    }
#endif
    to_debug(3, "Failed to open RESENDER config file for reding");
    return;
  }

  JsonArray r = root.is<JsonArray>() ? root.as<JsonArray>() : root["configs"].as<JsonArray>();
#ifdef RESENDER_DEFAULT_EXTRA_RULE
  if (addDefaultRule(r) && !saveJsonFileAtomic(path, root, StorageRules))
    to_debug(3, "Failed to save new ReSender rule", url);
#endif
  init(r);
}

bool ReSender::save(ReSenderMod* selected, const char* replacement) {
  // The compiled defaults may not have a file yet.
  DynamicJsonDocument roots(5000);
  JsonArray root = roots.createNestedArray("configs");
  byte j = 0;
  ReSenderMod* res = model;
  while (res) {
    JsonObject param = root.createNestedObject();
    String settings = res == selected ? String(replacement) : res->getParams();
    if (settings == "" || (res == selected && settings.length() != strlen(replacement)))
      return false;
    param["param"] = settings;
    param["type"] = res->getType();
    param["addr"] = res->getAddr();
    res = res->next();
    j++;
  }
  if (roots.overflowed() || root.isNull())
    return false;

  String configs;
  serializeJson(root, configs);
  return configs.length() == measureJson(root) && saveRules(configs);
}

bool ReSender::saveRules(const String& configs) {
  StorageWrite stats(StorageRules);
  const String path = "/config/" + url + ".json";
  const String temp = path + ".tmp";
  if (path.length() != url.length() + sizeof("/config/.json") - 1 || temp.length() != path.length() + 4 || configs.length() < 2)
    return false;

  auto matches = [&](const String& fileName) {
    File file = FileFS.open(fileName, "r");
    if (!file || file.size() != configs.length())
      return false;
    char buffer[128];
    for (size_t offset = 0; offset < configs.length(); offset += sizeof(buffer)) {
      size_t count = configs.length() - offset;
      if (count > sizeof(buffer))
        count = sizeof(buffer);
      if (file.readBytes(buffer, count) != count || memcmp(buffer, configs.c_str() + offset, count))
        return false;
    }
    return true;
  };

  if (matches(path)) {
    stats.skip();
    return true;
  }

  File file = FileFS.open(temp, "w");
  if (!file)
    return false;
  size_t written = file.write((const uint8_t*)configs.c_str(), configs.length());
  file.close();
  stats.bytes(written, configs.length());
  // LittleFS replaces the old file in one rename. Never unlink it first.
  if (written == configs.length() && matches(temp)) {
    stats.renameAttempt();
    if (FileFS.rename(temp, path)) {
      stats.success();
      return true;
    }
  }
  FileFS.remove(temp);
  return false;
}

bool ReSender::json(String url_) {
  if (!url_.startsWith("/pages/" + url + "-") || !url_.endsWith(".json"))
    return false;

  String suffix = url_.substring(url.length() + 8, url_.length() - 5);
  size_t pth = StringToInt(suffix);
  const String NAME_[] = ReSenderModName;
  const String BASE_PATH_[] = ReSenderModConfig;
  if (pth < 1 || pth > COUNT(BASE_PATH_) || pth > COUNT(NAME_) || String(pth) != suffix)
    return false;

  DynamicJsonDocument JSON(8000);

  File configFile = FileFS.open("/pages_base/rw/" + BASE_PATH_[pth-1] + ".json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return false;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  if (configFile.readBytes(buf.get(), size) != size || deserializeJson(JSON, buf.get(), size))
    return false;
  configFile.close();

  DynamicJsonDocument data(2048);
  configFile = FileFS.open("/pages_base/rw/data.json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return false;
  }

  size = configFile.size();
  std::unique_ptr<char[]> buf2(new char[size]);
  if (configFile.readBytes(buf2.get(), size) != size || deserializeJson(data, buf2.get(), size))
    return false;
  configFile.close();

  JSON["title"] = NAME_[pth-1];
  JSON["url"] = "/" + url + "-" + pth;

  setMaxListLen(JSON, maxLineCount);

  if (JSON.containsKey("data")) {
    for (byte i = 0; i < JSON["data"].size(); i++) {
      if (!data.add(JSON["data"][i]))
        return false;
    }
  }
  JSON["data"] = data;
  if (JSON.overflowed())
    return false;

  /*{
    File configFile = FileFS.open(url_, "w");
    if (!configFile){
      to_debug(3, "Failed to open JSON file for writing");
      return false;
    }  serializeJson(JSON, configFile);
    configFile.close();
  }*/

    String out;
    serializeJson(JSON, out);
    server.send(200, "text/html", out);
    return true;
    //return handleFileRead(url_);
}

bool ReSender::config_http(String url_) {
  if (!url_.startsWith("/" + url))
    return false;
  

  RuleLock lock;
  if (url_ == "/" + url)
    return config_http_root();

  if (!server.hasArg("id"))
    return false;

  if (!url_.startsWith("/" + url + "-"))
    return false;
  const String typeText = url_.substring(url.length() + 2);
  const String idText = server.arg("id");
  auto validNumber = [](const String& value) {
    if (!value.length() || value.length() > 3)
      return false;
    for (size_t i = 0; i < value.length(); i++)
      if (!isDigit(value[i]))
        return false;
    return value.toInt() <= 255;
  };
  if (!validNumber(idText) || !validNumber(typeText) ||
      (server.hasArg("type") && server.arg("type") != typeText)) {
    server.send(400, "application/json", "{\"err\":\"Invalid rule address.\"}");
    return true;
  }
  byte type = typeText.toInt();
  byte j = 0;
  ReSenderMod* res = model;
  byte id = idText.toInt();

  while (res && id > j) {
    res = res->next();
    j++;
  }

  if (!res || id != j || res->getType() != type)
    return false;

  if (server.hasArg("pause_s") || server.hasArg("pause_status")) {
    if (server.hasArg("pause_s")) {
      String text = server.arg("pause_s");
      long seconds = text.toInt();
      if (server.args() != 2 || server.method() != HTTP_POST || text != String(seconds) || seconds < -1 || seconds > 86400) {
        server.send(400, "application/json", "{\"err\":\"Invalid pause.\"}");
        return true;
      }
      if (res->busy() || res->disabled() || !res->enabled()) {
        server.send(409, "application/json", "{\"err\":\"Rule unavailable.\"}");
        return true;
      }
      if (seconds || res->paused()) res->pause((uint32_t)seconds);
    }
    server.send(200, "application/json", String("{\"pause_s\":") +
        (res->remaining() == UINT32_MAX ? String("-1") : String((int)res->remaining())) +
        ",\"disabled\":" + String((int)res->disabled()) + "}");
    return true;
  }
  if (server.hasArg("type")) {
    if (res->locked() || res->paused()) {
      server.send(409, "application/json", "{\"err\":\"Rule busy.\"}");
      return true;
    }
    to_debug(3, "resender","new config");
    const String path = "/config/" + url + ".json";
    if (path.length() != url.length() + sizeof("/config/.json") - 1) {
      server.send(503, "application/json", "{\"err\":\"Low memory.\"}");
      return true;
    }
    const bool stored = FileFS.exists(path) || FileFS.exists(path + ".bak");
    DynamicJsonDocument saved(stored ? 10000 : 0);
    DynamicJsonDocument params(5000);
    JsonObject row;
    if (stored) {
      // Keep neighbouring rules and extension fields that the form does not expose.
      File primary = FileFS.open(path, "r");
      if (primary && !deserializeJson(saved, primary)) {
        JsonArray rows = saved.is<JsonArray>() ? saved.as<JsonArray>() : saved["configs"].as<JsonArray>();
        row = rows[id];
      }
      if (primary) primary.close();
      if (row.isNull() || row["type"] != type || row["addr"] != res->getAddr()) {
        server.send(409, "application/json", "{\"err\":\"Rule list changed.\"}");
        return true;
      }
      if (row["param"].is<JsonObject>()) {
        if (!params.set(row["param"])) {
          server.send(503, "application/json", "{\"err\":\"Low memory.\"}");
          return true;
        }
      } else if (row["param"].is<const char*>()) {
        const char* raw = row["param"];
        if (*raw && (deserializeJson(params, raw) || !params.is<JsonObject>())) {
          server.send(409, "application/json", "{\"err\":\"Cannot read saved parameters.\"}");
          return true;
        }
      } else if (!row["param"].isNull()) {
        server.send(409, "application/json", "{\"err\":\"Unsupported saved parameters.\"}");
        return true;
      }
      // An empty list is submitted without array fields.
      JsonObject old = params.as<JsonObject>();
      for (auto it = old.begin(); it != old.end();) {
        auto current = it;
        ++it;
        if (res->isArrParam(current->key().c_str()))
          old.remove(current);
      }
    }
    for (int i = 0; i < server.args(); i++) {
      String value_t = server.arg(i);
      String name_t = server.argName(i);
      if (name_t == "plain" || name_t == "type" || name_t == "id" || name_t == "href" || name_t == "back")
        continue;
      name_t.replace("[]", "");

      if (name_t == "disabled" || name_t == "fresh_ms" || name_t == "min_on_ms" ||
          name_t == "min_off_ms" || name_t == "max_on_ms" || name_t == "starts_hour" ||
          name_t == "wait_ms" || name_t == "timeout_ms" ||
          ((type == 15 || type == 16) && (name_t == "interval_ms" || name_t == "operation" || res->isFloatParam(name_t)))) {
        char *end;
        double number = strtod(value_t.c_str(), &end);
        if (end == value_t.c_str() || *end || !isfinite(number) ||
            (!res->isFloatParam(name_t) && (number < 0 || number > INT32_MAX || floor(number) != number))) {
          server.send(400, "application/json", "{\"err\":\"Invalid event parameter.\"}");
          return true;
        }
        if (res->isFloatParam(name_t))
          params[name_t] = (float)number;
        else
          params[name_t] = (int)number;
        continue;
      }

      if (res->isArrParam(name_t)) {
        if (!params.containsKey(name_t)) {
          params.createNestedArray(name_t);
        }      if (res->isIntParam(name_t))
          params[name_t].add(StringToInt(value_t));
        elif(res->isFloatParam(name_t))
          params[name_t]
          .add(StringToFloat(value_t));
        else params[name_t].add(value_t);
        continue;
      }    if (res->isIntParam(name_t))
        params[name_t] = StringToInt(value_t);
      elif(res->isFloatParam(name_t))
        params[name_t] = StringToFloat(value_t);
      else params[name_t] = value_t;
    }
    String out;
    serializeJson(params, out);
    if (!params.is<JsonObject>() || params.overflowed() || out.length() != measureJson(params) ||
        !ReSenderMod::parseParams(out, params, type)) {
      server.send(400, "application/json", "{\"err\":\"Invalid rule parameters.\"}");
      return true;
    }
    std::unique_ptr<RSControl> prepared;
    if (!RSControl::prepare(params, prepared)) {
      server.send(503, "application/json", "{\"err\":\"Low memory.\"}");
      return true;
    }
    if (prepared && prepared->timeout && prepared->feedback == res->getAddr()) {
      server.send(400, "application/json", "{\"err\":\"Feedback matches input.\"}");
      return true;
    }
    bool written;
    if (stored) {
      row["param"] = out.c_str();
      String configs;
      serializeJson(saved, configs);
      // The loader copies strings into its 10000-byte document on restart.
      written = !saved.overflowed() && configs.length() == measureJson(saved) &&
                !deserializeJson(saved, configs.c_str()) && saveRules(configs);
    } else
      written = save(res, out.c_str());
    if (!written) {
      server.send(500, "application/json", "{\"err\":\"Data updated error.\"}");
      return true;
    }
    res->applyParams(out, params, std::move(prepared));
  }

  DynamicJsonDocument root(2048);
  deserializeJson(root, res->getParams());
  root["id"] = id;
  root["type"] = type;
  root["href"] = "#" + url;
  root["back"] = name;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

// The table has no stable row IDs. A move or deletion cannot safely merge hidden fields.
bool ReSender::canReplaceGroup(bool& wrapped) {
  const String path = "/config/" + url + ".json";
  if (path.length() != url.length() + sizeof("/config/.json") - 1)
    return false;
  if (!FileFS.exists(path))
    return !FileFS.exists(path + ".bak");

  File file = FileFS.open(path, "r");
  DynamicJsonDocument saved(10000);
  if (!file || deserializeJson(saved, file))
    return false;
  wrapped = saved.is<JsonObject>() && saved.size() == 1 && saved["configs"].is<JsonArray>();
  if (!wrapped && !saved.is<JsonArray>())
    return false;
  for (int c = file.read(); c >= 0; c = file.read())
    if (!c || !strchr(" \r\n\t", c))
      return false;
  file.close();

  ReSenderMod* rule = model;
  JsonArrayConst rows = wrapped ? saved["configs"].as<JsonArrayConst>() : saved.as<JsonArrayConst>();
  for (JsonObjectConst entry : rows) {
    if (!rule || !rule->enabled() || entry.size() != 3 || entry["type"] != rule->getType() ||
        entry["addr"] != rule->getAddr() || !entry.containsKey("param"))
      return false;
    JsonVariantConst raw = entry["param"];
    if (raw != "" && raw != "{}") {
      String shown = rule->getParams();
      if (raw.is<const char*>() && shown.length() && raw == shown) {
        rule = rule->next();
        continue;
      }
      DynamicJsonDocument visible(4060);
      if (!shown.length() || deserializeJson(visible, shown) || !visible.is<JsonObject>())
        return false;
      DynamicJsonDocument params(raw.is<const char*>() ? 5060 : 0);
      if (raw.is<const char*>()) {
        if (deserializeJson(params, raw.as<const char*>()))
          return false;
        raw = params.as<JsonVariantConst>();
      }
      if (!raw.is<JsonObjectConst>())
        return false;
      for (JsonPairConst field : raw.as<JsonObjectConst>()) {
        const char* key = field.key().c_str();
        JsonVariantConst value = field.value();
        if (!visible.containsKey(key)) {
          // The ordinary form omits these defaults on readback.
          if ((!strcmp(key, "if_v1") || !strcmp(key, "if_v2") || !strcmp(key, "if_mode")) &&
              value.is<JsonArrayConst>() && !value.size())
            continue;
          if ((!strcmp(key, "expected") || !strcmp(key, "feedback") || !strcmp(key, "next_addr") ||
               !strcmp(key, "next_value") || !strcmp(key, "error_addr")) && value == "")
            continue;
          if ((!strcmp(key, "disabled") || !strcmp(key, "fresh_ms") || !strcmp(key, "min_on_ms") ||
               !strcmp(key, "min_off_ms") || !strcmp(key, "max_on_ms") || !strcmp(key, "starts_hour") ||
               !strcmp(key, "wait_ms") || !strcmp(key, "timeout_ms")) && value == 0)
            continue;
          if ((!strcmp(key, "check") || !strcmp(key, "val") || !strcmp(key, "unit")) && value == "")
            continue;
          if ((!strcmp(key, "delay") || !strcmp(key, "publish_value") || !strcmp(key, "is_or")) && value == 0)
            continue;
          return false;
        }
        if (value.is<JsonObjectConst>() || (value.is<JsonArrayConst>() && value != visible[key]))
          return false;
      }
    }
    rule = rule->next();
  }
  return !rule;
}

bool ReSender::config_http_root() {
#ifdef ESP32
  if (server.hasArg("editor") || server.hasArg("editor_before") || server.hasArg("editor_after"))
    return config_http_editor();
#endif
  DynamicJsonDocument root(3000);
  String configs;
  auto writeResult = [&]() {
    root.clear();
    root["configs"] = serialized(configs.c_str());
    root["msg"] = "Data updated.";
  };

  if (server.hasArg("id")) {
    to_debug(3, "resender root","new config");
    int mode_cnt = 0;
    int cnt_a = 0;
    int cnt_c = 0;
    String value_t;
    String name_t;
    JsonArray data = root.createNestedArray("configs");
    int data_cnt = 0;

    for (int i = 0; i < server.args(); i++) {
      value_t = server.arg(i);
      name_t = server.argName(i);

      if (name_t == "mode" || name_t == "mode[]") {
        if (data_cnt == mode_cnt) {
          data.createNestedObject();
          data_cnt++;
        }      data[mode_cnt]["addr"] = value_t;
        mode_cnt++;
      }

      if (name_t == "mode_type" || name_t == "mode_type[]") {
        for (size_t k = 0; k < value_t.length(); k++) {
          if (!isDigit(value_t[k])) {
            server.send(400, "application/json", "{\"err\":\"Invalid rule type.\"}");
            return true;
          }
        }
        if (data_cnt == cnt_a) {
          data.createNestedObject();
          data_cnt++;
        }      data[cnt_a]["type"] = StringToInt(value_t);
        cnt_a++;
      }

      if (name_t == "mode_param" || name_t == "mode_param[]") {
        if (data_cnt == cnt_c) {
          data.createNestedObject();
          data_cnt++;
        }      data[cnt_c]["param"] = value_t;
        cnt_c++;
      }
    }
    if (root.overflowed() || data.isNull() || data.size() != (size_t)mode_cnt || mode_cnt != cnt_a || mode_cnt != cnt_c) {
      server.send(400, "application/json", "{\"err\":\"Invalid rule list.\"}");
      return true;
    }
    // The table can append multiple blank rows for new rules.
    while (mode_cnt && data[mode_cnt - 1]["addr"] == "" && data[mode_cnt - 1]["param"] == "") {
      mode_cnt--;
      data.remove(mode_cnt);
    }

    for (JsonObject entry : data) {
      if (!entry["type"].is<byte>() || entry["type"] < 1 || entry["type"] > 16) {
        server.send(400, "application/json", "{\"err\":\"Invalid rule type.\"}");
        return true;
      }
      if (entry.containsKey("param")) {
        DynamicJsonDocument params(5060);
        if (!ReSenderMod::parseParams(entry["param"].as<String>(), params, entry["type"].as<byte>())) {
          server.send(400, "application/json", "{\"err\":\"Invalid rule parameters.\"}");
          return true;
        }
      }
    }
    // Reuse the document for the reply. Keep configs as a linked JSON array.
    serializeJson(data, configs);
    if (configs.length() != measureJson(data)) {
      server.send(500, "application/json", "{\"err\":\"Incomplete rule list.\"}");
      return true;
    }
    bool wrapped = false;
    if (!canReplaceGroup(wrapped)) {
      server.send(409, "application/json", "{\"err\":\"Stored fields cannot be represented by this form.\"}");
      return true;
    }
    String fileContents;
    if (wrapped) {
      serializeJson(root, fileContents);
      if (fileContents.length() != measureJson(root)) {
        server.send(500, "application/json", "{\"err\":\"Incomplete rule list.\"}");
        return true;
      }
    }
    if (!init(data, wrapped ? &fileContents : &configs)) {
      server.send(500, "application/json", "{\"err\":\"Data updated error.\"}");
      return true;
    }
    writeResult();
  }

  auto incomplete = [&]() {
    // After a write, report its actual outcome without partial readback arrays.
    if (configs.length()) {
      writeResult();
      root["id"] = url;
      String result;
      serializeJson(root, result);
      if (!root.overflowed() && result.length() == measureJson(root)) {
        server.send(200, "text/html", result);
        return true;
      }
    }
    server.send(500, "application/json", "{\"err\":\"Incomplete rule list.\"}");
    return true;
  };
  JsonArray data = root.createNestedArray("mode");
  JsonArray data_m = root.createNestedArray("mode_type");
  JsonArray data_param = root.createNestedArray("mode_param");
  JsonArray data_href = root.createNestedArray("mode_href");
  JsonArray data_name = root.createNestedArray("mode_name");

  ReSenderMod* t = model;
  while (t) {
    String settings = t->getParams();
    if (settings == "")
      return incomplete();
    data.add(t->getAddr());
    data_m.add(t->getType());
    data_param.add(settings);
    data_href.add(String("#") + url + "-" + String(t->getType()) + ":id=" + String(t->getIndex()));
    data_name.add("config");
    if (root.overflowed())
      return incomplete();
    t = t->next();
  }

  root["id"] = url;
  if (root.overflowed())
    return incomplete();
  String out;
  serializeJson(root, out);
  if (out.length() != measureJson(root))
    return incomplete();
  server.send(200, "text/html", out);
  return true;
}

#ifdef ESP32
bool ReSender::config_http_editor() {
  auto reject = [](int status, const char* message) {
    server.send(status, "text/plain", message);
    return true;
  };
  server.sendHeader("Cache-Control", "no-store");
  // Never send the legacy form's id. Older firmware then treats this as a read.
  const bool write = server.method() == HTTP_POST;
  if (server.arg("editor") != "1" || server.hasArg("id") ||
      (write ? server.args() != 3 || !server.hasArg("editor_before") || !server.hasArg("editor_after")
             : server.method() != HTTP_GET || server.args() != 1))
    return reject(400, "Invalid editor request.");
#ifdef RESENDER_DEFAULT_EXTRA_RULE
  if (url == "rewriter-0")
    return reject(409, "Automatic startup rule.");
#endif
  const String path = "/config/" + url + ".json";
  const String backup = path + ".bak";
  const String temp = path + ".tmp";
  if (path.length() != url.length() + sizeof("/config/.json") - 1 ||
      backup.length() != path.length() + 4 || temp.length() != path.length() + 4)
    return reject(503, "Low memory.");
  if (FileFS.exists(backup) || FileFS.exists(temp))
    return reject(409, "Check recovery files.");
  const size_t limit = 2048;
  String original;
  if (FileFS.exists(path)) {
    File file = FileFS.open(path, "r");
    if (!file || !file.size())
      return reject(500, "Cannot read rule file.");
    size_t remaining = file.size();
    if (remaining > limit)
      return reject(413, "Rule file too large.");
    if (!original.reserve(remaining))
      return reject(503, "Low memory.");
    char buffer[129];
    while (remaining) {
      size_t count = remaining < 128 ? remaining : 128;
      if (file.readBytes(buffer, count) != count || memchr(buffer, 0, count))
        return reject(500, "Cannot read rule file.");
      buffer[count] = 0;
      original += buffer;
      remaining -= count;
    }
    if (original.length() != file.size())
      return reject(503, "Low memory.");
  } else if (model)
    return reject(409, "No stored rules.");

  String next;
  if (write) {
    const String before = server.arg("editor_before");
    if (!before.c_str())
      return reject(503, "Low memory.");
    if (original != before)
      return reject(409, "Rule file changed.");
    next = server.arg("editor_after");
    if (!next.c_str())
      return reject(503, "Low memory.");
    if (next.length() > limit)
      return reject(413, "Rule file too large.");
  }

  // Use the same capacity as load(). Reject trailing data after an array or object.
  DynamicJsonDocument saved(10000);
  JsonArray rows;
  auto decode = [](JsonDocument& doc, const String& raw) {
    struct Reader {
      const char *p;
      int read() { return *p ? (unsigned char)*p++ : -1; }
    } reader{raw.c_str()};
    if (deserializeJson(doc, reader))
      return false;
    while (*reader.p && strchr(" \n\r\t", *reader.p))
      reader.p++;
    return reader.p == raw.c_str() + raw.length();
  };
  auto valid = [&](const String& raw) {
    if (!decode(saved, raw))
      return false;
    rows = saved.is<JsonArray>() ? saved.as<JsonArray>() : saved["configs"].as<JsonArray>();
    if (rows.isNull() || rows.size() > 8)
      return false;
    DynamicJsonDocument params(5060);
    // Reserve space for the five arrays, defaults and form links in the 3000-byte GET.
    size_t usage = 160;
    for (JsonObject entry : rows) {
      JsonString addr = entry["addr"].as<JsonString>();
      const byte type = entry["type"];
      if (!entry["type"].is<byte>() || !type || type > 16 || addr.size() < 2 ||
          (addr.c_str()[0] != 'l' && addr.c_str()[0] != 'm'))
        return false;
      for (size_t i = 1; i < addr.size(); i++)
        if ((unsigned char)addr.c_str()[i] <= ' ')
          return false;
      JsonVariantConst param = entry["param"];
      String settings;
      if (param.is<const char*>()) {
        settings = param.as<String>();
        if (settings.length() != param.as<JsonString>().size() ||
            (settings.length() && !decode(params, settings)))
          return false;
      } else if (param.is<JsonObjectConst>()) {
        serializeJson(param, settings);
        if (settings.length() != measureJson(param))
          return false;
      } else
        return false;
      usage += 240 + addr.size() + settings.length();
      params.clear();
      if (!ReSenderMod::parseParams(settings, params, type) ||
          (settings.length() && !params.is<JsonObject>()))
        return false;
      // Retain the editor limits for firmware with smaller handler documents.
      if (((type == 13 || type == 14) && params.memoryUsage() > 256) ||
          ((type == 3 || (type >= 5 && type <= 12)) && params.memoryUsage() > 2048))
        return false;
      // Interrupts adds five arrays and missing channel fields. Min/max formats four floats.
      if (type == 9)
        usage += 160 + 8 * min(params["values"].size(), params["values_out"].size());
      else if (type == 3)
        usage += 120;
      else if (type == 6 || type == 7 || type == 8 || type == 10 || type == 11)
        usage += 64;
      if (usage > 3000)
        return false;
    }
    return true;
  };
  if (original.length() && !valid(original))
    return reject(409, "Unsupported stored rules.");
  if (write && !valid(next))
    return reject(400, "Invalid editor rules.");
  const String& result = write ? next : original;
  String response = "RS1\n" + result;
  if (response.length() != result.length() + 4)
    return reject(503, "Low memory.");
  if (write && next != original) {
    if (!init(rows, &next))
      return reject(500, "Cannot save rule file.");
  }
  server.send(200, "text/plain", response);
  return true;
}
#endif

void ReSender::configJson() {
  File configFile = FileFS.open("/pages_base/rewriter.json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  DynamicJsonDocument JSON(2048);
  if (configFile.readBytes(buf.get(), size) != size || deserializeJson(JSON, buf.get(), size))
    return;

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  StorageWrite page(StoragePages);
  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  page.bytes(serializeJson(JSON, configFile), measureJson(JSON));
  page.success();
  return;
};

void ReSender::dataIn(String addr, String val_s) {
  RuleLock lock;
  ReSenderDataIn(model, addr, val_s);
}

void ReSender::val(JsonDocument& root) {
  RuleLock lock;
  ReSenderVal(model, root);
}

void ReSender::haDiscovery(bool remove) {
#ifdef RESENDER_OUTPUTS
  struct ReSenderOutput { const char* code; const char* topic;
                          const char* name; const char* unit;
                          const char* device_class; const char* device_id;
                          const char* device_name; };
  const ReSenderOutput outputs[] = RESENDER_OUTPUTS;
  for (byte i = 0; i < COUNT(outputs); i++) {
    String legacy_code = "recalc_" + String(i);
    String code = outputs[i].code && outputs[i].code[0] ? outputs[i].code : legacy_code;
    if (remove) { entityWithdraw(code); continue; }
#ifdef HA_DISCOVERY
    if (code != legacy_code)
      haDiscoveryRemove("sensor", legacy_code);
#endif
    Entity e;
    e.code         = code;
    e.component    = "sensor";
    e.name         = outputs[i].name;
    e.unit         = outputs[i].unit ? outputs[i].unit : "";
    e.device_class = outputs[i].device_class ? outputs[i].device_class : "";
    e.state_class  = "measurement";
    e.state_topic  = outputs[i].topic;
    e.device_id    = outputs[i].device_id ? outputs[i].device_id : "industrial_panel";
    e.device_name  = outputs[i].device_name ? outputs[i].device_name : "Industrial panel";
    entityExpose(e);
  }
#endif
}

void ReSender_Model_init() {
  const String NAME_[] = RESENDER;

  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new ReSender(i, NAME_[i]));
  }
}
