/**
 * boiler_ctrl module.  Boiler arbiter for several floor controllers.
 *
 * Every floor/controller publishes a compact request:
 *   enable, requested supply temperature, relative demand, turbo request, quality.
 * This module is the only owner of the physical/HA boiler command.  It merges
 * requests, applies anti-flapping timers, exposes the final boiler state back
 * to all boards, and rate-limits writes to the boiler transport.
 */

#ifndef BOILER_CTRL_MAX_SOURCES
#define BOILER_CTRL_MAX_SOURCES 4
#endif

#define FBM_CONFIG_VERSION 2
#define FBM_CONFIG_PATH    "/config/boiler_ctrl.json"
#define FBM_CONFIG_TMP     "/config/boiler_ctrl.tmp"
#define FBM_CONFIG_BAK     "/config/boiler_ctrl.bak"
#define FBM_STATE_PATH     "/config/boiler_ctrl_state.json"
#define FBM_STATE_BAK      "/config/boiler_ctrl_state.bak"
#define FBM_JSON_BUF       6144
// Keep the module URL/config path stable, but expose a compact value namespace.
#define FBM_VALUE_PREFIX   "boiler_ctrl"

enum FloorBoilerManagerMode : uint8_t {
  FBM_MODE_OFF = 0,
  FBM_MODE_NORMAL,
  FBM_MODE_TURBO,
  FBM_MODE_HOLD,
  FBM_MODE_DEGRADED
};

enum FloorBoilerManagerTurbo : uint8_t {
  FBM_TURBO_OFF = 0,
  FBM_TURBO_ON,
  FBM_TURBO_COOLDOWN
};

struct FloorBoilerManagerSourceConfig {
  String name;
  SignalAddress enable_addr;
  SignalAddress supply_addr;
  SignalAddress load_addr;
  SignalAddress relative_addr;
  SignalAddress turbo_addr;
  SignalAddress quality_addr;
  uint16_t stale_s;
  bool enabled;
};

struct FloorBoilerManagerConfig {
  SignalAddress out_enable_addr;
  SignalAddress out_supply_addr;
  SignalAddress out_relative_addr;
  SignalAddress state_enable_addr;
  SignalAddress state_supply_addr;
  SignalAddress state_relative_addr;
  SignalAddress state_turbo_addr;
  SignalAddress state_mode_addr;
  SignalAddress state_quality_addr;
  SignalAddress feedback_enable_addr;
  SignalAddress feedback_supply_addr;
  SignalAddress feedback_mode_addr;
  SignalAddress feedback_turbo_addr;
  String enable_on_value;
  String enable_off_value;
  float supply_min_c;
  float supply_max_c;
  float supply_turbo_c;
  float supply_degraded_cap_c;
  float supply_delta_c;
  float load_capacity;
  float relative_delta_percent;
  uint16_t min_on_s;
  uint16_t min_off_s;
  uint16_t small_demand_delay_s;
  uint16_t lower_hold_s;
  uint16_t turbo_max_s;
  uint16_t turbo_cooldown_s;
  uint16_t publish_min_interval_s;
  uint32_t publish_heartbeat_s;
  uint8_t version;
  uint8_t source_count;
  bool enabled;
  bool summer_mode;
  FloorBoilerManagerSourceConfig sources[BOILER_CTRL_MAX_SOURCES];
};

struct FloorBoilerManagerSourceRuntime {
  uint32_t enable_ms;
  uint32_t supply_ms;
  uint32_t relative_ms;
  uint32_t turbo_ms;
  uint32_t quality_ms;
  float supply;
  float load;
  uint32_t load_ms;
  bool has_load;
  float relative;
  float quality;
  bool enable;
  bool turbo;
  bool has_enable;
  bool has_supply;
  bool has_relative;
  bool has_turbo;
  bool has_quality;
  bool active;
};

class FloorBoilerManagerModel : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override;
#endif
  FloorBoilerManagerModel();
  void loopSecond();
  void dataIn(const String &addr, const String &val);
  bool config_http(String url);
  void val(JsonDocument& root);
  void haDiscovery(bool remove);

private:
  void configJson();
  void setDefaults(FloorBoilerManagerConfig& c) const;
  bool load();
  bool save();
  bool loadState();
  bool saveState() const;
  bool validate(const FloorBoilerManagerConfig& c, String& err) const;
  void parseConfig(JsonDocument& root, FloorBoilerManagerConfig& out) const;
  void serializeConfig(JsonDocument& root) const;
  void applyConfig();
  bool parseNumber(const String& val, float& out) const;
  bool fresh(uint32_t stamp, uint32_t now_ms, uint16_t stale_s) const;
  bool sourceActive(uint8_t i, uint32_t now_ms) const;
  bool sourceDegraded(uint8_t i, uint32_t now_ms) const;
  bool sourceTurbo(uint8_t i, uint32_t now_ms) const;
  bool sourceValueFresh(const String& addr, uint32_t stamp, uint32_t now_ms,
                        uint16_t stale_s) const;
  void compute(uint32_t now_s);
  bool ownsTransport() const;
  uint8_t resultCode() const;
  void publish();
  const char* modeName(uint8_t m) const;
  const char* turboName(uint8_t t) const;

  String baseJson = "/pages_base/boiler_ctrl.json";
  FloorBoilerManagerConfig cfg;
  FloorBoilerManagerSourceRuntime rt[BOILER_CTRL_MAX_SOURCES];

  float target_supply;
  float target_heat_load;
  float target_relative;
  float held_supply;
  uint32_t hold_until_s;
  uint32_t state_since_s;
  uint32_t small_demand_since_s = 0;
  uint32_t last_publish_s;
  uint32_t last_full_publish_s;
  uint32_t turbo_change_s;
  uint32_t last_tick_s;
  uint32_t diagnostics_pub_s = 0;
  uint32_t summer_pub_ms = 0;
  uint32_t result_pub_ms = 0;
  int8_t last_published_summer = -1;
  int8_t last_published_result = -1;
  float last_diagnostic_load = -1.0f;
  int16_t last_diagnostic_relative = INT16_MIN;
  int8_t last_diagnostic_error = -1;
  bool last_diagnostic_online = false;
  bool last_diagnostic_config_ok = false;
  uint32_t cycle_count;
  uint32_t cycle_on_s;
  uint32_t cycle_off_s;
  bool normal_request[2] = {false, false};
  uint32_t normal_request_ms[2] = {0, 0};
  bool maintenance_mode = false;
  uint32_t maintenance_pub_ms = 0;
  int16_t last_pub_supply_d10;
  int16_t last_pub_relative_d10;
  uint8_t mode;
  uint8_t turbo_state;
  uint8_t last_pub_mode;
  uint8_t last_pub_turbo;
  const char* target_reason;
  const char* last_pub_reason = nullptr;
  bool target_enable;
  bool last_pub_enable;
#ifdef OPENTHERM
  int8_t last_pub_boiler_on = -2;
#endif
  bool last_pub_valid;
  bool config_ok;
};

FloorBoilerManagerModel::FloorBoilerManagerModel() {
  name = "BOILER_CTRL";
  url  = "boiler_ctrl";
  config_ok = false;
  target_supply = 0.0f;
  target_heat_load = 0.0f;
  target_relative = 0.0f;
  held_supply = 0.0f;
  hold_until_s = 0;
  state_since_s = 0;
  last_publish_s = 0;
  last_full_publish_s = 0;
  turbo_change_s = 0;
  last_tick_s = 0;
  cycle_count = 0;
  cycle_on_s = 0;
  cycle_off_s = 0;
  last_pub_supply_d10 = INT16_MIN;
  last_pub_relative_d10 = INT16_MIN;
  mode = FBM_MODE_OFF;
  turbo_state = FBM_TURBO_OFF;
  target_enable = false;
  last_pub_enable = false;
  last_pub_valid = false;
  last_pub_mode = FBM_MODE_OFF;
  last_pub_turbo = FBM_TURBO_OFF;
  target_reason = "startup";
  memset(rt, 0, sizeof(rt));

  setDefaults(cfg);
  configJson();
  if (load()) {
    loadState();
    config_ok = true;
    applyConfig();
    to_debug(2, "BOILER_CTRL loaded", "ok");
  } else {
    to_debug(3, "BOILER_CTRL config invalid, output idle");
  }
}

