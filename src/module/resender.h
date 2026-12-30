
/**
 * resender module.  Forwards messages between addresses with conditions / logic.
 *
 * Parameters:
 *   RESENDER_DEFAULT_CONFIG      — enables this module (required)
 *   RESENDER_DISABLE_SWITCH_RULES, RESENDER_DISABLE_CALC_RULES,
 *   RESENDER_DISABLE_ADVANCED_RULES — optional groups of rule types.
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
#include <base/address_storage.h>
#include <module/reSender/base.h>
#ifdef LOCAL_ADDRESS_ID
#include <module/reSender/slots.h>
#endif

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
  void dataIn(const String &addr, const String &val_s);
#ifdef LOCAL_ADDRESS_ID
  void dataInSignal(const String &addr, const String &val_s, uint32_t key) override;
#endif
  void loop();
  void val(JsonDocument& root);
#ifdef RULE_SNAPSHOT_TEST
  bool uniqueRuleValues() override { return url == "rewriter-0"; }
#endif
  bool socketValuesPage(JsonDocument& root, size_t page) override {
    RuleLock lock;
    for (ReSenderMod* rule = model; rule; rule = rule->next())
      if (rule->appendValPage(root, page)) return true;
    return false;
  }
  void haDiscovery(bool remove);
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    RuleLock lock;
    for (auto *rule = model; rule; rule = rule->next())
      rule->collectMqtt(out);
  }
#endif

private:
  void configJson();
  void load();
  bool save(ReSenderMod* selected = nullptr, const char* replacement = nullptr);
  bool saveRules(const String& json, bool* unchanged = nullptr);
#ifdef LOCAL_ADDRESS_ID
  uint16_t nextSlot = 0;
  bool slotFull = false;
  bool init(JsonArray& root, const String* configs = nullptr, JsonArrayConst slots = JsonArrayConst(), bool positional = false, const byte *requested = nullptr);
#else
  bool init(JsonArray& root, const String* configs = nullptr);
#endif
  bool canReplaceGroup(bool& wrapped);
  bool config_http_root();
#ifdef ESP32
  bool config_http_editor();
#endif
#ifdef RESENDER_DEFAULT_EXTRA_RULE
  bool addDefaultRule(JsonArray configs);
#endif
#ifdef RESENDER_RESTRICTED_TYPES
  bool unsupportedStoredRules = false;
  bool checkStoredTypes(JsonArrayConst rows);
  bool rejectUnsupportedRules();
#endif
  bool ruleCycle = false;
  bool cycleBlocked = false;
  ReSenderMod* model = nullptr;

};

ReSender::ReSender(int i, String name_) {
  name = name_;
  url = "rewriter-" + String(i);

  configJson();
  load();
}

#ifdef RESENDER_RESTRICTED_TYPES
static bool availableRuleTypes(JsonArrayConst rows) {
  if (rows.isNull()) return false;
  for (JsonVariantConst row : rows)
    if (!row["type"].is<byte>() || !resenderSupportsType(row["type"].as<byte>())) return false;
  return true;
}

bool ReSender::checkStoredTypes(JsonArrayConst rows) {
  unsupportedStoredRules = !availableRuleTypes(rows);
  if (unsupportedStoredRules) to_debug(3, "Unsupported stored ReSender rule type", url);
  return !unsupportedStoredRules;
}

bool ReSender::rejectUnsupportedRules() {
  if (!unsupportedStoredRules) return false;
  server.send(409, "application/json", "{\"err\":\"Stored rule type unavailable. Original rules preserved.\"}");
  return true;
}
#endif

bool ReSender::init(JsonArray& root, const String* configs
#ifdef LOCAL_ADDRESS_ID
                    , JsonArrayConst slots, bool positional, const byte *requested
#endif
                    ) {
  ruleCycle = false;
#ifdef RESENDER_RESTRICTED_TYPES
  if (unsupportedStoredRules || !availableRuleTypes(root)) return false;
#endif
#ifdef LOCAL_ADDRESS_ID
  RuleSlots plan;
  slotFull = false;
  if (!plan.start(url, slots, root.size(), configs ? nextSlot : 0)) return false;
#endif
  if (configs)
    for (ReSenderMod* rule = model; rule; rule = rule->next())
      if (rule->paused() || rule->locked()) return false;
  bool unchanged = false;
  std::unique_ptr<ReSenderMod> prepared;
  ReSenderMod* last = nullptr;
  unsigned i = 0;
  for (JsonVariant param : root) {
#ifdef LOCAL_ADDRESS_ID
    if (!param["type"].is<byte>() || param["type"] < 1 || param["type"] > 16) return false;
#endif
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
    String params;
    if (param["param"].is<const char*>())
      params = param["param"].as<String>();
    else
      serializeJson(param["param"], params);
    if (configs) {
      const size_t length = param["param"].is<const char*>() ?
          param["param"].as<JsonString>().size() : measureJson(param["param"]);
      if (addr.length() != param["addr"].as<JsonString>().size() || params.length() != length ||
          !res->setParams(params))
        return false;
    } else
      res->loadParams(std::move(params));
#ifndef LOCAL_ADDRESS_ID
    String link = url + "-" + String(res->getType()) + ":id=" + String(i);
    res->setUrl(link);
    if (configs && (link.length() != url.length() + 5 + String(res->getType()).length() + String(i).length() ||
                    !res->ready(addr, link))) return false;
#else
    if (res->slotSource() != addr || addr.length() != param["addr"].as<JsonString>().size()) return false;
#endif
    i++;
  }
  // Keep the running rules and their timer state until the replacement is complete.
#ifdef LOCAL_ADDRESS_ID
  unsigned pos = 0;
  for (auto *res = prepared.get(); res; res = res->next(), ++pos) {
    if (!plan.assign(res, configs ? model : nullptr, slots[pos + 4].as<JsonArrayConst>(), !slots.isNull(),
                     requested ? requested + pos : nullptr) ||
        (positional && !RuleSlots::positional(res, pos))) {
      slotFull = plan.full;
      return false;
    }
    String link = url + "-" + String(res->getType()) + ":id=" + String(res->getIndex());
    res->setUrl(link);
    if (link.length() != url.length() + 5 + String(res->getType()).length() + String(res->getIndex()).length() ||
        !res->validRoutes(JsonVariantConst()) ||
        (res->getType() == 9 && !static_cast<RSInterruptsModel*>(res)->validChannelRoutes()) ||
        (configs && !res->ready(res->slotSource(), link)))
      return false;
  }
#endif
  const bool cycle = ReSenderMod::hasLocalCycle(prepared.get());
  if (cycle && configs) {
    ruleCycle = true;
    return false;
  }
#ifdef LOCAL_ADDRESS_ID
  if (configs) {
    String file;
    if (i != root.size() || !RuleSlots::encode(file, url, *configs, prepared.get(), plan.next) || !saveRules(file, &unchanged))
      return false;
  }
  nextSlot = plan.next;
#else
  if (configs && (i != root.size() || !saveRules(*configs, &unchanged)))
    return false;
#endif
  if (unchanged && model) return true;
  ReSenderMod* old = model;
  // Keep invalid imports editable without dispatching a cyclic signal.
  cycleBlocked = cycle;
  if (cycleBlocked) to_debug(3, "Local rule cycle");
  model = prepared.release();
  delete old;
  for (ReSenderMod* rule = model; rule; rule = rule->next())
    rule->activate();
  mqttRequestTopics();
  return true;
}

void ReSender::loop() {
  RuleLock lock;
  if (!cycleBlocked) ReSenderLoop(model);
}

#ifdef RESENDER_DEFAULT_EXTRA_RULE
bool ReSender::addDefaultRule(JsonArray configs) {
  if (url != "rewriter-0" || configs.isNull())
    return false;

  DynamicJsonDocument rule(512);
  if (!SignalStore::read(rule, String(RESENDER_DEFAULT_EXTRA_RULE)))
    return false;
  const int type = rule["type"];
#ifdef RESENDER_RESTRICTED_TYPES
  if (!rule["type"].is<byte>() || !resenderSupportsType(type)) return false;
#endif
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
#ifdef PANEL_SIGNAL_MIGRATION
  if (configs.size() != 2 || !SignalStore::panelLayout(configs)) return false;
#endif
  const size_t count = configs.size();
  if (configs.add(rule.as<JsonVariantConst>()))
    return true;
  if (configs.size() > count)
    configs.remove(count);
  return false;
}
#endif

#ifdef WATHER_FILTER_SIGNAL_MIGRATION
// Only the original filter layout identifies the owners of the old aliases.
static bool filterLayout(JsonVariantConst root) {
  const JsonArrayConst rows = root.is<JsonArrayConst>() ? root.as<JsonArrayConst>() : root["configs"].as<JsonArrayConst>();
  static const byte types[] = {11,12,14,12,14,10,9,1,1,1};
  static const char *const inputs[] = {
    "lanalog-34", "lanalog-33", "ltds_in", "lanalog-35", "ltds_out", "lcounter-18.reacalc_dif",
    "lcounter-18.reacalc", "lrewriter-0-11:id=0", "ltds_in_filtered", "ltds_out_filtered"
  };
  if (rows.size() != sizeof(types)) return false;
  for (size_t i = 0; i < rows.size(); ++i)
    if (rows[i]["type"] != types[i] || rows[i]["addr"] != inputs[i]) return false;
  if (root.containsKey("rs_slots")) {
    JsonArrayConst slots = root["rs_slots"].as<JsonArrayConst>();
    if (slots.size() != rows.size() + 4 || slots[0] != 1 || slots[1] != "rewriter-0") return false;
    for (byte i = 0; i < 7; ++i)
      if (slots[i + 4][0] != i) return false;
    if (slots[10].size() != 11) return false;
    for (byte i = 0; i < 9; ++i)
      if (slots[10][i + 2] != i) return false;
  }
  static const char *const outputs[] = {"ltds_in", "ltds_in_filtered", "ltds_out", "ltds_out_filtered", "lcounter"};
  static const char *const channels[] = {
    "lcounter_k", "lcounter_in", "lcounter_out_dark", "lcounter_out_clean", "ltds__in", "ltds__out",
    "ltemp_in", "lcounter-23.reacalc_dif", "lcounter-18.reacalc_dif"
  };
  DynamicJsonDocument doc(5060);
  for (byte i = 1; i <= 6; ++i) {
    JsonVariantConst param = rows[i]["param"];
    if (param.is<const char*>()) {
      if (deserializeJson(doc, param.as<const char*>())) return false;
      param = doc.as<JsonVariantConst>();
    }
    if (i < 6 && param["addr_out"] != outputs[i - 1]) return false;
    if (i == 5 && (param["input2"] != channels[7] || param["mode"] != 1 ||
                   param["mode_v1"] != 1 || param["mode_v2"] != 2)) return false;
    if (i == 6) {
      if (param["values"].size() != 9 || param["values_out"].size() != 9) return false;
      for (byte j = 0; j < 9; ++j)
        if (param["values_out"][j] != channels[j]) return false;
    }
  }
  return true;
}

static bool migrateFilterRules(const String &group, JsonDocument &doc) {
  if (group != "rewriter-0" || !filterLayout(doc.as<JsonVariantConst>())) return true;
  String json;
  if (doc.overflowed() || serializeJson(doc, json) != measureJson(doc) || json.length() != measureJson(doc)) return false;
  if (!SignalStore::read(doc, json, true)) return false;
  JsonVariant param = doc.is<JsonArray>() ? doc[6]["param"].as<JsonVariant>() : doc["configs"][6]["param"].as<JsonVariant>();
  DynamicJsonDocument nested(param.is<const char*>() ? 5060 : 0);
  bool encoded = param.is<const char*>();
  if (encoded && deserializeJson(nested, param.as<const char*>())) return false;
  JsonVariant values = encoded ? nested["values"].as<JsonVariant>() : param["values"].as<JsonVariant>();
  if (values[3] == "lrewriter-0-10:id=3.right") {
    if (!values[3].set("lrewriter-0-10:id=5.right")) return false;
    if (encoded) {
      json = "";
      if (serializeJson(nested, json) != measureJson(nested) || !param.set(json)) return false;
    }
  }
  return !doc.overflowed();
}
#endif

void ReSender::load() {
  DynamicJsonDocument root(10000);
  const String path = "/config/" + url + ".json";

  if (!loadJsonFile(path, root)) {
#ifdef RESENDER_DEFAULT_CONFIG
    if (url == "rewriter-0" && !FileFS.exists(path) && !FileFS.exists(path + ".bak")) {
      if (!SignalStore::read(root, String(RESENDER_DEFAULT_CONFIG))) {
        to_debug(3, "Invalid ReSender defaults", url);
        return;
      }
      JsonArray defaults = root.as<JsonArray>();
#ifdef RESENDER_RESTRICTED_TYPES
      if (!checkStoredTypes(defaults)) return;
#endif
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

#ifdef WATHER_FILTER_SIGNAL_MIGRATION
  if (!migrateFilterRules(url, root)) {
    to_debug(3, "Cannot load filter rules", url);
    return;
  }
#endif
  JsonArray r = root.is<JsonArray>() ? root.as<JsonArray>() : root["configs"].as<JsonArray>();
#ifdef RESENDER_RESTRICTED_TYPES
  if (!checkStoredTypes(r)) return;
#endif
#ifdef LOCAL_ADDRESS_ID
  if (root.containsKey("rs_slots")) {
    if (!r || !root["rs_slots"].is<JsonArray>() || !init(r, nullptr, root["rs_slots"].as<JsonArrayConst>()))
      to_debug(3, "Invalid ReSender slots", url);
    return;
  }
#endif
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
#ifdef LOCAL_ADDRESS_ID
  RuleSlots::Channels channels;
  if (selected && selected->getType() == 9) {
    DynamicJsonDocument params(5060);
    if (deserializeJson(params, replacement) ||
        !static_cast<RSInterruptsModel*>(selected)->editChannels(params.as<JsonVariantConst>(), channels))
      return false;
  }
  String file;
  if (configs.length() != measureJson(root) ||
      !RuleSlots::encode(file, url, configs, model, nextSlot, selected, &channels) || !saveRules(file))
    return false;
  if (selected && selected->getType() == 9) static_cast<RSInterruptsModel*>(selected)->channels = channels;
  return true;
#else
  return configs.length() == measureJson(root) && saveRules(configs);
#endif
}

bool ReSender::saveRules(const String& json, bool* unchanged) {
  if (unchanged) *unchanged = false;
  StorageWrite stats(StorageRules);
  String configs;
  if (!SignalStore::encode(json, configs)) return false;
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
    if (unchanged) *unchanged = true;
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
#ifdef RESENDER_RESTRICTED_TYPES
  if (!resenderSupportsType(pth)) return false;
#endif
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
  JsonObject revision = JSON["data"].createNestedObject();
  revision["type"] = "hidden";
  revision["name"] = "rs_revision";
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

// The legacy form can stay open across an editor update or a restart.
static String ruleRevision(const String& url) {
  const String path = "/config/" + url + ".json";
  if (path.length() != url.length() + sizeof("/config/.json") - 1)
    return "";
  uint32_t hash = 2166136261UL;
  auto add = [&](const char* bytes, size_t count) {
    for (size_t i = 0; i < count; i++)
      hash = (hash ^ (uint8_t)bytes[i]) * 16777619UL;
  };
  add(url.c_str(), url.length());
  if (FileFS.exists(path)) {
    File file = FileFS.open(path, "r");
    if (!file || !file.size()) return "";
    char buffer[128];
    size_t remaining = file.size();
    while (remaining) {
      const size_t count = min(remaining, sizeof(buffer));
      if (file.readBytes(buffer, count) != count) return "";
      add(buffer, count);
      remaining -= count;
    }
    file.close();
  } else {
    if (FileFS.exists(path + ".bak")) return "";
#ifdef RESENDER_DEFAULT_CONFIG
    if (url == "rewriter-0") {
      add(RESENDER_DEFAULT_CONFIG, sizeof(RESENDER_DEFAULT_CONFIG) - 1);
#ifdef RESENDER_DEFAULT_EXTRA_RULE
      add(RESENDER_DEFAULT_EXTRA_RULE, sizeof(RESENDER_DEFAULT_EXTRA_RULE) - 1);
#endif
    }
#endif
  }
  char hex[9];
  snprintf(hex, sizeof(hex), "%08lx", (unsigned long)hash);
  return String(hex);
}

static bool readRuleFile(const String &group, File &file, JsonDocument &saved) {
  if (!file || !SignalStore::read(saved, file)) return false;
#ifdef WATHER_FILTER_SIGNAL_MIGRATION
  return migrateFilterRules(group, saved);
#else
  (void)group;
  return true;
#endif
}

static bool completeRuleArrays(JsonDocument& params, byte type) {
  auto sameSize = [&](const char* key, const char* other) {
    return params[key].size() == params[other].size();
  };
  if (params.containsKey("rs_revision")) return false;
  if (params.containsKey("delay") && (!params["delay"].is<int>() || params["delay"].as<int>() < 0)) return false;
  if (!sameSize("if_v1", "if_v2") || !sameSize("if_v1", "if_mode")) return false;
  if (type == 7) return sameSize("case", "case_out");
  if (type == 8)
    return sameSize("codes", "codes_in") && sameSize("codes", "codes_count") && sameSize("codes", "codes_pause");
  if (type == 9) {
    if (!sameSize("values", "values_out")) return false;
    for (const char* key : {"values_mode", "values_method", "values_method_fix_value"})
      if (params.containsKey(key) && !sameSize("values", key)) return false;
  }
  return true;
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
#ifdef RESENDER_RESTRICTED_TYPES
  if (rejectUnsupportedRules()) return true;
#endif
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

#ifdef LOCAL_ADDRESS_ID
  while (res && res->getIndex() != id) {
#else
  while (res && id > j) {
#endif
    res = res->next();
    j++;
  }

  if (!res || id != res->getIndex() || res->getType() != type) {
    server.send(409, "application/json", "{\"err\":\"Rule list changed.\"}");
    return true;
  }

  if (server.hasArg("pause_s") || server.hasArg("pause_status")) {
    if (server.hasArg("pause_s")) {
      String text = server.arg("pause_s");
      long seconds = text.toInt();
      const bool checkRevision = server.hasArg("rs_revision");
      if (server.args() != (checkRevision ? 3 : 2) || server.method() != HTTP_POST ||
          text != String(seconds) || seconds < -1 || seconds > 86400) {
        server.send(400, "application/json", "{\"err\":\"Invalid pause.\"}");
        return true;
      }
      if (checkRevision) {
        const String revision = ruleRevision(url);
        if (!revision.length() || server.arg("rs_revision") != revision) {
          server.send(409, "application/json", "{\"err\":\"Rule list changed.\"}");
          return true;
        }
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
    if (server.method() != HTTP_POST || !server.hasArg("addr_out")) {
      server.send(400, "application/json", "{\"err\":\"Incomplete rule.\"}");
      return true;
    }
    const String revision = ruleRevision(url);
    if (!revision.length() || revision != server.arg("rs_revision")) {
      server.send(409, "application/json", "{\"err\":\"Rule list changed.\"}");
      return true;
    }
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
      if (readRuleFile(url, primary, saved)) {
        JsonArray rows = saved.is<JsonArray>() ? saved.as<JsonArray>() : saved["configs"].as<JsonArray>();
        row = rows[j];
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
    } else if (deserializeJson(params, res->getParams()) || !params.is<JsonObject>()) {
      server.send(409, "application/json", "{\"err\":\"Cannot read rule defaults.\"}");
      return true;
    }
    // Preserve arrays omitted by an older form.
    {
      JsonObject old = params.as<JsonObject>();
      for (auto it = old.begin(); it != old.end();) {
        auto current = it;
        ++it;
        const String key = current->key().c_str();
        if (res->isArrParam(key) && (server.hasArg(key) || server.hasArg(key + "[]")))
          old.remove(current);
      }
    }
    bool seenId = false, seenType = false, seenRevision = false, seenOutput = false, seenDelay = false;
    bool clearConditions = false;
    byte conditionColumns = 0;
    for (int i = 0; i < server.args(); i++) {
      String value_t = server.arg(i);
      String name_t = server.argName(i);
      name_t.replace("[]", "");
      if (name_t == "clear_conditions") {
        if (clearConditions || server.argName(i) != "clear_conditions" || value_t != "1") {
          server.send(400, "application/json", "{\"err\":\"Invalid clear_conditions.\"}");
          return true;
        }
        clearConditions = true;
        continue;
      }
      if (name_t == "if_v1") conditionColumns |= 1;
      if (name_t == "if_mode") conditionColumns |= 2;
      if (name_t == "if_v2") conditionColumns |= 4;
      if ((name_t == "id" && seenId) || (name_t == "type" && seenType) ||
          (name_t == "rs_revision" && seenRevision) || (name_t == "addr_out" && seenOutput) ||
          (name_t == "delay" && seenDelay)) {
        server.send(400, "application/json", "{\"err\":\"Duplicate rule field.\"}");
        return true;
      }
      if (name_t == "id") seenId = true;
      if (name_t == "type") seenType = true;
      if (name_t == "rs_revision") seenRevision = true;
      if (name_t == "addr_out") seenOutput = true;
      if (name_t == "plain" || name_t == "type" || name_t == "id" || name_t == "href" ||
          name_t == "back" || name_t == "rs_revision")
        continue;

      // Empty form defaults must not rewrite an unchanged rule.
      if (!params.containsKey(name_t) &&
          (((name_t == "check" || name_t == "val" || name_t == "unit") && !value_t.length()) ||
           ((name_t == "is_or" || name_t == "publish_value") && value_t == "0")))
        continue;
      if (name_t == "delay") {
        seenDelay = true;
        if (!params.containsKey("delay") && (!value_t.length() || value_t == "0")) continue;
        // An empty delay field clears the timer.
        int ms = 0;
        for (size_t k = 0; k < value_t.length(); k++) {
          int digit = value_t[k] - '0';
          if (digit < 0 || digit > 9 || ms > (INT32_MAX - digit) / 10) {
            server.send(400, "application/json", "{\"err\":\"Invalid delay.\"}");
            return true;
          }
          ms = ms * 10 + digit;
        }
        params[name_t] = ms;
        continue;
      }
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
    if (conditionColumns && (clearConditions || conditionColumns != 7)) {
      server.send(400, "application/json", "{\"err\":\"Conflicting conditions.\"}");
      return true;
    }
    if (clearConditions) {
      params.remove("if_v1");
      params.remove("if_v2");
      params.remove("if_mode");
    }
    params.remove("clear_conditions");
    String out;
    serializeJson(params, out);
    if (!params.is<JsonObject>() || params.overflowed() || out.length() != measureJson(params) ||
        !ReSenderMod::parseParams(out, params, type) || !completeRuleArrays(params, type)) {
      server.send(400, "application/json", "{\"err\":\"Invalid rule parameters.\"}");
      return true;
    }
    const byte *ids = nullptr;
#ifdef LOCAL_ADDRESS_ID
    if (!res->validRoutes(params.as<JsonVariantConst>())) {
      server.send(409, "application/json", "{\"err\":\"Output belongs to another port.\"}");
      return true;
    }
    RuleSlots::Channels channels;
    if (type == 9) {
      if (!static_cast<RSInterruptsModel*>(res)->editChannels(params.as<JsonVariantConst>(), channels)) {
        server.send(409, "application/json", "{\"err\":\"Invalid channel route or slot.\"}");
        return true;
      }
      ids = channels.ids;
    }
#endif
    if (!(params["disabled"] | 0) && ReSenderMod::hasLocalCycle(model, res, params.as<JsonVariantConst>(), ids)) {
      server.send(400, "application/json", "{\"err\":\"Local rule cycle.\"}");
      return true;
    }
    std::unique_ptr<RSControl> prepared;
    if (!RSControl::prepare(params, prepared)) {
      server.send(503, "application/json", "{\"err\":\"Low memory.\"}");
      return true;
    }
    if (prepared && prepared->timeout && prepared->feedback.matches(res->getAddr())) {
      server.send(400, "application/json", "{\"err\":\"Feedback matches input.\"}");
      return true;
    }
    bool written;
    bool unchanged = false;
    if (stored && row["param"].is<const char*>() && out == row["param"].as<const char*>()) {
      unchanged = written = true;
    } else if (stored) {
#ifdef LOCAL_ADDRESS_ID
      saved.remove("rs_slots");
#endif
      row["param"] = out.c_str();
      String configs;
      serializeJson(saved, configs);
      // The loader copies strings into its 10000-byte document on restart.
#ifdef LOCAL_ADDRESS_ID
      String file;
      written = !saved.overflowed() && configs.length() == measureJson(saved) &&
                RuleSlots::encode(file, url, configs, model, nextSlot, res, &channels) && saveRules(file, &unchanged);
      if (written && !unchanged && type == 9) static_cast<RSInterruptsModel*>(res)->channels = channels;
#else
      written = !saved.overflowed() && configs.length() == measureJson(saved) &&
                !deserializeJson(saved, configs.c_str()) && saveRules(configs, &unchanged);
#endif
    } else
      written = save(res, out.c_str());
    if (!written) {
      server.send(500, "application/json", "{\"err\":\"Data updated error.\"}");
      return true;
    }
    if (!unchanged) res->applyParams(out, params, std::move(prepared));
    if (cycleBlocked) cycleBlocked = ReSenderMod::hasLocalCycle(model);
  }

  DynamicJsonDocument root(5060);
  const String revision = ruleRevision(url);
  if (!revision.length() || deserializeJson(root, res->getParams()) || !root.is<JsonObject>()) {
    server.send(500, "application/json", "{\"err\":\"Incomplete rule.\"}");
    return true;
  }
  root["rs_revision"] = revision;
  root["id"] = id;
  root["type"] = type;
  root["href"] = "#" + url;
  root["back"] = name;

  String out;
  serializeJson(root, out);
  if (root.overflowed() || out.length() != measureJson(root)) {
    server.send(500, "application/json", "{\"err\":\"Incomplete rule.\"}");
    return true;
  }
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
  if (!readRuleFile(url, file, saved))
    return false;
#ifdef LOCAL_ADDRESS_ID
  saved.remove("rs_slots");
#endif
  wrapped = saved.is<JsonObject>() && saved.size() == 1 && saved["configs"].is<JsonArray>();
  if (!wrapped && !saved.is<JsonArray>())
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
#ifdef RESENDER_RESTRICTED_TYPES
  if (rejectUnsupportedRules()) return true;
#endif
#ifdef ESP32
  if (server.hasArg("editor") || server.hasArg("editor_before") || server.hasArg("editor_after"))
    return config_http_editor();
#endif
  String revision = ruleRevision(url);
  if (!revision.length()) {
    server.send(409, "application/json", "{\"err\":\"Cannot verify rule list.\"}");
    return true;
  }
  size_t capacity = 3000;
#ifdef RESENDER_RESTRICTED_TYPES
  capacity += JSON_OBJECT_SIZE(1);
#endif
#ifdef LOCAL_ADDRESS_ID
  // Карта слотов не уменьшает доступное место для полей старой формы.
  capacity += JSON_OBJECT_SIZE(2);
  for (auto *rule = model; rule; rule = rule->next())
    if (rule->getType() == 9)
      capacity += JSON_OBJECT_SIZE(1) + 4 + JSON_ARRAY_SIZE(static_cast<RSInterruptsModel*>(rule)->channels.count);
#endif
  DynamicJsonDocument root(capacity);
  String configs;
  auto writeResult = [&]() {
    root.clear();
    root["configs"] = serialized(configs.c_str());
    root["msg"] = "Data updated.";
  };

  if (server.hasArg("id")) {
    if (server.method() != HTTP_POST || server.arg("id") != url) {
      server.send(400, "application/json", "{\"err\":\"Invalid rule group.\"}");
      return true;
    }
    if (server.arg("rs_revision") != revision) {
      server.send(409, "application/json", "{\"err\":\"Rule list changed.\"}");
      return true;
    }
    to_debug(3, "resender root","new config");
    int mode_cnt = 0;
    int cnt_a = 0;
    int cnt_c = 0;
    String value_t;
    String name_t;
    JsonArray data = root.createNestedArray("configs");
    int data_cnt = 0;
    bool seenId = false, seenRevision = false;

    for (int i = 0; i < server.args(); i++) {
      value_t = server.arg(i);
      name_t = server.argName(i);
      if ((name_t == "id" && seenId) || (name_t == "rs_revision" && seenRevision)) {
        server.send(400, "application/json", "{\"err\":\"Duplicate rule field.\"}");
        return true;
      }
      if (name_t == "id") seenId = true;
      if (name_t == "rs_revision") seenRevision = true;

      if (name_t == "mode" || name_t == "mode[]") {
        if (data_cnt == mode_cnt) {
          data.createNestedObject();
          data_cnt++;
        }      data[mode_cnt]["addr"] = value_t;
        mode_cnt++;
      }

      if (name_t == "mode_type" || name_t == "mode_type[]") {
        if (!value_t.length() || value_t.length() > 3) {
          server.send(400, "application/json", "{\"err\":\"Invalid rule type.\"}");
          return true;
        }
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

    if (!mode_cnt) {
      server.send(400, "application/json", "{\"err\":\"Empty rule list.\"}");
      return true;
    }
    for (JsonObject entry : data) {
      if (!entry["addr"].as<JsonString>().size() || !entry["type"].is<byte>() || entry["type"] < 1 || entry["type"] > 16
#ifdef RESENDER_RESTRICTED_TYPES
          || !resenderSupportsType(entry["type"].as<byte>())
#endif
          ) {
        server.send(400, "application/json", "{\"err\":\"Invalid rule type.\"}");
        return true;
      }
      if (entry.containsKey("param")) {
        DynamicJsonDocument params(5060);
        const String settings = entry["param"].as<String>();
        if (settings.length() != entry["param"].as<JsonString>().size() ||
            !ReSenderMod::parseParams(settings, params, entry["type"].as<byte>()) ||
            (settings.length() && !params.is<JsonObject>()) || !completeRuleArrays(params, entry["type"])) {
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
      if (ruleCycle) {
        server.send(400, "application/json", "{\"err\":\"Local rule cycle.\"}");
        return true;
      }
#ifdef LOCAL_ADDRESS_ID
      if (slotFull) {
        server.send(409, "application/json", "{\"err\":\"NO_FREE_SLOT\"}");
        return true;
      }
#endif
      server.send(500, "application/json", "{\"err\":\"Data updated error.\"}");
      return true;
    }
    revision = ruleRevision(url);
    writeResult();
  }

  auto incomplete = [&]() {
    // After a write, report its actual outcome without partial readback arrays.
    if (configs.length()) {
      writeResult();
      root["id"] = url;
      root["rs_revision"] = revision;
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
#ifdef LOCAL_ADDRESS_ID
  root["rs_next"] = nextSlot;
  JsonObject channels = root.createNestedObject("rs_channels");
#endif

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
#ifdef LOCAL_ADDRESS_ID
    if (t->getType() == 9) {
      const auto &map = static_cast<RSInterruptsModel*>(t)->channels;
      JsonArray ids = channels.createNestedArray(String(t->getIndex()));
      for (byte i = 0; i < map.count; i++) ids.add(map.ids[i]);
    }
#endif
    if (root.overflowed())
      return incomplete();
    t = t->next();
  }

  root["id"] = url;
  root["rs_revision"] = revision;
#ifdef RESENDER_RESTRICTED_TYPES
  root["rs_types"] = resenderRuleTypes;
#endif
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
  bool stable = false;
#ifdef LOCAL_ADDRESS_ID
  stable = server.arg("editor") == "2";
#endif
  if ((!stable && server.arg("editor") != "1") || server.hasArg("id") ||
      (write ? server.args() != (stable ? 5 : 3) || !server.hasArg("editor_before") || !server.hasArg("editor_after")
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
    // Packed tokens and slot metadata may be longer than the editor text.
    if (remaining > 12 * limit)
      return reject(413, "Rule file too large.");
    String stored;
    if (!stored.reserve(remaining))
      return reject(503, "Low memory.");
    char buffer[129];
    while (remaining) {
      size_t count = remaining < 128 ? remaining : 128;
      if (file.readBytes(buffer, count) != count || memchr(buffer, 0, count))
        return reject(500, "Cannot read rule file.");
      buffer[count] = 0;
      stored += buffer;
      remaining -= count;
    }
    if (stored.length() != file.size())
      return reject(503, "Low memory.");
    if (!SignalStore::decode(stored, original)) return reject(409, "Unsupported stored rules.");
#ifdef LOCAL_ADDRESS_ID
    if (!RuleSlots::editorView(original, model, stable)) return reject(409, "Stable rule slots required.");
#endif
    if (original.length() > limit) return reject(413, "Rule file too large.");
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
  auto valid = [&](const String& raw) {
    if (!SignalStore::readRaw(saved, raw))
      return false;
#ifdef LOCAL_ADDRESS_ID
    if (saved.containsKey("rs_slots")) return false;
#endif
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
#ifdef RESENDER_RESTRICTED_TYPES
          !resenderSupportsType(type) ||
#endif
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
            (settings.length() && !SignalStore::readRaw(params, settings)))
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
          (settings.length() && !params.is<JsonObject>()) || !completeRuleArrays(params, type))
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
#ifdef LOCAL_ADDRESS_ID
  byte requested[8];
  if (write && stable) {
    const String revision = ruleRevision(url);
    if (!revision.length() || server.arg("rs_revision") != revision)
      return reject(409, "Rule list changed.");
    const String slots = server.arg("editor_slots");
    if (!server.hasArg("editor_slots") || !slots.c_str()) return reject(400, "Missing slots.");
    const char *p = slots.c_str();
    for (size_t i = 0; i < rows.size(); i++) {
      unsigned slot;
      if ((i && *p++ != ',') || !LocalAddress::number(p, slot))
        return reject(400, "Invalid slot.");
      requested[i] = slot;
    }
    if (p != slots.c_str() + slots.length()) return reject(400, "Invalid slots.");
    if (next == original) {
      ReSenderMod *rule = model;
      for (size_t i = 0; i < rows.size(); i++) {
        if (!rule || requested[i] != rule->getIndex()) return reject(409, "Rule slot changed.");
        rule = rule->next();
      }
      if (rule) return reject(409, "Rule count changed.");
    }
  }
#endif
  const String& result = write ? next : original;
  String response = (stable ? "RS2\n" : "RS1\n") + result;
  if (response.length() != result.length() + 4)
    return reject(503, "Low memory.");
  if (write && next != original) {
#ifdef LOCAL_ADDRESS_ID
    if (!init(rows, &next, JsonArrayConst(), !stable, stable ? requested : nullptr))
      return ruleCycle ? reject(400, "Local rule cycle.") : reject(409, slotFull ? "NO_FREE_SLOT" : "Cannot save rule file with stable slots.");
#else
    if (!init(rows, &next))
      return ruleCycle ? reject(400, "Local rule cycle.") : reject(500, "Cannot save rule file.");
#endif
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
#ifdef RESENDER_RESTRICTED_TYPES
  JsonObject variants = JSON["types"]["mode"][0]["variant"].as<JsonObject>();
  if (variants.isNull()) return;
  JsonArray info = JSON["data"][1]["info"].as<JsonArray>();
  const bool orderedInfo = info.size() == 16;
  for (byte type = 16; type; --type) {
    if (resenderSupportsType(type)) continue;
    variants.remove(String(type));
    if (orderedInfo) info.remove(type - 1);
  }
  if (!orderedInfo) JSON["data"][1].remove("info");
#endif
  JsonObject revision = JSON["data"].createNestedObject();
  revision["type"] = "hidden";
  revision["name"] = "rs_revision";
  if (JSON.overflowed()) return;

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

void ReSender::dataIn(const String &addr, const String &val_s) {
#ifdef LOCAL_ADDRESS_ID
  dataInSignal(addr, val_s, localRouteId(addr));
#else
  RuleLock lock;
  if (!cycleBlocked) ReSenderDataIn(model, addr, val_s);
#endif
}

#ifdef LOCAL_ADDRESS_ID
void ReSender::dataInSignal(const String &addr, const String &val_s, uint32_t key) {
  RuleLock lock;
  if (!cycleBlocked) ReSenderDataIn(model, addr, val_s, key);
}
#endif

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