void FloorBoilerManagerModel::setDefaults(FloorBoilerManagerConfig& c) const {
  c.version = FBM_CONFIG_VERSION;
  // This board is the current boiler-manager node; source/transport details
  // remain runtime-configurable and can still be disabled from the page.
  c.enabled = true;
  c.summer_mode = false;
  c.source_count = 2;
  // Verified physical transport from 192.168.1.222.  These two legacy
  // addresses retain their saved spelling so the existing link keeps working;
  // all new logical heating addresses are lowercase.
  c.out_enable_addr = "lboiler_transport.enable";
  c.out_supply_addr = "lboiler_transport.temperature";
  c.out_relative_addr = "";
  c.state_enable_addr = "lboiler_ctrl.enable";
  c.state_supply_addr = "lboiler_ctrl.temperature";
  c.state_relative_addr = "lboiler_ctrl.relative";
  c.state_turbo_addr = "lboiler_ctrl.turbo";
  c.state_mode_addr = "lboiler_ctrl.mode";
  c.state_quality_addr = "lboiler_ctrl.quality";
  c.feedback_enable_addr = "eboiler_ctrl.enable";
  c.feedback_supply_addr = "eboiler_ctrl.temperature";
  c.feedback_mode_addr = "eboiler_ctrl.mode";
  c.feedback_turbo_addr = "eboiler_ctrl.turbo";
  c.enable_on_value = "255";
  c.enable_off_value = "0";
  c.supply_min_c = 25.0f;
  c.supply_max_c = 45.0f;
  c.supply_turbo_c = 50.0f;
  c.supply_degraded_cap_c = 32.0f;
  c.supply_delta_c = 0.5f;
  c.load_capacity = 10.0f;
  c.relative_delta_percent = 2.0f;
  c.min_on_s = 180;
  c.min_off_s = 180;
  c.small_demand_delay_s = 180;
  c.lower_hold_s = 300;
  c.turbo_max_s = 1800;
  c.turbo_cooldown_s = 1800;
  c.publish_min_interval_s = 30;
  c.publish_heartbeat_s = 60;
  for (uint8_t i = 0; i < BOILER_CTRL_MAX_SOURCES; i++) {
    c.sources[i].name = "";
    c.sources[i].enable_addr = "";
    c.sources[i].supply_addr = "";
    c.sources[i].load_addr = "";
    c.sources[i].relative_addr = "";
    c.sources[i].turbo_addr = "";
    c.sources[i].quality_addr = "";
    c.sources[i].stale_s = 120;
    c.sources[i].enabled = false;
  }
  c.sources[0].name = "local";
  c.sources[0].enable_addr = "lfloor_heating.boiler_enable";
  c.sources[0].supply_addr = "lfloor_heating.boiler_temperature";
  c.sources[0].load_addr = "lfloor_heating.heat_load";
  c.sources[0].relative_addr = "lfloor_heating.demand_percent";
  c.sources[0].turbo_addr = "lfloor_heating.turbo";
  c.sources[0].quality_addr = "lfloor_heating.quality";
  c.sources[0].enabled = true;
  c.sources[1].name = "remote";
  // The floor controller sends its aggregate request to the arbiter through
  // MY_HOME receive channels lfloor_heating.remote.*.  The old efloor_heating.* addresses were
  // never populated by the paired-node channel map, so remote demand was
  // silently ignored by the master.
  c.sources[1].enable_addr = "lfloor_heating.remote.enable";
  c.sources[1].supply_addr = "lfloor_heating.remote.supply";
  c.sources[1].load_addr = "lfloor_heating.remote.heat_load";
  c.sources[1].relative_addr = "lfloor_heating.remote.demand_percent";
  c.sources[1].turbo_addr = "lfloor_heating.remote.turbo";
  c.sources[1].quality_addr = "lfloor_heating.remote.quality";
  c.sources[1].enabled = true;
}

void FloorBoilerManagerModel::configJson() {
  File f = FileFS.open(baseJson, "r");
  if (!f)
    return;
  size_t size = f.size();
  std::unique_ptr<char[]> buf(new char[size + 1]);
  f.readBytes(buf.get(), size);
  buf[size] = 0;
  f.close();
  DynamicJsonDocument JSON(12288);
  if (deserializeJson(JSON, buf.get()))
    return;
  // Older filesystem images do not contain the season form.
  bool has_season = false;
  for (JsonObject section : JSON["data"].as<JsonArray>()) {
    for (JsonObject field : section["data"].as<JsonArray>()) {
      if (String(field["name"] | "") == "summer_mode") has_season = true;
    }
  }
  if (!has_season) {
    JsonObject form = JSON["data"].createNestedObject();
    form["type"] = "form";
    form["title"] = "Heating season for all boards";
    form["submit"] = false;
    JsonArray fields = form.createNestedArray("data");
    JsonObject season = fields.createNestedObject();
    season["type"] = "select";
    season["title"] = "Season";
    season["name"] = "summer_mode";
    JsonObject variants = season.createNestedObject("variant");
    variants["0"] = "Winter";
    variants["1"] = "Summer - de-energize all valves";
    JsonObject button = fields.createNestedObject();
    button["type"] = "submit";
    button["title"] = false;
    button["value"] = "Save season";
    button.createNestedObject("vars")["save_settings"] = 1;
  }
  JSON["title"] = name;
  JSON["url"] = "/" + url;
  File out = FileFS.open("/pages/" + url + ".json", "w");
  if (!out)
    return;
  serializeJson(JSON, out);
  out.close();
}

void FloorBoilerManagerModel::parseConfig(JsonDocument& root, FloorBoilerManagerConfig& o) const {
  if (root.containsKey("summer_mode")) o.summer_mode = root["summer_mode"].as<bool>();
  loadInt(o.version, "version", root);
  if (root.containsKey("enabled"))
    o.enabled = root["enabled"].as<bool>();
  loadStr(o.out_enable_addr, "out_enable_addr", root);
  loadStr(o.out_supply_addr, "out_supply_addr", root);
  loadStr(o.out_relative_addr, "out_relative_addr", root);
  loadStr(o.state_enable_addr, "state_enable_addr", root);
  loadStr(o.state_supply_addr, "state_supply_addr", root);
  loadStr(o.state_relative_addr, "state_relative_addr", root);
  loadStr(o.state_turbo_addr, "state_turbo_addr", root);
  loadStr(o.state_mode_addr, "state_mode_addr", root);
  loadStr(o.state_quality_addr, "state_quality_addr", root);
  loadStr(o.feedback_enable_addr, "feedback_enable_addr", root);
  loadStr(o.feedback_supply_addr, "feedback_supply_addr", root);
  loadStr(o.feedback_mode_addr, "feedback_mode_addr", root);
  loadStr(o.feedback_turbo_addr, "feedback_turbo_addr", root);
  loadStr(o.enable_on_value, "enable_on_value", root);
  loadStr(o.enable_off_value, "enable_off_value", root);
  loadFloat(o.supply_min_c, "supply_min_c", root);
  loadFloat(o.supply_max_c, "supply_max_c", root);
  loadFloat(o.supply_turbo_c, "supply_turbo_c", root);
  loadFloat(o.supply_degraded_cap_c, "supply_degraded_cap_c", root);
  loadFloat(o.supply_delta_c, "supply_delta_c", root);
  loadFloat(o.load_capacity, "load_capacity", root);
  loadFloat(o.relative_delta_percent, "relative_delta_percent", root);
  loadInt(o.min_on_s, "min_on_s", root);
  loadInt(o.min_off_s, "min_off_s", root);
  loadInt(o.small_demand_delay_s, "small_demand_delay_s", root);
  loadInt(o.lower_hold_s, "lower_hold_s", root);
  loadInt(o.turbo_max_s, "turbo_max_s", root);
  loadInt(o.turbo_cooldown_s, "turbo_cooldown_s", root);
  loadInt(o.publish_min_interval_s, "publish_min_interval_s", root);
  if (root.containsKey("publish_heartbeat_s"))
    o.publish_heartbeat_s = root["publish_heartbeat_s"].as<uint32_t>();

  if (root.containsKey("sources")) {
    o.source_count = 0;
    JsonArray arr = root["sources"].as<JsonArray>();
    for (JsonVariant v : arr) {
      if (o.source_count >= BOILER_CTRL_MAX_SOURCES)
        break;
      JsonObject s = v.as<JsonObject>();
      FloorBoilerManagerSourceConfig& dst = o.sources[o.source_count];
      if (s.containsKey("enabled")) dst.enabled = s["enabled"].as<bool>();
      loadStr(dst.name, "name", s);
      loadStr(dst.enable_addr, "enable_addr", s);
      loadStr(dst.supply_addr, "supply_addr", s);
      loadStr(dst.load_addr, "load_addr", s);
      loadStr(dst.relative_addr, "relative_addr", s);
      loadStr(dst.turbo_addr, "turbo_addr", s);
      loadStr(dst.quality_addr, "quality_addr", s);
      loadInt(dst.stale_s, "stale_s", s);
      o.source_count++;
    }
  }
}

void FloorBoilerManagerModel::serializeConfig(JsonDocument& root) const {
  root["version"] = cfg.version;
  root["summer_mode"] = cfg.summer_mode;
  varToDict(cfg.out_enable_addr, "out_enable_addr", root);
  varToDict(cfg.out_supply_addr, "out_supply_addr", root);
  varToDict(cfg.out_relative_addr, "out_relative_addr", root);
  varToDict(cfg.state_enable_addr, "state_enable_addr", root);
  varToDict(cfg.state_supply_addr, "state_supply_addr", root);
  varToDict(cfg.state_relative_addr, "state_relative_addr", root);
  varToDict(cfg.state_turbo_addr, "state_turbo_addr", root);
  varToDict(cfg.state_mode_addr, "state_mode_addr", root);
  varToDict(cfg.state_quality_addr, "state_quality_addr", root);
  varToDict(cfg.feedback_enable_addr, "feedback_enable_addr", root);
  varToDict(cfg.feedback_supply_addr, "feedback_supply_addr", root);
  varToDict(cfg.feedback_mode_addr, "feedback_mode_addr", root);
  varToDict(cfg.feedback_turbo_addr, "feedback_turbo_addr", root);
  varToDict(cfg.enable_on_value, "enable_on_value", root);
  varToDict(cfg.enable_off_value, "enable_off_value", root);
  varToDict(cfg.supply_min_c, "supply_min_c", root);
  varToDict(cfg.supply_max_c, "supply_max_c", root);
  varToDict(cfg.supply_turbo_c, "supply_turbo_c", root);
  varToDict(cfg.supply_degraded_cap_c, "supply_degraded_cap_c", root);
  varToDict(cfg.supply_delta_c, "supply_delta_c", root);
  varToDict(cfg.load_capacity, "load_capacity", root);
  varToDict(cfg.relative_delta_percent, "relative_delta_percent", root);
  varToDict(cfg.min_on_s, "min_on_s", root);
  varToDict(cfg.min_off_s, "min_off_s", root);
  varToDict(cfg.small_demand_delay_s, "small_demand_delay_s", root);
  varToDict(cfg.lower_hold_s, "lower_hold_s", root);
  varToDict(cfg.turbo_max_s, "turbo_max_s", root);
  varToDict(cfg.turbo_cooldown_s, "turbo_cooldown_s", root);
  varToDict(cfg.publish_min_interval_s, "publish_min_interval_s", root);
  varToDict(cfg.publish_heartbeat_s, "publish_heartbeat_s", root);
  JsonArray arr = root.createNestedArray("sources");
  for (uint8_t i = 0; i < cfg.source_count; i++) {
    JsonObject s = arr.createNestedObject();
    s["enabled"] = cfg.sources[i].enabled;
    s["name"] = cfg.sources[i].name;
    s["enable_addr"] = cfg.sources[i].enable_addr;
    s["supply_addr"] = cfg.sources[i].supply_addr;
    s["load_addr"] = cfg.sources[i].load_addr;
    s["relative_addr"] = cfg.sources[i].relative_addr;
    s["turbo_addr"] = cfg.sources[i].turbo_addr;
    s["quality_addr"] = cfg.sources[i].quality_addr;
    s["stale_s"] = cfg.sources[i].stale_s;
  }
}

bool FloorBoilerManagerModel::loadState() {
  for (uint8_t attempt = 0; attempt < 2; attempt++) {
    const String path = attempt == 0 ? FBM_STATE_PATH : FBM_STATE_BAK;
    File f = FileFS.open(path, "r");
    if (!f) continue;
    DynamicJsonDocument root(512);
    if (deserializeJson(root, f)) { f.close(); continue; }
    f.close();
    if (root.containsKey("summer_mode")) cfg.summer_mode = root["summer_mode"].as<bool>();
    if (root.containsKey("enabled")) cfg.enabled = root["enabled"].as<bool>();
    return true;
  }
  return false;
}

bool FloorBoilerManagerModel::saveState() const {
  DynamicJsonDocument root(256);
  root["enabled"] = cfg.enabled;
  root["summer_mode"] = cfg.summer_mode;
  return saveJsonFileAtomic(FBM_STATE_PATH, root);
}

bool FloorBoilerManagerModel::validate(const FloorBoilerManagerConfig& c, String& err) const {
  if (c.version != FBM_CONFIG_VERSION) {
    err = "version mismatch"; return false;
  }
  if (!isfinite(c.load_capacity) || c.load_capacity <= 0.0f || c.load_capacity > 10000.0f) {
    err = "invalid load capacity";
    return false;
  }
  if (c.enabled && c.out_enable_addr.length() == 0 && c.out_supply_addr.length() == 0) {
    err = "no boiler outputs"; return false;
  }
  if (c.source_count > BOILER_CTRL_MAX_SOURCES) {
    err = "source overflow"; return false;
  }
  if (c.supply_min_c < 5.0f || c.supply_min_c >= c.supply_max_c ||
      c.supply_max_c > 90.0f || c.supply_turbo_c < c.supply_max_c ||
      c.supply_turbo_c > 90.0f || c.supply_degraded_cap_c < c.supply_min_c ||
      c.supply_degraded_cap_c > c.supply_max_c) {
    err = "supply limits invalid"; return false;
  }
  if (c.supply_delta_c < 0.1f || c.supply_delta_c > 10.0f ||
      c.relative_delta_percent < 0.1f || c.relative_delta_percent > 100.0f) {
    err = "delta invalid"; return false;
  }
  if (c.min_on_s > 7200 || c.min_off_s > 7200 || c.small_demand_delay_s > 7200 || c.lower_hold_s > 7200 ||
      c.turbo_max_s == 0 || c.turbo_max_s > 7200 || c.turbo_cooldown_s > 21600 ||
      c.publish_min_interval_s == 0 || c.publish_min_interval_s > 3600 ||
      c.publish_heartbeat_s < 10 || c.publish_heartbeat_s > 120 ||
      c.publish_heartbeat_s < c.publish_min_interval_s) {
    err = "timing invalid"; return false;
  }
  for (uint8_t i = 0; i < c.source_count; i++) {
    if (c.sources[i].stale_s == 0 || c.sources[i].stale_s > 7200) {
      err = "source stale invalid"; return false;
    }
  }
  return true;
}

bool FloorBoilerManagerModel::load() {
  for (uint8_t attempt = 0; attempt < 2; attempt++) {
    const String path = attempt == 0 ? FBM_CONFIG_PATH : FBM_CONFIG_BAK;
    File f = FileFS.open(path, "r");
    if (!f)
      continue;
    DynamicJsonDocument root(FBM_JSON_BUF);
    bool loaded = SignalStore::read(root, f);
    f.close();
    if (!loaded)
      continue;

    uint8_t stored_version = root["version"] | 0;
    FloorBoilerManagerConfig tmp;
    setDefaults(tmp);
    parseConfig(root, tmp);
    // Only legacy files require the remote MY_HOME receive addresses.
    const bool repair_remote = stored_version < FBM_CONFIG_VERSION &&
        (tmp.source_count < 2 || tmp.sources[1].name != "remote" ||
        tmp.sources[1].enable_addr != "lfloor_heating.remote.enable" ||
        tmp.sources[1].supply_addr != "lfloor_heating.remote.supply" ||
        tmp.sources[1].relative_addr != "lfloor_heating.remote.demand_percent" ||
        tmp.sources[1].turbo_addr != "lfloor_heating.remote.turbo" ||
        tmp.sources[1].quality_addr != "lfloor_heating.remote.quality" || !tmp.sources[1].enabled);
    if (repair_remote) {
      if (tmp.source_count < 2) tmp.source_count = 2;
      tmp.sources[1].enable_addr = "lfloor_heating.remote.enable";
      tmp.sources[1].supply_addr = "lfloor_heating.remote.supply";
      tmp.sources[1].relative_addr = "lfloor_heating.remote.demand_percent";
      tmp.sources[1].turbo_addr = "lfloor_heating.remote.turbo";
      tmp.sources[1].quality_addr = "lfloor_heating.remote.quality";
      tmp.sources[1].enabled = true;
    }
    if (stored_version < FBM_CONFIG_VERSION) tmp.version = FBM_CONFIG_VERSION;
    String verr;
    if (!validate(tmp, verr)) {
      to_debug(3, "FBM invalid cfg", verr);
      continue;
    }
    cfg = tmp;
    if (!FileFS.exists(FBM_STATE_PATH) && !FileFS.exists(FBM_STATE_BAK))
      saveState();
    if (attempt == 1)
      to_debug(2, "FBM restored config from backup");
    if (stored_version && (stored_version < FBM_CONFIG_VERSION || attempt == 1) && !save())
      to_debug(3, "FBM migration save failed", "using migrated config in memory");
    return true;
  }
  return false;
}

bool FloorBoilerManagerModel::save() {
  String verr;
  if (!validate(cfg, verr))
    return false;
  DynamicJsonDocument root(FBM_JSON_BUF);
  serializeConfig(root);
  return saveJsonFileAtomic(FBM_CONFIG_PATH, root);
}

void FloorBoilerManagerModel::applyConfig() {
  memset(rt, 0, sizeof(rt));
  memset(normal_request, 0, sizeof(normal_request));
  memset(normal_request_ms, 0, sizeof(normal_request_ms));
  maintenance_mode = false;
  maintenance_pub_ms = 0;
  target_supply = 0.0f;
  target_heat_load = 0.0f;
  target_relative = 0.0f;
  held_supply = 0.0f;
  hold_until_s = 0;
  small_demand_since_s = 0;
  cycle_count = 0;
  cycle_on_s = 0;
  cycle_off_s = 0;
  // Startup is not a real boiler switch-off.  Allow the first valid demand
  // immediately; anti-flapping still applies to subsequent transitions.
  state_since_s = (millis() / 1000UL) - cfg.min_off_s;
  diagnostics_pub_s = 0;
  last_diagnostic_load = -1.0f;
  last_diagnostic_relative = INT16_MIN;
  last_diagnostic_error = -1;
  last_pub_valid = false;
  last_pub_supply_d10 = INT16_MIN;
  last_pub_relative_d10 = INT16_MIN;
  last_publish_s = 0;
  last_full_publish_s = 0;
  mode = FBM_MODE_OFF;
  turbo_state = FBM_TURBO_OFF;
  turbo_change_s = 0;
  target_enable = false;
  mqttRequestTopics();
}

#ifdef MQTT_CLIENT
void FloorBoilerManagerModel::collectMqtt(MqttTopicSet &out) {
  for (uint8_t i = 0; i < cfg.source_count; i++) {
    if (!cfg.sources[i].enabled) continue;
    out.add(cfg.sources[i].enable_addr);
    out.add(cfg.sources[i].supply_addr);
    out.add(cfg.sources[i].load_addr);
    out.add(cfg.sources[i].relative_addr);
    out.add(cfg.sources[i].turbo_addr);
    out.add(cfg.sources[i].quality_addr);
  }
}
#endif

bool FloorBoilerManagerModel::parseNumber(const String& val, float& out) const {
  if (val.length() == 0)
    return false;
  char* end = nullptr;
  out = strtof(val.c_str(), &end);
  if (end == val.c_str() || isnan(out) || isinf(out))
    return false;
  while (*end == ' ' || *end == '\t') end++;
  return *end == '\0';
}

void FloorBoilerManagerModel::dataIn(const String &addr, const String &val) {
  if (!addr.length())
    return;
  if (addr == "lfloor_heating.normal_request" || addr == "floor_heating.normal_request" ||
      addr == "lfloor_heating.remote.normal_request") {
    if (val != "0" && val != "1" && val != "255") return;
    const uint8_t index = addr == "lfloor_heating.remote.normal_request" ? 1 : 0;
    normal_request[index] = val != "0";
    normal_request_ms[index] = millis() ? millis() : 1;
    return;
  }
  if (addr == "lboiler_ctrl.summer_mode" || addr == "boiler_ctrl.summer_mode") {
    if (!config_ok || (val != "0" && val != "1")) return;
    bool summer = val == "1";
    if (cfg.summer_mode == summer) return;
    bool previous = cfg.summer_mode;
    cfg.summer_mode = summer;
    if (!saveState()) {
      cfg.summer_mode = previous;
      pub_value_t("lboiler_ctrl.summer_mode", previous ? "1" : "0");
      return;
    }
    applyConfig();
    loopSecond();
    return;
  }
  if (!config_ok || !cfg.enabled)
    return;
  uint32_t now = millis();
  if (now == 0) now = 1;
  for (uint8_t i = 0; i < cfg.source_count; i++) {
    if (!cfg.sources[i].enabled) continue;
    const FloorBoilerManagerSourceConfig& source = cfg.sources[i];
    auto matches = [&](const String& address) {
      return address.length() && (addr == address ||
        (address[0] == 'l' && strcmp(addr.c_str(), address.c_str() + 1) == 0));
    };
    if (matches(source.enable_addr)) {
      rt[i].enable = StringToInt(val) > 0 || val == "on" || val == "true";
      rt[i].enable_ms = now;
      rt[i].has_enable = true;
      return;
    }
    float parsed = 0.0f;
    if (!parseNumber(val, parsed))
      continue;
    if (matches(source.supply_addr)) {
      rt[i].supply = parsed;
      rt[i].supply_ms = now;
      rt[i].has_supply = true;
      return;
    }
    if (matches(source.load_addr) && parsed >= 0.0f && parsed <= 10000.0f) {
      rt[i].load = parsed;
      rt[i].load_ms = now;
      rt[i].has_load = true;
      return;
    }
    if (matches(source.relative_addr)) {
      rt[i].relative = parsed;
      rt[i].relative_ms = now;
      rt[i].has_relative = true;
      return;
    }
    if (matches(source.turbo_addr)) {
      rt[i].turbo = parsed > 0.5f;
      rt[i].turbo_ms = now;
      rt[i].has_turbo = true;
      return;
    }
    if (matches(source.quality_addr)) {
      rt[i].quality = parsed;
      rt[i].quality_ms = now;
      rt[i].has_quality = true;
      return;
    }
  }
}

bool FloorBoilerManagerModel::fresh(uint32_t stamp, uint32_t now_ms, uint16_t stale_s) const {
  if (stamp == 0)
    return false;
  return (uint32_t)(now_ms - stamp) <= (uint32_t)stale_s * 1000UL;
}

bool FloorBoilerManagerModel::sourceDegraded(uint8_t i, uint32_t now_ms) const {
  if (cfg.sources[i].quality_addr.length() == 0)
    return false;
  if (!rt[i].has_quality || !sourceValueFresh(cfg.sources[i].quality_addr, rt[i].quality_ms, now_ms, cfg.sources[i].stale_s))
    return false;
  return rt[i].quality >= 3.0f;  // follows FLOOR_HEATING: 3=degraded, 4=fault
}

bool FloorBoilerManagerModel::sourceActive(uint8_t i, uint32_t now_ms) const {
  if (!cfg.sources[i].enabled)
    return false;
  if (cfg.sources[i].quality_addr.length() && rt[i].has_quality &&
      sourceValueFresh(cfg.sources[i].quality_addr, rt[i].quality_ms, now_ms, cfg.sources[i].stale_s) &&
      rt[i].quality >= 4.0f)
    return false;
  bool en = cfg.sources[i].enable_addr.length() == 0 ||
            (rt[i].has_enable && sourceValueFresh(cfg.sources[i].enable_addr, rt[i].enable_ms, now_ms, cfg.sources[i].stale_s) &&
             rt[i].enable);
  bool has_supply = rt[i].has_supply && sourceValueFresh(cfg.sources[i].supply_addr, rt[i].supply_ms, now_ms, cfg.sources[i].stale_s) &&
                    rt[i].supply > 0.0f;
  bool has_relative = rt[i].has_relative &&
                      sourceValueFresh(cfg.sources[i].relative_addr, rt[i].relative_ms, now_ms, cfg.sources[i].stale_s) &&
                      rt[i].relative > 0.5f;
  if (cfg.sources[i].load_addr.length() &&
      (!rt[i].has_load || !sourceValueFresh(cfg.sources[i].load_addr, rt[i].load_ms,
                                           now_ms, cfg.sources[i].stale_s) || rt[i].load <= 0.0f))
    return false;
  return en && (has_supply || has_relative);
}

bool FloorBoilerManagerModel::sourceValueFresh(const String& addr, uint32_t stamp,
                                               uint32_t now_ms, uint16_t stale_s) const {
#ifdef MY_HOME_LINK
  if (!my_home_link_model) return false;
  if (my_home_link_model->isReceiveAddress(addr))
    return my_home_link_model->receiveFresh(addr, stale_s);
#endif
  return fresh(stamp, now_ms, stale_s);
}

bool FloorBoilerManagerModel::sourceTurbo(uint8_t i, uint32_t now_ms) const {
  if (!sourceActive(i, now_ms))
    return false;
  if (!rt[i].has_turbo || !sourceValueFresh(cfg.sources[i].turbo_addr, rt[i].turbo_ms, now_ms, cfg.sources[i].stale_s))
    return false;
  if (sourceDegraded(i, now_ms))
    return false;
  return rt[i].turbo;
}

void FloorBoilerManagerModel::compute(uint32_t now_s) {
  uint32_t now_ms = millis();
  bool demand = false;
  bool degraded = false;
  bool want_turbo = false;
  float supply = 0.0f;
  float heat_load = 0.0f;
  float relative = 0.0f;

  const bool local_request_fresh = fresh(normal_request_ms[0], now_ms, 15);
  const bool remote_request_fresh = sourceValueFresh("lfloor_heating.remote.normal_request", normal_request_ms[1], now_ms, 15);
  maintenance_mode = local_request_fresh && remote_request_fresh &&
      !normal_request[0] && !normal_request[1];

  for (uint8_t i = 0; i < cfg.source_count; i++) {
    bool active = sourceActive(i, now_ms);
    if (active != rt[i].active) {
      to_debug(2, "BOILER_CTRL source",
               config.my_ip + " zone=aggregate source=" + cfg.sources[i].name +
               " addr=" + cfg.sources[i].enable_addr.text() + " active=" + String(active ? 1 : 0) +
               " reason=" + (active ? "fresh_demand" : "no_demand_or_stale") +
               " hold_s=" + String(hold_until_s > now_s ? hold_until_s - now_s : 0));
      rt[i].active = active;
    }
    if (!active)
      continue;
    demand = true;
    if (rt[i].has_load && sourceValueFresh(cfg.sources[i].load_addr, rt[i].load_ms, now_ms, cfg.sources[i].stale_s))
      heat_load += rt[i].load;
    if (sourceDegraded(i, now_ms))
      degraded = true;
    if (sourceTurbo(i, now_ms))
      want_turbo = true;
    if (rt[i].has_supply && sourceValueFresh(cfg.sources[i].supply_addr, rt[i].supply_ms, now_ms, cfg.sources[i].stale_s) &&
        rt[i].supply > supply)
      supply = rt[i].supply;
    if (!cfg.sources[i].load_addr.length() && rt[i].has_relative && sourceValueFresh(cfg.sources[i].relative_addr, rt[i].relative_ms, now_ms, cfg.sources[i].stale_s) &&
        rt[i].relative > relative)
      relative = rt[i].relative;
  }

  relative = max(relative, heat_load * 100.0f / cfg.load_capacity);
  target_heat_load = heat_load;

  switch (turbo_state) {
    case FBM_TURBO_OFF:
      if (want_turbo && (turbo_change_s == 0 ||
          (uint32_t)(now_s - turbo_change_s) >= cfg.turbo_cooldown_s)) {
        turbo_state = FBM_TURBO_ON;
        turbo_change_s = now_s;
      }
      break;
    case FBM_TURBO_ON:
      if (!want_turbo || (uint32_t)(now_s - turbo_change_s) >= cfg.turbo_max_s) {
        turbo_state = FBM_TURBO_COOLDOWN;
        turbo_change_s = now_s;
      }
      break;
    case FBM_TURBO_COOLDOWN:
      if ((uint32_t)(now_s - turbo_change_s) >= cfg.turbo_cooldown_s) {
        turbo_state = FBM_TURBO_OFF;
        turbo_change_s = now_s;
      }
      break;
  }

  if (demand && supply < cfg.supply_min_c)
    supply = cfg.supply_min_c;
  if (turbo_state == FBM_TURBO_ON && supply < cfg.supply_turbo_c)
    supply = cfg.supply_turbo_c;
  float cap = turbo_state == FBM_TURBO_ON ? cfg.supply_turbo_c : cfg.supply_max_c;
  if (degraded && cap > cfg.supply_degraded_cap_c)
    cap = cfg.supply_degraded_cap_c;
  if (supply > cap)
    supply = cap;
  if (relative > 100.0f)
    relative = 100.0f;

  bool requested_enable = demand && supply > 0.0f;
  target_reason = requested_enable ? "demand" : "no_demand_or_stale";
#if defined(BOILER_CTRL_SMALL_DEMAND_LOAD)
  // A low supply request weighs less than the same load asking for hot water.
  // Start after sustained demand, even if it remains small.
  const float supply_span = max(1.0f, cfg.supply_max_c - cfg.supply_min_c);
  const float supply_fraction = constrain((supply - cfg.supply_min_c) / supply_span, 0.0f, 1.0f);
  const float start_load = heat_load * (0.25f + 0.75f * supply_fraction);
  if (requested_enable && !target_enable && !want_turbo &&
      start_load < BOILER_CTRL_SMALL_DEMAND_LOAD) {
    if (!small_demand_since_s) small_demand_since_s = now_s;
    if (cfg.small_demand_delay_s && now_s - small_demand_since_s < cfg.small_demand_delay_s) {
      requested_enable = false;
      target_reason = "small_demand_wait";
    }
  } else {
    small_demand_since_s = 0;
  }
#endif
  if (requested_enable != target_enable) {
    uint32_t in_state = (uint32_t)(now_s - state_since_s);
    if (requested_enable && !target_enable && in_state < cfg.min_off_s) {
      requested_enable = false;
      supply = 0.0f;
      relative = 0.0f;
      target_reason = "min_off";
    } else if (!requested_enable && target_enable && demand && in_state < cfg.min_on_s) {
      requested_enable = true;
      if (supply < cfg.supply_min_c) supply = cfg.supply_min_c;
      target_reason = "min_on";
    }
  }

  if (requested_enable != target_enable) {
    const uint32_t state_elapsed_s = (uint32_t)(now_s - state_since_s);
    target_enable = requested_enable;
    if (target_enable) {
      cycle_off_s = state_elapsed_s;
      cycle_count++;
    } else {
      cycle_on_s = state_elapsed_s;
    }
    state_since_s = now_s;
  }

  if (target_enable && strcmp(target_reason, "min_on") != 0) {
    if (supply > held_supply || hold_until_s == 0) {
      held_supply = supply;
      hold_until_s = now_s + cfg.lower_hold_s;
    } else if (!maintenance_mode && supply < held_supply && now_s < hold_until_s) {
      supply = held_supply;
      mode = FBM_MODE_HOLD;
    } else if (supply < held_supply) {
      held_supply = supply;
    }
  } else if (!target_enable) {
    held_supply = 0.0f;
    hold_until_s = 0;
  }

  target_supply = target_enable ? supply : 0.0f;
  target_relative = target_enable ? relative : 0.0f;
  if (!target_enable) mode = FBM_MODE_OFF;
  else if (mode == FBM_MODE_HOLD) {}
  else if (degraded) mode = FBM_MODE_DEGRADED;
  else if (turbo_state == FBM_TURBO_ON) mode = FBM_MODE_TURBO;
  else mode = FBM_MODE_NORMAL;
}

bool FloorBoilerManagerModel::ownsTransport() const {
#ifdef MY_HOME_LINK
  return my_home_link_model && my_home_link_model->isBoilerOwner();
#else
  return true;
#endif
}

uint8_t FloorBoilerManagerModel::resultCode() const {
  if (!config_ok || !cfg.enabled || cfg.summer_mode || !ownsTransport())
    return 0;
#ifdef MY_HOME_LINK
  if (!networkManager_connected)
    return 0;
#endif
  return target_enable ? 2 : 1;
}

void FloorBoilerManagerModel::publish() {
#ifdef OPENTHERM
  const int8_t boiler_on = openThermModel ? openThermModel->boilerOn(target_enable) : -1;
  if (boiler_on != last_pub_boiler_on) {
    ModelSendSocket("boiler_ctrl.boiler_on", boiler_on < 0 ? "null" : (boiler_on ? "1" : "0"));
    last_pub_boiler_on = boiler_on;
  }
#endif
  uint32_t now_s = millis() / 1000UL;
  const uint32_t now_ms = millis();
  if (!maintenance_pub_ms || now_ms - maintenance_pub_ms >= 5000UL) {
    pub_value_t("lboiler_ctrl.maintenance_mode", maintenance_mode ? "1" : "0");
    ModelRefreshLocalStart("boiler_ctrl.maintenance_mode", maintenance_mode ? "1" : "0");
    maintenance_pub_ms = now_ms;
  }
  const uint32_t cycle_state_s = (uint32_t)(now_s - state_since_s);
  int16_t supply_d10 = (int16_t)roundf(target_supply * 10.0f);
  int16_t relative_d10 = (int16_t)roundf(target_relative * 10.0f);
  int16_t supply_delta_d10 = (int16_t)roundf(cfg.supply_delta_c * 10.0f);
  int16_t relative_delta_d10 = (int16_t)roundf(cfg.relative_delta_percent * 10.0f);

  bool state_changed = !last_pub_valid || target_enable != last_pub_enable;
  bool mode_changed = !last_pub_valid || mode != last_pub_mode || turbo_state != last_pub_turbo;
  const bool owns_transport = ownsTransport();
  bool interval_due = !last_pub_valid ||
      (uint32_t)(now_s - last_publish_s) >= cfg.publish_min_interval_s;
  bool heartbeat_due = cfg.publish_heartbeat_s != 0 && last_pub_valid &&
      (uint32_t)(now_s - last_full_publish_s) >= cfg.publish_heartbeat_s;
  bool supply_changed = !last_pub_valid ||
      abs((int)supply_d10 - (int)last_pub_supply_d10) >= supply_delta_d10;
  bool relative_changed = !last_pub_valid ||
      abs((int)relative_d10 - (int)last_pub_relative_d10) >= relative_delta_d10;

  bool send_enable = state_changed || heartbeat_due;
  bool send_supply = target_enable &&
                     (state_changed || heartbeat_due || (interval_due && supply_changed));
  bool send_relative = state_changed || heartbeat_due || (interval_due && relative_changed);
  bool sent = false;

  auto publishCommand = [](const String& address, const String& value) {
#ifdef OPENTHERM
    if (address == "lopentherm.ch_enable" || address == "lopentherm.supply_set") {
      // OpenTherm renews its command timeout even when the value is unchanged.
      ModelRefreshLocalStart(address.substring(1), value);
      return;
    }
#endif
    pub_value_t(address, value);
  };

  if (send_enable) {
    if (owns_transport && cfg.out_enable_addr.length())
      publishCommand(cfg.out_enable_addr, target_enable ? cfg.enable_on_value : cfg.enable_off_value);
    if (cfg.state_enable_addr.length())
      pub_value_t(cfg.state_enable_addr, target_enable ? "1" : "0");
    if (cfg.feedback_enable_addr.length())
      pub_value_t(cfg.feedback_enable_addr, target_enable ? "1" : "0");
    if (cfg.state_enable_addr.text().startsWith("l"))
      ModelRefreshLocalStart(cfg.state_enable_addr.text().substring(1), target_enable ? "1" : "0");
    if (cfg.feedback_enable_addr.text().startsWith("l") && cfg.feedback_enable_addr != cfg.state_enable_addr)
      ModelRefreshLocalStart(cfg.feedback_enable_addr.text().substring(1), target_enable ? "1" : "0");
    // Public HA-bridge code; always kept in sync on state change.
    pub_value_t("lboiler_ctrl.heating_enable", target_enable ? "1" : "0");
    last_pub_enable = target_enable;
    sent = true;
  }
  if (send_supply) {
    if (owns_transport && cfg.out_supply_addr.length())
      publishCommand(cfg.out_supply_addr, String(target_supply, 1));
    if (cfg.state_supply_addr.length())
      pub_value_t(cfg.state_supply_addr, String(target_supply, 1));
    if (cfg.feedback_supply_addr.length())
      pub_value_t(cfg.feedback_supply_addr, String(target_supply, 1));
    // Public HA-bridge codes; keep dashboard values live.
    pub_value_t("lboiler_ctrl.supply", String(target_supply, 1));
    pub_value_t("lboiler_ctrl.target_temperature", String(target_supply, 1));
#ifdef MY_HOME_LINK_HA_BOILER_TEMP_STATE_TOPIC
    pub_value_t(MY_HOME_LINK_HA_BOILER_TEMP_STATE_TOPIC, String(target_supply, 1));
#endif
    last_pub_supply_d10 = supply_d10;
    sent = true;
  }
  // Publish the dashboard value even when the boiler is being switched off;
  // otherwise the WS value could remain at the previous non-zero supply.
  if (!send_supply && (state_changed || heartbeat_due || supply_changed)) {
    if (cfg.state_supply_addr.length())
      pub_value_t(cfg.state_supply_addr, String(target_supply, 1));
    if (cfg.feedback_supply_addr.length())
      pub_value_t(cfg.feedback_supply_addr, String(target_supply, 1));
    pub_value_t("lboiler_ctrl.supply", String(target_supply, 1));
    pub_value_t("lboiler_ctrl.target_temperature", String(target_supply, 1));
#ifdef MY_HOME_LINK_HA_BOILER_TEMP_STATE_TOPIC
    pub_value_t(MY_HOME_LINK_HA_BOILER_TEMP_STATE_TOPIC, String(target_supply, 1));
#endif
    last_pub_supply_d10 = supply_d10;
  }
  if (send_relative) {
    if (owns_transport && cfg.out_relative_addr.length() && !cfg.summer_mode)
      pub_value_t(cfg.out_relative_addr, String(target_relative, 1));
    if (cfg.state_relative_addr.length())
      pub_value_t(cfg.state_relative_addr, String(target_relative, 1));
    last_pub_relative_d10 = relative_d10;
    sent = true;
  }
  if (sent || heartbeat_due || state_changed || mode_changed) {
    if (cfg.state_turbo_addr.length())
      pub_value_t(cfg.state_turbo_addr, turbo_state == FBM_TURBO_ON ? "1" : "0");
    if (cfg.feedback_turbo_addr.length())
      pub_value_t(cfg.feedback_turbo_addr, turbo_state == FBM_TURBO_ON ? "1" : "0");
    if (cfg.state_mode_addr.length())
      pub_value_t(cfg.state_mode_addr, modeName(mode));
    if (cfg.feedback_mode_addr.length())
      pub_value_t(cfg.feedback_mode_addr, modeName(mode));
    if (cfg.state_quality_addr.length())
      pub_value_t(cfg.state_quality_addr,
                  mode == FBM_MODE_OFF ? "0" :
                  (mode == FBM_MODE_DEGRADED ? "3" : "1"));
  }
  const bool reason_changed = !last_pub_reason || strcmp(last_pub_reason, target_reason) != 0;
  if (state_changed || mode_changed || reason_changed || (interval_due && supply_changed)) {
    uint32_t hold_s = hold_until_s > now_s ? hold_until_s - now_s : 0;
    if (strcmp(target_reason, "min_off") == 0) {
      uint32_t elapsed = (uint32_t)(now_s - state_since_s);
      if (elapsed < cfg.min_off_s) hold_s = cfg.min_off_s - elapsed;
    } else if (strcmp(target_reason, "min_on") == 0) {
      uint32_t elapsed = (uint32_t)(now_s - state_since_s);
      if (elapsed < cfg.min_on_s) hold_s = cfg.min_on_s - elapsed;
    }
    to_debug(2, "BOILER_CTRL state",
             config.my_ip + " zone=aggregate on=" + String(target_enable ? 1 : 0) +
             " mode=" + modeName(mode) + " reason=" + target_reason +
             " supply=" + String(target_supply, 1) +
             " hold_s=" + String(hold_s));
  }
  last_pub_reason = target_reason;
  last_pub_mode = mode;
  last_pub_turbo = turbo_state;
  last_pub_valid = true;
  if (sent) {
    last_publish_s = now_s;
    if (state_changed || heartbeat_due)
      last_full_publish_s = now_s;
  }
  const uint8_t result = resultCode();
  if (last_published_result != result) {
    pub_value_t("lboiler_ctrl.result", result);
    last_published_result = result;
    result_pub_ms = now_ms;
  } else if (now_ms - result_pub_ms >= 5000UL) {
    ModelRefreshLocalStart("boiler_ctrl.result", String(result));
    result_pub_ms = now_ms;
  }
  const bool command_error = !config_ok || !cfg.enabled || cfg.summer_mode || !networkManager_connected;
  const bool first_diagnostics = last_diagnostic_error < 0;
  const bool diagnostics_due = first_diagnostics || now_s - diagnostics_pub_s >= 10;
  const bool error_changed = first_diagnostics || last_diagnostic_error != command_error ||
    (command_error && reason_changed);
  if (first_diagnostics || last_diagnostic_online != networkManager_connected)
    pub_value_t("lboiler_ctrl.online", networkManager_connected ? 1 : 0);
  if (first_diagnostics || last_diagnostic_config_ok != config_ok)
    pub_value_t("lboiler_ctrl.config_ok", config_ok ? 1 : 0);
  if (first_diagnostics)
    pub_value_t("lboiler_ctrl.last_reset", (int)esp_reset_reason());
  if (mode_changed || first_diagnostics)
    pub_value_t("lboiler_ctrl.status", modeName(mode));
  if (error_changed) {
    pub_value_t("lboiler_ctrl.error", command_error ? target_reason : "");
    pub_value_t("lboiler_ctrl.error_code", command_error ? target_reason : "ok");
    pub_value_t("lboiler_ctrl.error_level", command_error ? 2 : 0);
    pub_value_t("lboiler_ctrl.command_status", command_error ? "ERROR" : "ACK");
    pub_value_t("lboiler_ctrl.command_error", command_error ? target_reason : "");
  }
  if (target_heat_load != last_diagnostic_load)
    pub_value_t("lboiler_ctrl.heat_load", String(target_heat_load, 3));
  if (relative_d10 != last_diagnostic_relative)
    pub_value_t("lboiler_ctrl.relative_load", String(target_relative, 1));
  if (state_changed)
    pub_value_t("lboiler_ctrl.cycle_count", cycle_count);
  if (diagnostics_due || state_changed) {
    diagnostics_pub_s = now_s;
    pub_value_t("lboiler_ctrl.uptime", now_s);
    pub_value_t("lboiler_ctrl.last_ack_age_s", now_s - last_publish_s);
    pub_value_t("lboiler_ctrl.cycle_on_s", target_enable ? cycle_state_s : cycle_on_s);
    pub_value_t("lboiler_ctrl.cycle_off_s", target_enable ? cycle_off_s : cycle_state_s);
  }
  last_diagnostic_online = networkManager_connected;
  last_diagnostic_config_ok = config_ok;
  last_diagnostic_error = command_error;
  last_diagnostic_load = target_heat_load;
  last_diagnostic_relative = relative_d10;
}

void FloorBoilerManagerModel::loopSecond() {
  const uint32_t now_ms = millis();
  if (config_ok && (last_published_summer != cfg.summer_mode ||
                    now_ms - summer_pub_ms >= 5000UL)) {
    if (last_published_summer != cfg.summer_mode)
      pub_value_t("lboiler_ctrl.summer_mode", cfg.summer_mode ? "1" : "0");
#ifdef MY_HOME_LINK
    ModelRefreshLocalStart("boiler_ctrl.summer_mode", cfg.summer_mode ? "1" : "0");
#else
    pub_value_t("lfloor_heating.summer_command", cfg.summer_mode ? "1" : "0");
#endif
    last_published_summer = cfg.summer_mode;
    summer_pub_ms = now_ms;
  }
  const bool owns_transport = ownsTransport();
  bool network_online = true;
#ifdef MY_HOME_LINK
  network_online = networkManager_connected;
#endif
  if (!config_ok || !cfg.enabled || cfg.summer_mode || !owns_transport || !network_online) {
    target_reason = !owns_transport ? "not_owner" :
                    (!network_online ? "network_offline" :
                    (cfg.summer_mode ? "summer" : "disabled_or_invalid"));
#if defined(BOILER_CTRL_SMALL_DEMAND_LOAD)
    small_demand_since_s = 0;
#endif
    turbo_state = FBM_TURBO_OFF;
    held_supply = 0.0f;
    hold_until_s = 0;
    maintenance_mode = false;
    if (target_enable) state_since_s = millis() / 1000UL;
    target_enable = false;
    target_supply = 0.0f;
    target_heat_load = 0.0f;
      target_relative = 0.0f;
    mode = FBM_MODE_OFF;
    publish();
    return;
  }
  uint32_t now_s = millis() / 1000UL;
  if (last_tick_s == now_s)
    return;
  last_tick_s = now_s;
  mode = FBM_MODE_OFF;
  compute(now_s);
  publish();
}

const char* FloorBoilerManagerModel::modeName(uint8_t m) const {
  switch (m) {
    case FBM_MODE_OFF:      return "off";
    case FBM_MODE_NORMAL:   return "normal";
    case FBM_MODE_TURBO:    return "turbo";
    case FBM_MODE_HOLD:     return "hold";
    case FBM_MODE_DEGRADED: return "degraded";
  }
  return "?";
}

const char* FloorBoilerManagerModel::turboName(uint8_t t) const {
  switch (t) {
    case FBM_TURBO_OFF:      return "off";
    case FBM_TURBO_ON:       return "on";
    case FBM_TURBO_COOLDOWN: return "cooldown";
  }
  return "?";
}

bool FloorBoilerManagerModel::config_http(String url_) {
  if (url_ != "/" + url)
    return false;
  DynamicJsonDocument reply(FBM_JSON_BUF * 2);
  bool write = false;
  for (int i = 0; i < server.args(); i++) {
    String key = server.argName(i);
    if (key == "save_settings" || key == "save_sources" || key == "raw_json") {
      if (write || server.method() != HTTP_POST || (key == "raw_json" && server.args() != 1)) {
        server.send(400, "application/json", "{\"err\":\"Submit one boiler operation by POST.\"}");
        return true;
      }
      write = true;
    }
    if (!key.startsWith("out_") && !key.startsWith("state_") && !key.startsWith("feedback_"))
      continue;
    bool invalid = key.endsWith("[]");
    for (int j = 0; j < i; j++)
      if (key == server.argName(j)) invalid = true;
    if (invalid) {
      server.send(400, "application/json", "{\"err\":\"Invalid output address.\"}");
      return true;
    }
  }
  auto checkOutputs = [&](FloorBoilerManagerConfig& next, const JsonDocument* incoming) {
#define FBM_HTTP_ADDR(field) \
    if (incoming) { \
      if (!incoming->containsKey(#field)) next.field = cfg.field; \
      else if (!(*incoming)[#field].is<const char*>()) return false; \
    } else if (server.hasArg(#field)) next.field = server.arg(#field); \
    if (cfg.field.length() && next.field != cfg.field) return false
    FBM_HTTP_ADDR(out_enable_addr);
    FBM_HTTP_ADDR(out_supply_addr);
    FBM_HTTP_ADDR(out_relative_addr);
    FBM_HTTP_ADDR(state_enable_addr);
    FBM_HTTP_ADDR(state_supply_addr);
    FBM_HTTP_ADDR(state_relative_addr);
    FBM_HTTP_ADDR(state_turbo_addr);
    FBM_HTTP_ADDR(state_mode_addr);
    FBM_HTTP_ADDR(state_quality_addr);
    FBM_HTTP_ADDR(feedback_enable_addr);
    FBM_HTTP_ADDR(feedback_supply_addr);
    FBM_HTTP_ADDR(feedback_mode_addr);
    FBM_HTTP_ADDR(feedback_turbo_addr);
#undef FBM_HTTP_ADDR
    return true;
  };
  if (server.hasArg("save_settings")) {
    FloorBoilerManagerConfig next = cfg;
#define FBM_HTTP_STR(field) if (server.hasArg(#field)) next.field = server.arg(#field)
#define FBM_HTTP_INT(field) if (server.hasArg(#field)) next.field = server.arg(#field).toInt()
#define FBM_HTTP_FLOAT(field) if (server.hasArg(#field)) next.field = server.arg(#field).toFloat()
    if (server.hasArg("summer_mode")) next.summer_mode = server.arg("summer_mode").toInt() != 0;
    if (server.hasArg("enabled")) next.enabled = server.arg("enabled").toInt() != 0;
    if (!checkOutputs(next, nullptr)) {
      server.send(400, "application/json", "{\"err\":\"Output address is read-only.\"}");
      return true;
    }
    FBM_HTTP_STR(enable_on_value);
    FBM_HTTP_STR(enable_off_value);
    FBM_HTTP_FLOAT(supply_min_c);
    FBM_HTTP_FLOAT(supply_max_c);
    FBM_HTTP_FLOAT(supply_turbo_c);
    FBM_HTTP_FLOAT(supply_degraded_cap_c);
    FBM_HTTP_FLOAT(supply_delta_c);
    FBM_HTTP_FLOAT(load_capacity);
    FBM_HTTP_FLOAT(relative_delta_percent);
    FBM_HTTP_INT(min_on_s);
    FBM_HTTP_INT(min_off_s);
    FBM_HTTP_INT(small_demand_delay_s);
    FBM_HTTP_INT(lower_hold_s);
    FBM_HTTP_INT(turbo_max_s);
    FBM_HTTP_INT(turbo_cooldown_s);
    FBM_HTTP_INT(publish_min_interval_s);
    if (server.hasArg("publish_heartbeat_s"))
      next.publish_heartbeat_s = server.arg("publish_heartbeat_s").toInt();
#undef FBM_HTTP_STR
#undef FBM_HTTP_INT
#undef FBM_HTTP_FLOAT
    String verr;
    if (!validate(next, verr)) reply["err"] = verr;
    else {
      cfg = next;
      if (save() && saveState()) {
        config_ok = true;
        applyConfig();
        reply["msg"] = "Boiler manager saved";
        reply["refresh"] = true;
      } else reply["err"] = "save failed";
    }
  }
  if (server.hasArg("save_sources")) {
    FloorBoilerManagerConfig next = cfg;
    for (uint8_t i = 0; i < BOILER_CTRL_MAX_SOURCES; i++) {
      next.sources[i].name = "";
      next.sources[i].enable_addr = "";
      next.sources[i].supply_addr = "";
      next.sources[i].load_addr = "";
      next.sources[i].relative_addr = "";
      next.sources[i].turbo_addr = "";
      next.sources[i].quality_addr = "";
      next.sources[i].stale_s = 120;
      next.sources[i].enabled = false;
    }
    uint8_t name_i = 0, en_i = 0, en_a = 0, su_a = 0, re_a = 0, lo_a = 0, tu_a = 0, qu_a = 0, st_i = 0;
    for (int i = 0; i < server.args(); i++) {
      String a = server.argName(i);
      String v = server.arg(i);
      if ((a == "source" || a == "source[]") && name_i < BOILER_CTRL_MAX_SOURCES)
        next.sources[name_i++].name = v;
      else if ((a == "source_enabled" || a == "source_enabled[]") && en_i < BOILER_CTRL_MAX_SOURCES &&
               (v == "0" || v == "1"))
        next.sources[en_i++].enabled = v.toInt() != 0;
      else if ((a == "source_enable_addr" || a == "source_enable_addr[]") && en_a < BOILER_CTRL_MAX_SOURCES)
        next.sources[en_a++].enable_addr = v;
      else if ((a == "source_supply_addr" || a == "source_supply_addr[]") && su_a < BOILER_CTRL_MAX_SOURCES)
        next.sources[su_a++].supply_addr = v;
      else if ((a == "source_load_addr" || a == "source_load_addr[]") && lo_a < BOILER_CTRL_MAX_SOURCES)
        next.sources[lo_a++].load_addr = v;
      else if ((a == "source_relative_addr" || a == "source_relative_addr[]") && re_a < BOILER_CTRL_MAX_SOURCES)
        next.sources[re_a++].relative_addr = v;
      else if ((a == "source_turbo_addr" || a == "source_turbo_addr[]") && tu_a < BOILER_CTRL_MAX_SOURCES)
        next.sources[tu_a++].turbo_addr = v;
      else if ((a == "source_quality_addr" || a == "source_quality_addr[]") && qu_a < BOILER_CTRL_MAX_SOURCES)
        next.sources[qu_a++].quality_addr = v;
      else if ((a == "source_stale_s" || a == "source_stale_s[]") && st_i < BOILER_CTRL_MAX_SOURCES) {
        uint32_t s = v.toInt();
        if (s == 0) s = 120;
        if (s > 7200) s = 7200;
        next.sources[st_i++].stale_s = (uint16_t)s;
      } else if (a == "source" || a == "source[]" || a.startsWith("source_")) {
        server.send(400, "application/json", "{\"err\":\"Invalid source field or too many rows.\"}");
        return true;
      }
    }
    const bool clear = server.hasArg("clear_sources");
    if ((clear ? server.args() != 2 || server.arg("clear_sources") != "1" : !name_i) ||
        en_i != name_i || en_a != name_i || su_a != name_i || re_a != name_i ||
        lo_a != name_i || tu_a != name_i || qu_a != name_i || st_i != name_i) {
      server.send(400, "application/json", "{\"err\":\"Check all source columns.\"}");
      return true;
    }
    next.source_count = name_i;
    String verr;
    if (!validate(next, verr)) reply["err"] = verr;
    else {
      cfg = next;
      if (save() && saveState()) {
        config_ok = true;
        applyConfig();
        reply["msg"] = "Sources saved";
        reply["refresh"] = true;
      } else {
        mqttRequestTopics();
        reply["err"] = "save failed";
      }
    }
  }
  if (server.hasArg("raw_json")) {
    DynamicJsonDocument incoming(FBM_JSON_BUF);
    DeserializationError e = deserializeJson(incoming, server.arg("raw_json"));
    if (e) {
      reply["err"] = String("parse: ") + e.c_str();
    } else {
      FloorBoilerManagerConfig tmp;
      setDefaults(tmp);
      parseConfig(incoming, tmp);
      if (!checkOutputs(tmp, &incoming)) {
        server.send(400, "application/json", "{\"err\":\"Output address is read-only.\"}");
        return true;
      }
      String verr;
      if (!validate(tmp, verr)) reply["err"] = verr;
      else {
        cfg = tmp;
        if (save() && saveState()) {
          config_ok = true;
          applyConfig();
          reply["msg"] = "saved";
        } else {
          mqttRequestTopics();
          reply["err"] = "save failed";
        }
      }
    }
  }

  reply["config_ok"] = config_ok;
  reply["enabled"] = cfg.enabled;
  reply["summer_mode"] = cfg.summer_mode ? 1 : 0;
  reply["boiler_on"] = target_enable;
  reply["result"] = resultCode();
  reply["supply"] = target_supply;
  reply["heat_load"] = target_heat_load;
  reply["relative"] = target_relative;
  reply["mode"] = modeName(mode);
  reply["turbo"] = turboName(turbo_state);
  reply["hold_left_s"] = hold_until_s > millis() / 1000UL ? hold_until_s - millis() / 1000UL : 0;
  reply["last_publish_age_s"] = last_pub_valid ? (millis() / 1000UL) - last_publish_s : 0;
  reply["cycle_count"] = cycle_count;
  reply["cycle_on_s"] = target_enable ? (millis() / 1000UL - state_since_s) : cycle_on_s;
  reply["cycle_off_s"] = target_enable ? cycle_off_s : (millis() / 1000UL - state_since_s);
  reply["source_count"] = cfg.source_count;
  reply["out_enable_addr"] = cfg.out_enable_addr;
  reply["out_supply_addr"] = cfg.out_supply_addr;
  reply["out_relative_addr"] = cfg.out_relative_addr;
  reply["state_enable_addr"] = cfg.state_enable_addr;
  reply["state_supply_addr"] = cfg.state_supply_addr;
  reply["state_relative_addr"] = cfg.state_relative_addr;
  reply["state_turbo_addr"] = cfg.state_turbo_addr;
  reply["state_mode_addr"] = cfg.state_mode_addr;
  reply["state_quality_addr"] = cfg.state_quality_addr;
  reply["feedback_enable_addr"] = cfg.feedback_enable_addr;
  reply["feedback_supply_addr"] = cfg.feedback_supply_addr;
  reply["feedback_mode_addr"] = cfg.feedback_mode_addr;
  reply["feedback_turbo_addr"] = cfg.feedback_turbo_addr;
  reply["enable_on_value"] = cfg.enable_on_value;
  reply["enable_off_value"] = cfg.enable_off_value;
  reply["supply_min_c"] = cfg.supply_min_c;
  reply["supply_max_c"] = cfg.supply_max_c;
  reply["supply_turbo_c"] = cfg.supply_turbo_c;
  reply["supply_degraded_cap_c"] = cfg.supply_degraded_cap_c;
  reply["supply_delta_c"] = cfg.supply_delta_c;
  reply["load_capacity"] = cfg.load_capacity;
  reply["relative_delta_percent"] = cfg.relative_delta_percent;
  reply["min_on_s"] = cfg.min_on_s;
  reply["min_off_s"] = cfg.min_off_s;
  reply["small_demand_delay_s"] = cfg.small_demand_delay_s;
  reply["lower_hold_s"] = cfg.lower_hold_s;
  reply["turbo_max_s"] = cfg.turbo_max_s;
  reply["turbo_cooldown_s"] = cfg.turbo_cooldown_s;
  reply["publish_min_interval_s"] = cfg.publish_min_interval_s;
  reply["publish_heartbeat_s"] = cfg.publish_heartbeat_s;
  JsonArray src_name = reply.createNestedArray("source");
  JsonArray src_enabled = reply.createNestedArray("source_enabled");
  JsonArray src_enable_addr = reply.createNestedArray("source_enable_addr");
  JsonArray src_supply_addr = reply.createNestedArray("source_supply_addr");
  JsonArray src_load_addr = reply.createNestedArray("source_load_addr");
  JsonArray src_relative_addr = reply.createNestedArray("source_relative_addr");
  JsonArray src_turbo_addr = reply.createNestedArray("source_turbo_addr");
  JsonArray src_quality_addr = reply.createNestedArray("source_quality_addr");
  JsonArray src_stale_s = reply.createNestedArray("source_stale_s");
  for (uint8_t i = 0; i < cfg.source_count; i++) {
    src_name.add(cfg.sources[i].name);
    src_enabled.add(cfg.sources[i].enabled ? 1 : 0);
    src_enable_addr.add(cfg.sources[i].enable_addr);
    src_supply_addr.add(cfg.sources[i].supply_addr);
    src_load_addr.add(cfg.sources[i].load_addr);
    src_relative_addr.add(cfg.sources[i].relative_addr);
    src_turbo_addr.add(cfg.sources[i].turbo_addr);
    src_quality_addr.add(cfg.sources[i].quality_addr);
    src_stale_s.add(cfg.sources[i].stale_s);
  }
  JsonArray sources = reply.createNestedArray("sources");
  uint32_t now_ms = millis();
  for (uint8_t i = 0; i < cfg.source_count; i++) {
    JsonObject s = sources.createNestedObject();
    s["source_index"] = i;
    s["enabled"] = cfg.sources[i].enabled;
    s["name"] = cfg.sources[i].name;
    s["enable_addr"] = cfg.sources[i].enable_addr;
    s["supply_addr"] = cfg.sources[i].supply_addr;
    s["load_addr"] = cfg.sources[i].load_addr;
    s["relative_addr"] = cfg.sources[i].relative_addr;
    s["turbo_addr"] = cfg.sources[i].turbo_addr;
    s["quality_addr"] = cfg.sources[i].quality_addr;
    s["stale_s"] = cfg.sources[i].stale_s;
    s["active"] = sourceActive(i, now_ms);
    s["degraded"] = sourceDegraded(i, now_ms);
    s["heat_load"] = rt[i].has_load && sourceValueFresh(cfg.sources[i].load_addr, rt[i].load_ms, now_ms, cfg.sources[i].stale_s) ? rt[i].load : 0.0f;
    s["supply"] = rt[i].supply;
    s["relative"] = rt[i].relative;
    s["turbo"] = rt[i].turbo;
    s["quality"] = rt[i].quality;
  }
  String out;
  serializeJson(reply, out);
  server.send(200, "application/json", out);
  return true;
}

void FloorBoilerManagerModel::val(JsonDocument& root) {
  JsonObject head = root.createNestedObject();
  head["title"] = "Boiler";
  head["href"] = "/#" + url;
  JsonArray values = head.createNestedArray("data");
  auto text = [&](const String& code, const String& value) {
    JsonObject item = values.createNestedObject();
    item["code"] = code; item["local"] = "l" + code; item["type"] = "in.text"; item["val"] = value;
  };
  auto integer = [&](const String& code, int value) {
    JsonObject item = values.createNestedObject();
    item["code"] = code; item["local"] = "l" + code; item["type"] = "in.int"; item["val"] = value;
  };
  auto analog = [&](const String& code, float value, const char* unit) {
    JsonObject item = values.createNestedObject();
    item["code"] = code; item["local"] = "l" + code; item["type"] = "in.analog"; item["val"] = value; item["unit"] = unit;
#ifdef MY_HOME_LINK_HA_BOILER_TEMP_STATE_TOPIC
    if (code.endsWith(".supply") || code.endsWith(".target_temperature")) {
      String supply_mqtt = MY_HOME_LINK_HA_BOILER_TEMP_STATE_TOPIC;
      if (supply_mqtt.startsWith("m")) supply_mqtt = supply_mqtt.substring(1);
      item["mqtt"] = supply_mqtt;
    }
#endif
  };
  const String base = String(FBM_VALUE_PREFIX) + ".";
  const bool command_error = !config_ok || !cfg.enabled || cfg.summer_mode || !networkManager_connected;
  JsonObject summer = values.createNestedObject();
  summer["code"] = base + "summer_mode";
  summer["local"] = "l" + base + "summer_mode";
  summer["type"] = "out.digital";
  summer["val"] = cfg.summer_mode ? 1 : 0;
  integer(base + "online", networkManager_connected ? 1 : 0);
  integer(base + "uptime", millis() / 1000UL);
  integer(base + "last_reset", (int)esp_reset_reason());
  integer(base + "config_ok", config_ok ? 1 : 0);
  text(base + "status", modeName(mode));
  text(base + "error", command_error ? target_reason : "");
  text(base + "error_code", command_error ? target_reason : "ok");
  integer(base + "error_level", command_error ? 2 : 0);
  integer(base + "heating_enable", target_enable ? 1 : 0);
  integer(base + "result", resultCode());
  analog(base + "target_temperature", target_supply, "°C");
  analog(base + "supply", target_supply, "°C");
  analog(base + "heat_load", target_heat_load, "load");
  analog(base + "relative_load", target_relative, "%");
  integer(base + "enable", target_enable ? 1 : 0);
#ifdef OPENTHERM
  JsonObject boiler_on = values.createNestedObject();
  boiler_on["code"] = base + "boiler_on";
  boiler_on["type"] = "in.digital";
  const int8_t on = openThermModel ? openThermModel->boilerOn(target_enable) : -1;
  if (on < 0) boiler_on["val"] = nullptr;
  else boiler_on["val"] = on != 0;
#endif
  analog(base + "relative", target_relative, "%");
  integer(base + "turbo", turbo_state == FBM_TURBO_ON ? 1 : 0);
  text(base + "mode", modeName(mode));
  text(base + "command_status", command_error ? "ERROR" : (last_pub_valid ? "ACK" : "PENDING"));
  text(base + "command_error", command_error ? target_reason : "");
  integer(base + "last_ack_age_s", last_pub_valid ? (millis() / 1000UL) - last_publish_s : 0);
}

void FloorBoilerManagerModel::haDiscovery(bool remove) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (!cfg.state_supply_addr.text().startsWith("m"))
    return;
  String devId = url;
  devId.replace("-", "_");
  String oid = devId + "_supply";
  if (remove) {
    haDiscoveryRemove("sensor", oid);
    return;
  }
  DynamicJsonDocument p(512);
  p["name"] = String(name) + " target supply";
  p["state_topic"] = cfg.state_supply_addr.text().substring(1);
  p["unit_of_measurement"] = "°C";
  p["device_class"] = "temperature";
  p["icon"] = "mdi:boiler";
  haDiscoveryPublish("sensor", oid, p, devId, name);
#endif
}

void BOILER_CTRL_Model_init() {
  addModel(new FloorBoilerManagerModel());
}
