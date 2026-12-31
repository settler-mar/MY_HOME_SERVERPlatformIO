/**
 * Floor heating controller: zone aggregation, sensor diagnostics and
 * fallback modes, valve control, turbo request, pump and boiler demand.
 * Remote MY_HOME_LINK values are consumed through the normal local bus.
 */

#ifndef FLOOR_HEATING_MAX_ZONES
#define FLOOR_HEATING_MAX_ZONES 12
#endif

#include <esp_system.h>

#ifndef FLOOR_HEATING_MAX_REMOTE_NODES
#define FLOOR_HEATING_MAX_REMOTE_NODES 12
#endif

#ifndef FLOOR_HEATING_FLOORS_PER_ZONE
#define FLOOR_HEATING_FLOORS_PER_ZONE 3
#endif

#ifndef FLOOR_HEATING_AIRS_PER_ZONE
#define FLOOR_HEATING_AIRS_PER_ZONE 3
#endif

#define FLOOR_HEATING_CONFIG_VERSION 1
#define FLOOR_HEATING_CONFIG_PATH    "/config/floor_heating.json"
#define FLOOR_HEATING_CONFIG_TMP     "/config/floor_heating.tmp"
#define FLOOR_HEATING_CONFIG_BAK     "/config/floor_heating.bak"
#define FLOOR_HEATING_STATE_PATH     "/config/floor_heating_state.json"
#define FLOOR_HEATING_STATE_BAK      "/config/floor_heating_state.bak"
#define FLOOR_HEATING_JSON_BUF       24576
#define FLOOR_HEATING_HTTP_BUF       16384

enum FloorHeatingFallback : uint8_t {
  FH_FB_CLOSE = 0,
  FH_FB_HOLD_LAST,
  FH_FB_LIMITED_HEAT,
  FH_FB_CYCLIC,
  FH_FB_ANTIFREEZE
};

enum FloorHeatingValveType : uint8_t {
  FH_VALVE_NC = 0,
  FH_VALVE_NO = 1
};

enum FloorHeatingAggregate : uint8_t {
  FH_AGG_AVERAGE = 0,
  FH_AGG_MAX = 1,
  // Conservative control for a multi-sensor zone: heat against the coldest
  // usable sensor while the independent safety guard still uses the hottest.
  FH_AGG_BALANCED = 2
};

enum FloorHeatingZoneState : uint8_t {
  FH_ZS_DISABLED = 0,
  FH_ZS_IDLE,
  FH_ZS_WAIT_OPEN,
  FH_ZS_HEATING,
  FH_ZS_WAIT_CLOSE,
  FH_ZS_DEGRADED,
  FH_ZS_FAULT
};

enum FloorHeatingQuality : uint8_t {
  FH_Q_UNKNOWN = 0,
  FH_Q_VALID,
  FH_Q_STALE,
  FH_Q_DEGRADED,
  FH_Q_FAULT
};

#define FH_Q_GOOD_STREAK  3   // consecutive valid samples required to recover
#define FH_BAD_READ_TOLERANCE 3 // bad samples ignored before quality recovery resets
#define FH_RATE_MAX_C_PER_S 0.5f  // sensors cannot jump faster than this
#define FH_FLOOR_TARGET_MIN_C 20.0f
#define FH_FLOOR_TARGET_STEP_C 0.10f
#define FH_FLOOR_BALANCE_LIMIT_C 1.0f
#define FH_FLOOR_AIR_GAIN 1.5f
#define FH_FLOOR_BALANCE_GAIN 0.25f

enum FloorHeatingBlock : uint8_t {
  FH_BLK_NONE = 0,
  FH_BLK_DISABLED,
  FH_BLK_NO_VALVE,
  FH_BLK_AIR_LOST,
  FH_BLK_FLOOR_LOST,
  FH_BLK_FLOOR_OVERHEAT,
  FH_BLK_FLOOR_EMERGENCY,
  FH_BLK_MIN_CLOSE,
  FH_BLK_MIN_OPEN,
  FH_BLK_SETPOINT,
  FH_BLK_FAULT,
  FH_BLK_BACKUP_AIR,
  FH_BLK_BACKUP_FLOOR,
  FH_BLK_SAFE,
  FH_BLK_MANUAL,
  FH_BLK_EXERCISE,
  FH_BLK_BOILER_INTERLOCK
};

#ifdef OPENTHERM
void writeOpenThermTelemetry(JsonObject item);
#endif

#define FH_MANUAL_MAX_S 3600  // hard cap for any service override

struct FloorHeatingSensorRuntime {
  uint32_t last_ms;      // last accepted sample timestamp
  uint32_t prev_ms;      // ts of the sample before last_ms (rate denom)
  float    value;        // last accepted
  float    prev_value;   // previous accepted (for rate check)
  uint8_t  quality;      // sticky FH_Q_*
  uint8_t  good_streak;  // consecutive valid samples since last downgrade
  uint8_t  stuck_count;  // consecutive identical samples
  uint8_t  bad_streak;   // consecutive rejected/invalid samples
};

struct FloorHeatingZoneRuntime {
  FloorHeatingSensorRuntime air;
  FloorHeatingSensorRuntime air_raw[FLOOR_HEATING_AIRS_PER_ZONE];
  FloorHeatingSensorRuntime floor;  // aggregate across floor_raw[]
  FloorHeatingSensorRuntime floor_raw[FLOOR_HEATING_FLOORS_PER_ZONE];
  float    floor_safety_max;
  bool     floor_safety_valid;
  uint32_t state_since_s;
  uint32_t valve_change_s;
  uint32_t fallback_entered_s;  // 0 = not in fallback
  uint32_t manual_until_s;      // 0 = auto
  uint32_t last_valve_open_s;   // last time valve was commanded open
  uint32_t last_valve_pub_s;
  uint32_t valve_motion_since_ms;
  uint32_t valve_motion_total_ms;
  uint32_t valve_motion_left_ms;
  uint32_t last_mqtt_sensor_pub_s;
  uint32_t last_calc_pub_s;
  uint8_t  state;
  uint8_t  block;
  bool     valve_cmd;
  bool     maintenance_valve;
  bool     maintenance_reached;
  bool     normal_request;
  bool     manual_cmd;
  bool     exercise_active;     // active exercise cycle (not plain manual)
  bool     valve_motion_open;
  bool     valve_motion_known;
  bool     valve_motion_started;
  bool     last_pub_phys;
  bool     last_pub_valid;
  float    floor_target_c;       // calculated target used by the floor loop
};

struct FloorHeatingZoneDiagnostics {
  String floorTemperature;
  String airTemperature;
  String setpoint;
  String floorTarget;
  uint8_t airQuality = 0;
  uint8_t floorQuality = 0;
  bool enabled = false;
  const char* valveState = nullptr;
  const char* controlMode = nullptr;
  int32_t valveMotionSeconds = -1;
  bool valid = false;
};

struct FloorHeatingZone {
  String   name;
  SignalAddress air_addrs[FLOOR_HEATING_AIRS_PER_ZONE];
  uint8_t  air_sensor_count;
  SignalAddress floor_addrs[FLOOR_HEATING_FLOORS_PER_ZONE];
  uint8_t  floor_sensor_count;
  uint8_t  air_aggregate;
  uint8_t  floor_aggregate;
  SignalAddress valve_addr;
  float    load_coefficient;
  float    supply_error_span_c;
  float    setpoint_c;
  float    hyst_on_c;
  float    hyst_off_c;
  float    floor_max_c;
  float    floor_emergency_c;
  uint16_t valve_min_open_s;
  uint16_t valve_min_close_s;
  uint16_t valve_actuator_open_s;
  uint16_t air_stale_s;
  uint16_t air_degraded_s;
  uint16_t air_offline_s;
  uint16_t floor_stale_s;
  uint16_t floor_degraded_s;
  uint16_t floor_offline_s;
  uint16_t fallback_max_s;
  uint16_t exercise_interval_days;  // 0 = disabled
  uint16_t exercise_duration_s;
  float    backup_setpoint_offset_c;
  float    backup_floor_margin_c;
  int8_t   backup_air_zone;    // -1 = no cross-zone backup
  int8_t   backup_floor_zone;  // -1 = no cross-zone backup
  uint8_t  fallback_air_lost;
  uint8_t  fallback_floor_lost;
  uint8_t  fallback_both_lost;
  uint8_t  valve_type;
  bool     enabled;
  bool     turbo_allowed;
};

struct FloorHeatingConfig {
  String   floor_name;
  SignalAddress pump_addr;
  bool     boiler_feedback_enabled;
  // Optional interlock from BOILER_CTRL.  When configured, a
  // missing or false feedback is fail-safe: logical heating demand is
  // suppressed and valves are driven to their closed state.
  SignalAddress boiler_feedback_addr;
  uint16_t boiler_feedback_stale_s;
  bool     with_master;
  SignalAddress master_result_addr;
  bool     summer_mode;
  bool     maintenance_mode;
  uint16_t maintenance_delay_s;
  String   ha_mqtt_prefix;  // when non-empty, mirror aggregates to MQTT and publish HA discovery
  float    supply_min_c;
  float    supply_max_c;
  float    supply_max_turbo_c;
  float    supply_max_rate_c_per_min;
  uint16_t pump_postrun_s;
  uint16_t pump_startup_delay_s;
  uint32_t pump_exercise_period_s;
  uint16_t pump_exercise_duration_s;
  uint16_t pump_min_run_s;
  uint16_t pump_min_idle_s;
  uint8_t  version;
  uint8_t  zone_count;
  FloorHeatingZone zones[FLOOR_HEATING_MAX_ZONES];
};

class FloorHeatingModel : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override;
#endif
  FloorHeatingModel();
  void loop();
  void loopSecond();
  void dataIn(const String &addr, const String &val);
  bool config_http(String url);
  void val(JsonDocument& root);
  bool socketValuesPage(JsonDocument &root, size_t page) override;
  void haDiscovery(bool remove);

private:
  void configJson();
  void setDefaults(FloorHeatingConfig& c) const;
  bool readConfig(const String& path, JsonDocument& root, FloorHeatingConfig& tmp) const;
  bool load(bool matchState = false);
  bool save();
  bool readState(const String& path, JsonDocument& root) const;
  bool loadState(FloorHeatingConfig* backupConfig = nullptr, bool legacyPair = false);
  bool saveState();
  bool boundState = false;
  bool recoveredState = false;
  bool recoveredConfig = false;
  void requestSave(bool config_changed = false);
  void flushPendingSave();
  bool validate(const FloorHeatingConfig& c, String& err) const;
  void serializeConfig(JsonDocument& root) const;
  void parseConfig(JsonDocument& root, FloorHeatingConfig& out) const;
  void applyConfig(const FloorHeatingConfig* next = nullptr);
  void resetRuntime(const FloorHeatingConfig* next = nullptr);
  bool parseTemp(const String& s, float lo, float hi, float& out) const;
  const char* boilerFeedbackState(uint32_t now_ms) const;
  bool masterResultFresh(uint32_t now_ms) const;
  void updateMaintenance(uint32_t now_s, bool heat_allowed);
  const char* heatingControl() const;
  const char* maintenanceStatus() const;
  void publishAggregates();
  bool estimatedValveOpen(const FloorHeatingZone& z, const FloorHeatingZoneRuntime& r) const;
  bool zoneCritical(const FloorHeatingZoneRuntime& r) const;
  const char* controlModeState(const FloorHeatingZone& z, const FloorHeatingZoneRuntime& r, uint32_t now_s) const;
  const char* valveState(const FloorHeatingZoneRuntime& r) const;
  int32_t valveMotionSeconds(const FloorHeatingZoneRuntime& r) const;
  void publishZoneDiagnostics(const String &localBase);
  bool parseResetToken(const String& value, uint8_t (&token)[16]) const;
  String resetReceipt(uint8_t zone) const;
  void writeValues(JsonDocument &root, bool aggregates, uint8_t firstZone, uint8_t endZone);
  void ingestSample(FloorHeatingSensorRuntime& s, uint32_t now_ms, float v) const;
  void tickSensor(FloorHeatingSensorRuntime& s, uint32_t now_ms,
                  uint16_t stale_s, uint16_t degraded_s, uint16_t fault_s) const;
  void aggregateSensors(FloorHeatingSensorRuntime& aggregate,
                        FloorHeatingSensorRuntime* sensors, uint8_t count,
                        uint8_t mode) const;
  bool sensorUsable(const FloorHeatingSensorRuntime& s) const;
  const char* qualityName(uint8_t q) const;
  void evaluateZone(const FloorHeatingZone& z, FloorHeatingZoneRuntime& rt,
                    const FloorHeatingSensorRuntime* backup_air,
                    const FloorHeatingSensorRuntime* backup_floor,
                    float floor_average_c,
                    uint32_t now_s, bool maintenance_request,
                    bool handover_hold) const;
  void driveValve(const FloorHeatingZone& z,
                  FloorHeatingZoneRuntime& rt);
  const char* stateName(uint8_t s) const;
  const char* blockName(uint8_t b) const;

  String baseJson = "/pages_base/floor_heating.json";
  FloorHeatingConfig cfg;
  FloorHeatingZoneRuntime rt[FLOOR_HEATING_MAX_ZONES];
  FloorHeatingZoneDiagnostics publishedZone[FLOOR_HEATING_MAX_ZONES];
  // Last accepted action per zone, RAM only. Reject immediate replays.
  uint8_t reset_tokens[FLOOR_HEATING_MAX_ZONES][16] = {};
  bool reset_token_seen[FLOOR_HEATING_MAX_ZONES] = {};
  bool config_ok;
  uint32_t last_tick_s;
  uint32_t last_uptime_pub_ms = 0;
  uint32_t last_pump_left_pub_ms = 0;
  int16_t agg_maintenance_temp_dc = INT16_MIN;
  int16_t agg_maintenance_target_dc = INT16_MIN;
  const char* agg_maintenance_status = nullptr;
  uint8_t agg_pump_state = 0;
  bool agg_online = false;
  bool agg_config_ok = false;

  // Last aggregates pushed to the local bus (for change-only publication).
#if defined(BOILER_CTRL) || defined(MY_HOME_LINK)
  uint32_t boiler_request_refresh_ms = 0;
#endif
  bool     agg_valid;
  float    agg_heat_load;
  uint8_t  agg_demand_percent;
  uint8_t  agg_open_valves = 0;
  uint8_t  agg_fault_zones = 0;
  uint8_t  agg_active_zones = 0;
  const char* agg_feedback_status = nullptr;
  bool     agg_feedback_seen = false;
  uint8_t  agg_quality;
  uint8_t  agg_error_level; // 0 = ok, 1 = warning, 2 = critical
  String   agg_error_code;
  String   agg_error_text;
  String   agg_status;
  bool     agg_turbo_req;
  float    floor_average_c;
  float    maintenance_average_c;
  float    maintenance_setpoint_c = -1.0f;
  bool     maintenance_heat;
  uint32_t maintenance_since_s;
  bool     maintenance_command = false;
  uint32_t maintenance_command_ms = 0;
  uint32_t maintenance_handover_until_s = 0;
  int16_t  agg_max_floor_dc;    // deci-°C, INT16_MIN = unknown
  int16_t  agg_max_air_err_dc;  // deci-°C, INT16_MIN = unknown
  int16_t  agg_boiler_temp_dc;
  bool     agg_boiler_enable;
  bool     agg_normal_request;
  bool     pump_cmd;
  uint32_t pump_demand_since_s;
  uint32_t pump_on_since_s;
  uint32_t pump_off_since_s;
  uint32_t pump_postrun_until_s;
  uint32_t pump_exercise_until_s;
  uint32_t pump_last_exercise_s;
  uint32_t last_pump_pub_s;
  bool     pump_last_pub_valid;
  bool     pump_last_pub_cmd;
  uint32_t boiler_feedback_ms;
  bool     boiler_feedback_seen;
  bool     boiler_feedback_enable;
  bool     force_relays_off;
  bool     master_link_online = true;
  uint8_t  master_result = 0;
  uint32_t master_result_ms = 0;
  bool     save_config_pending;
  bool     save_state_pending;
  bool     save_error;
  uint32_t save_since_ms;
  uint32_t save_revision;
  String   mqtt_zone_prefix;
#ifdef ESP32
  portMUX_TYPE save_mux = portMUX_INITIALIZER_UNLOCKED;
#endif
};

FloorHeatingModel::FloorHeatingModel() {
  name = "FLOOR_HEATING";
  url  = "floor_heating";
  config_ok = false;
  save_config_pending = save_state_pending = save_error = false;
  save_since_ms = save_revision = 0;

  last_tick_s = 0;
  agg_valid = false;
  agg_heat_load = 0.0f;
  agg_demand_percent = 0;
  agg_quality = FH_Q_UNKNOWN;
  agg_error_level = 0;
  agg_error_code = "ok";
  agg_error_text = "No errors";
  agg_status = "ok";
  agg_turbo_req = false;
  floor_average_c = -1.0f;
  maintenance_average_c = -1.0f;
  maintenance_heat = false;
  maintenance_since_s = 0;
  agg_max_floor_dc = INT16_MIN;
  agg_max_air_err_dc = INT16_MIN;
  agg_boiler_temp_dc = INT16_MIN;
  agg_boiler_enable = false;
  agg_normal_request = false;
  pump_cmd = false;
  pump_demand_since_s = 0;
  pump_on_since_s = 0;
  pump_off_since_s = 0;
  pump_postrun_until_s = 0;
  pump_exercise_until_s = 0;
  pump_last_exercise_s = 0;
  last_pump_pub_s = 0;
  pump_last_pub_valid = false;
  pump_last_pub_cmd = false;
  boiler_feedback_ms = 0;
  boiler_feedback_seen = false;
  boiler_feedback_enable = false;
  force_relays_off = false;
  setDefaults(cfg);
  resetRuntime();
  configJson();
  if (load()) {
    // Read both backup names before migrating settings from the old config.
    const bool migrate = !FileFS.exists(FLOOR_HEATING_STATE_PATH) &&
        !FileFS.exists(FLOOR_HEATING_STATE_PATH ".bak") && !FileFS.exists(FLOOR_HEATING_STATE_BAK);
    // A reset between the two writes may leave the matching config in .bak.
    const bool restored = loadState() || (!migrate && load(true));
    // Bind legacy state before marking its config. Never require a missing binding.
    if ((restored && (boundState || saveState())) || (migrate && saveState())) {
      if (!save()) {
        save_error = true;
        requestSave(true);
      }
    } else {
      save_error = true;
      if (migrate || restored)
        requestSave(false);
      to_debug(3, "FLOOR_HEATING state not restored or migrated");
    }
    config_ok = true;
    applyConfig();
    to_debug(2, "FLOOR_HEATING loaded zones", String(cfg.zone_count));
  } else {
    to_debug(3, "FLOOR_HEATING config invalid, outputs idle");
  }
}

void FloorHeatingModel::resetRuntime(const FloorHeatingConfig* next) {
  maintenance_average_c = -1.0f;
  maintenance_setpoint_c = -1.0f;
  maintenance_heat = false;
  maintenance_since_s = 0;
  for (uint8_t i = 0; i < FLOOR_HEATING_MAX_ZONES; i++) {
    FloorHeatingZoneRuntime& r = rt[i];
    publishedZone[i].valid = false;
    FloorHeatingSensorRuntime empty_s = { 0, 0, 0.0f, 0.0f, FH_Q_UNKNOWN, 0, 0, 0 };
    r.air = empty_s;
    for (uint8_t k = 0; k < FLOOR_HEATING_AIRS_PER_ZONE; k++)
      r.air_raw[k] = empty_s;
    r.floor = empty_s;
    for (uint8_t k = 0; k < FLOOR_HEATING_FLOORS_PER_ZONE; k++)
      r.floor_raw[k] = empty_s;
    r.floor_safety_max = 0.0f;
    r.floor_safety_valid = false;
    r.state_since_s = 0;
    r.valve_change_s = 0;
    r.fallback_entered_s = 0;
    r.manual_until_s = 0;
    r.last_valve_open_s = 0;
    r.last_valve_pub_s = 0;
    const FloorHeatingZone& zone = cfg.zones[i];
    // Keep the estimate only while the actuator and its travel time match.
    const bool same_valve = next && i < cfg.zone_count && i < next->zone_count &&
        zone.valve_addr.length() && zone.valve_addr == next->zones[i].valve_addr &&
        zone.valve_type == next->zones[i].valve_type &&
        zone.valve_actuator_open_s == next->zones[i].valve_actuator_open_s;
    if (!same_valve) {
      r.valve_motion_since_ms = 0;
      r.valve_motion_total_ms = 0;
      r.valve_motion_left_ms = 0;
      r.valve_motion_open = false;
      r.valve_motion_known = false;
      r.valve_motion_started = false;
    }
    r.last_mqtt_sensor_pub_s = 0;
    r.last_calc_pub_s = 0;
    r.state = FH_ZS_DISABLED;
    r.block = FH_BLK_DISABLED;
    r.valve_cmd = false;
    r.maintenance_valve = false;
    r.maintenance_reached = false;
    r.normal_request = false;
    r.manual_cmd = false;
    r.exercise_active = false;
    r.last_pub_phys = false;
    r.last_pub_valid = false;
    r.floor_target_c = 0.0f;
  }
}

void FloorHeatingModel::applyConfig(const FloorHeatingConfig* next) {
  resetRuntime(next);
  if (next) {
    cfg = *next;
    requestSave(true);
  }
  maintenance_command = false;
  maintenance_command_ms = 0;
  maintenance_handover_until_s = 0;
  mqtt_zone_prefix = cfg.ha_mqtt_prefix.length()
                      ? ("m" + cfg.ha_mqtt_prefix + "/zone/")
                      : String();
  // A changed feedback address must not inherit the previous boiler state.
  // Wait for a fresh manager packet before re-enabling heating.
  boiler_feedback_ms = 0;
  boiler_feedback_seen = false;
  boiler_feedback_enable = false;
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    rt[i].state = cfg.zones[i].enabled ? FH_ZS_IDLE : FH_ZS_DISABLED;
    rt[i].block = cfg.zones[i].enabled
                      ? (cfg.zones[i].air_sensor_count ? FH_BLK_AIR_LOST
                                                       : FH_BLK_FLOOR_LOST)
                      : FH_BLK_DISABLED;
    rt[i].air.quality = FH_Q_UNKNOWN;
    rt[i].floor.quality = FH_Q_UNKNOWN;
  }
  mqttRequestTopics();
}

#ifdef MQTT_CLIENT
void FloorHeatingModel::collectMqtt(MqttTopicSet &out) {
  if (cfg.with_master)
    out.add(cfg.master_result_addr);
  if (cfg.with_master && cfg.boiler_feedback_enabled)
    out.add(cfg.boiler_feedback_addr);
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    if (cfg.ha_mqtt_prefix.length()) {
      char suffix[32];
      int length = snprintf(suffix, sizeof(suffix), "/zone/%u/setpoint_command", (unsigned)i);
      if (length < 0 || length >= (int)sizeof(suffix)) {
        out.fail();
        return;
      }
      out.addRaw(cfg.ha_mqtt_prefix, suffix);
      length = snprintf(suffix, sizeof(suffix), "/zone/%u/enable_command", (unsigned)i);
      if (length < 0 || length >= (int)sizeof(suffix)) {
        out.fail();
        return;
      }
      out.addRaw(cfg.ha_mqtt_prefix, suffix);
    }
    for (uint8_t k = 0; k < z.air_sensor_count; k++)
      out.add(z.air_addrs[k]);
    for (uint8_t k = 0; k < z.floor_sensor_count; k++)
      out.add(z.floor_addrs[k]);
  }
}
#endif

void FloorHeatingModel::setDefaults(FloorHeatingConfig& c) const {
  c.version = FLOOR_HEATING_CONFIG_VERSION;
  c.floor_name = "";
  c.pump_addr = "";
  c.boiler_feedback_enabled = FLOOR_HEATING_BOILER_FEEDBACK_DEFAULT != 0;
  c.boiler_feedback_addr = "";
  c.boiler_feedback_stale_s = 120;
  c.summer_mode = false;
  c.with_master = true;
#ifdef BOILER_CTRL
  c.master_result_addr = "lboiler_ctrl.result";
#endif
  c.maintenance_mode = false;
  c.maintenance_delay_s = 180;
  c.ha_mqtt_prefix = "";
  c.supply_min_c = 25.0f;
  c.supply_max_c = 45.0f;
  c.supply_max_turbo_c = 50.0f;
  c.supply_max_rate_c_per_min = 2.0f;
  c.pump_postrun_s = 180;
  c.pump_startup_delay_s = 180;
  c.pump_exercise_period_s = 0;
  c.pump_exercise_duration_s = 60;
  c.pump_min_run_s = 60;
  c.pump_min_idle_s = 120;
  c.zone_count = 0;
  for (uint8_t i = 0; i < FLOOR_HEATING_MAX_ZONES; i++) {
    FloorHeatingZone& z = c.zones[i];
    z.name = "";
    for (uint8_t k = 0; k < FLOOR_HEATING_AIRS_PER_ZONE; k++)
      z.air_addrs[k] = "";
    z.air_sensor_count = 0;
    for (uint8_t k = 0; k < FLOOR_HEATING_FLOORS_PER_ZONE; k++)
      z.floor_addrs[k] = "";
    z.floor_sensor_count = 0;
    z.air_aggregate = FH_AGG_AVERAGE;
    z.floor_aggregate = FH_AGG_MAX;
    z.valve_addr = "";
    z.enabled = false;
    z.valve_type = FH_VALVE_NC;
    z.load_coefficient = 1.0f;
    z.supply_error_span_c = 2.0f;
    z.setpoint_c = 22.0f;
    z.hyst_on_c = 0.3f;
    z.hyst_off_c = 0.3f;
    z.floor_max_c = 32.0f;
    z.floor_emergency_c = 40.0f;
    z.valve_min_open_s = 120;
    z.valve_min_close_s = 120;
    z.valve_actuator_open_s = 120;
    z.air_stale_s = 120;
    z.air_degraded_s = 300;
    z.air_offline_s = 600;
    z.floor_stale_s = 120;
    z.floor_degraded_s = 300;
    z.floor_offline_s = 600;
    z.fallback_max_s = 1800;
    z.exercise_interval_days = 0;
    z.exercise_duration_s = 60;
    z.fallback_air_lost = FH_FB_LIMITED_HEAT;
    z.fallback_floor_lost = FH_FB_HOLD_LAST;
    z.fallback_both_lost = FH_FB_CLOSE;
    z.backup_air_zone = -1;
    z.backup_floor_zone = -1;
    z.backup_setpoint_offset_c = 1.0f;
    z.backup_floor_margin_c = 3.0f;
    z.turbo_allowed = false;
  }
}

void FloorHeatingModel::configJson() {
  File configFile = FileFS.open(baseJson, "r");
  if (!configFile) {
    to_debug(3, "FLOOR_HEATING no base json");
    return;
  }
  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size + 1]);
  configFile.readBytes(buf.get(), size);
  buf[size] = 0;
  configFile.close();

  DynamicJsonDocument JSON(16384);
  if (deserializeJson(JSON, buf.get()))
    return;
  JSON["title"] = name;
  JSON["url"] = "/" + url;

  auto writePage = [&](const String& path) {
    StorageWrite stats(StoragePages);
    File out = FileFS.open(path, "w");
    if (!out)
      return false;
    size_t written = serializeJson(JSON, out);
    size_t expected = measureJson(JSON);
    stats.bytes(written, expected);
    out.close();
    if (written != expected || JSON.overflowed())
      return false;
    stats.success();
    return true;
  };
  if (!writePage("/pages/" + url + ".json"))
    return;

  File zoneFile = FileFS.open("/pages_base/floor_heating_zone.json", "r");
  if (!zoneFile)
    return;
  JSON.clear();
  if (deserializeJson(JSON, zoneFile)) {
    zoneFile.close();
    return;
  }
  zoneFile.close();
  JSON["url"] = "/" + url;
  writePage("/pages/floor_heating_zone.json");
}

void FloorHeatingModel::parseConfig(JsonDocument& root, FloorHeatingConfig& out) const {
  loadInt(out.version, "version", root);
  loadStr(out.floor_name, "floor_name", root);
  loadStr(out.pump_addr, "pump_addr", root);
  if (root.containsKey("boiler_feedback_enabled"))
    out.boiler_feedback_enabled = root["boiler_feedback_enabled"].as<bool>();
  loadStr(out.boiler_feedback_addr, "boiler_feedback_addr", root);
  loadInt(out.boiler_feedback_stale_s, "boiler_feedback_stale_s", root);
  if (root.containsKey("summer_mode"))
    out.summer_mode = root["summer_mode"].as<bool>();
  if (root.containsKey("maintenance_mode"))
    out.maintenance_mode = root["maintenance_mode"].as<bool>();
  if (root.containsKey("with_master"))
    out.with_master = root["with_master"].as<bool>();
  loadStr(out.master_result_addr, "master_result_addr", root);
  loadInt(out.maintenance_delay_s, "maintenance_delay_s", root);
  loadStr(out.ha_mqtt_prefix, "ha_mqtt_prefix", root);
  loadFloat(out.supply_min_c, "supply_min_c", root);
  loadFloat(out.supply_max_c, "supply_max_c", root);
  loadFloat(out.supply_max_turbo_c, "supply_max_turbo_c", root);
  loadFloat(out.supply_max_rate_c_per_min, "supply_max_rate_c_per_min", root);
  loadInt(out.pump_postrun_s, "pump_postrun_s", root);
  loadInt(out.pump_startup_delay_s, "pump_startup_delay_s", root);
  if (root.containsKey("pump_exercise_period_s"))
    out.pump_exercise_period_s = root["pump_exercise_period_s"].as<uint32_t>();
  loadInt(out.pump_exercise_duration_s, "pump_exercise_duration_s", root);
  loadInt(out.pump_min_run_s, "pump_min_run_s", root);
  loadInt(out.pump_min_idle_s, "pump_min_idle_s", root);

  if (!root.containsKey("zones")) {
    out.zone_count = 0;
    return;
  }
  JsonArray arr = root["zones"].as<JsonArray>();
  uint8_t n = 0;
  for (JsonObject zo : arr) {
    if (n >= FLOOR_HEATING_MAX_ZONES)
      break;
    FloorHeatingZone& z = out.zones[n];
    loadStr(z.name, "name", zo);
    loadStr(z.valve_addr, "valve_addr", zo);

    // Multiple control sensors. Legacy air_addr remains accepted.
    z.air_sensor_count = 0;
    if (zo.containsKey("air_addrs")) {
      JsonArray aa = zo["air_addrs"].as<JsonArray>();
      for (JsonVariant v : aa) {
        if (z.air_sensor_count >= FLOOR_HEATING_AIRS_PER_ZONE)
          break;
        String a = v.as<String>();
        if (a.length() == 0)
          continue;
        z.air_addrs[z.air_sensor_count++] = a;
      }
    } else if (zo.containsKey("air_addr")) {
      String a = zo["air_addr"].as<String>();
      if (a.length())
        z.air_addrs[z.air_sensor_count++] = a;
    }

    // Floor sensors: accept either "floor_addrs":[...] or legacy "floor_addr":"...".
    z.floor_sensor_count = 0;
    if (zo.containsKey("floor_addrs")) {
      JsonArray fa = zo["floor_addrs"].as<JsonArray>();
      for (JsonVariant v : fa) {
        if (z.floor_sensor_count >= FLOOR_HEATING_FLOORS_PER_ZONE)
          break;
        String a = v.as<String>();
        if (a.length() == 0)
          continue;
        z.floor_addrs[z.floor_sensor_count++] = a;
      }
    } else if (zo.containsKey("floor_addr")) {
      String a = zo["floor_addr"].as<String>();
      if (a.length()) {
        z.floor_addrs[0] = a;
        z.floor_sensor_count = 1;
      }
    }
    if (zo.containsKey("enabled"))
      z.enabled = zo["enabled"].as<bool>();
    if (zo.containsKey("turbo_allowed"))
      z.turbo_allowed = zo["turbo_allowed"].as<bool>();
    loadInt(z.air_aggregate, "air_aggregate", zo);
    loadInt(z.floor_aggregate, "floor_aggregate", zo);
    loadInt(z.valve_type, "valve_type", zo);
    loadFloat(z.load_coefficient, "load_coefficient", zo);
    loadFloat(z.supply_error_span_c, "supply_error_span_c", zo);
    loadFloat(z.setpoint_c, "setpoint_c", zo);
    loadFloat(z.hyst_on_c, "hyst_on_c", zo);
    loadFloat(z.hyst_off_c, "hyst_off_c", zo);
    loadFloat(z.floor_max_c, "floor_max_c", zo);
    loadFloat(z.floor_emergency_c, "floor_emergency_c", zo);
    loadInt(z.valve_min_open_s, "valve_min_open_s", zo);
    loadInt(z.valve_min_close_s, "valve_min_close_s", zo);
    loadInt(z.valve_actuator_open_s, "valve_actuator_open_s", zo);
    loadInt(z.air_stale_s, "air_stale_s", zo);
    loadInt(z.air_degraded_s, "air_degraded_s", zo);
    loadInt(z.air_offline_s, "air_offline_s", zo);
    loadInt(z.floor_stale_s, "floor_stale_s", zo);
    loadInt(z.floor_degraded_s, "floor_degraded_s", zo);
    loadInt(z.floor_offline_s, "floor_offline_s", zo);
    loadInt(z.fallback_max_s, "fallback_max_s", zo);
    loadInt(z.fallback_air_lost, "fallback_air_lost", zo);
    loadInt(z.fallback_floor_lost, "fallback_floor_lost", zo);
    loadInt(z.fallback_both_lost, "fallback_both_lost", zo);
    loadInt(z.backup_air_zone, "backup_air_zone", zo);
    loadInt(z.backup_floor_zone, "backup_floor_zone", zo);
    loadFloat(z.backup_setpoint_offset_c, "backup_setpoint_offset_c", zo);
    loadFloat(z.backup_floor_margin_c, "backup_floor_margin_c", zo);
    loadInt(z.exercise_interval_days, "exercise_interval_days", zo);
    loadInt(z.exercise_duration_s, "exercise_duration_s", zo);
    n++;
  }
  out.zone_count = n;
}

bool FloorHeatingModel::validate(const FloorHeatingConfig& c, String& err) const {
  if (c.version != FLOOR_HEATING_CONFIG_VERSION) {
    err = "version mismatch";
    return false;
  }
  if (c.zone_count > FLOOR_HEATING_MAX_ZONES) {
    err = "zone_count overflow";
    return false;
  }
  if (c.supply_min_c >= c.supply_max_c ||
      c.supply_max_turbo_c < c.supply_max_c) {
    err = "supply range invalid";
    return false;
  }
  if (c.boiler_feedback_stale_s == 0 || c.boiler_feedback_stale_s > 7200) {
    err = "boiler feedback timeout invalid";
    return false;
  }
  if (c.master_result_addr.length() && !c.master_result_addr.text().startsWith("l")) {
    err = "master result requires a local input address";
    return false;
  }
  if (c.maintenance_delay_s > 7200) {
    err = "maintenance settings invalid";
    return false;
  }
  if (c.pump_startup_delay_s > 3600 || c.pump_postrun_s > 3600 ||
      c.pump_min_run_s > 3600 || c.pump_min_idle_s > 3600 ||
      c.pump_exercise_period_s > 30UL * 86400UL ||
      c.pump_exercise_duration_s > 3600) {
    err = "pump timing invalid";
    return false;
  }
  for (uint8_t i = 0; i < c.zone_count; i++) {
    const FloorHeatingZone& z = c.zones[i];
    if (!isfinite(z.load_coefficient) || z.load_coefficient <= 0.0f || z.load_coefficient > 100.0f ||
        !isfinite(z.supply_error_span_c) || z.supply_error_span_c < 0.1f || z.supply_error_span_c > 50.0f) {
      err = "zone " + String(i) + " invalid heat request settings";
      return false;
    }
    if (!isfinite(z.setpoint_c) || z.setpoint_c < 5.0f || z.setpoint_c > 45.0f) {
      err = "zone " + String(i) + " setpoint invalid";
      return false;
    }
    if (!z.enabled)
      continue;
    if (z.valve_addr.length() == 0) {
      err = "zone " + String(i) + " has no valve";
      return false;
    }
    if (z.air_sensor_count == 0 && z.floor_sensor_count == 0) {
      err = "zone " + String(i) + " has no temperature sensors";
      return false;
    }
    if (z.air_sensor_count > FLOOR_HEATING_AIRS_PER_ZONE ||
        z.floor_sensor_count > FLOOR_HEATING_FLOORS_PER_ZONE ||
      z.air_aggregate > FH_AGG_MAX || z.floor_aggregate > FH_AGG_BALANCED) {
      err = "zone " + String(i) + " sensor aggregation invalid";
      return false;
    }
    if (z.floor_emergency_c <= z.floor_max_c) {
      err = "zone " + String(i) + " floor limits invalid";
      return false;
    }
    if (z.hyst_on_c < 0.05f || z.hyst_on_c > 5.0f ||
        z.hyst_off_c < 0.05f || z.hyst_off_c > 5.0f ||
        z.floor_max_c < 10.0f || z.floor_max_c > 70.0f ||
        z.floor_emergency_c > 80.0f) {
      err = "zone " + String(i) + " temperature settings invalid";
      return false;
    }
    if (z.air_stale_s == 0 || z.air_stale_s > z.air_degraded_s ||
        z.air_degraded_s > z.air_offline_s ||
        z.floor_stale_s == 0 || z.floor_stale_s > z.floor_degraded_s ||
        z.floor_degraded_s > z.floor_offline_s) {
      err = "zone " + String(i) + " sensor timeouts invalid";
      return false;
    }
    if (z.fallback_air_lost > FH_FB_ANTIFREEZE ||
        z.fallback_floor_lost > FH_FB_ANTIFREEZE ||
        z.fallback_both_lost > FH_FB_ANTIFREEZE ||
        z.valve_type > FH_VALVE_NO) {
      err = "zone " + String(i) + " strategy invalid";
      return false;
    }
    for (uint8_t j = i + 1; j < c.zone_count; j++) {
      if (!c.zones[j].enabled)
        continue;
      if (c.zones[j].valve_addr == z.valve_addr) {
        err = "valve conflict zones " + String(i) + "/" + String(j);
        return false;
      }
    }
    if (c.pump_addr.length() && c.pump_addr == z.valve_addr) {
      err = "pump/valve conflict zone " + String(i);
      return false;
    }
    for (uint8_t k = 0; k < z.air_sensor_count; k++) {
      if (z.air_addrs[k].length() == 0 || z.air_addrs[k] == z.valve_addr ||
          z.air_addrs[k] == c.pump_addr) {
        err = "zone " + String(i) + " air addr conflict";
        return false;
      }
      for (uint8_t m = k + 1; m < z.air_sensor_count; m++)
        if (z.air_addrs[k] == z.air_addrs[m]) {
          err = "zone " + String(i) + " duplicate air sensor";
          return false;
        }
    }
    for (uint8_t k = 0; k < z.floor_sensor_count; k++) {
      if (z.floor_addrs[k].length() == 0) {
        err = "zone " + String(i) + " empty floor addr";
        return false;
      }
      if (z.floor_addrs[k] == z.valve_addr || z.floor_addrs[k] == c.pump_addr) {
        err = "zone " + String(i) + " floor addr conflict";
        return false;
      }
      for (uint8_t m = k + 1; m < z.floor_sensor_count; m++)
        if (z.floor_addrs[k] == z.floor_addrs[m]) {
          err = "zone " + String(i) + " duplicate floor sensor";
          return false;
        }
    }
    if (z.backup_air_zone >= 0 &&
        (z.backup_air_zone >= (int8_t)c.zone_count || z.backup_air_zone == (int8_t)i)) {
      err = "zone " + String(i) + " backup_air_zone invalid";
      return false;
    }
    if (z.backup_floor_zone >= 0 &&
        (z.backup_floor_zone >= (int8_t)c.zone_count || z.backup_floor_zone == (int8_t)i)) {
      err = "zone " + String(i) + " backup_floor_zone invalid";
      return false;
    }
    if (z.backup_setpoint_offset_c < 0.0f || z.backup_setpoint_offset_c > 5.0f) {
      err = "zone " + String(i) + " backup_setpoint_offset_c out of range";
      return false;
    }
    if (z.backup_floor_margin_c < 0.0f || z.backup_floor_margin_c > 10.0f) {
      err = "zone " + String(i) + " backup_floor_margin_c out of range";
      return false;
    }
  }
  return true;
}

bool FloorHeatingModel::readConfig(const String& path, JsonDocument& root, FloorHeatingConfig& tmp) const {
  File f = FileFS.open(path, "r");
  if (!f)
    return false;

  bool loaded = SignalStore::read(root, f);
  f.close();
  if (!loaded) {
    to_debug(3, "FLOOR_HEATING config read failed", path);
    return false;
  }
  if (!root["zones"].is<JsonArray>() || root["zones"].size() > FLOOR_HEATING_MAX_ZONES) {
    to_debug(3, "FLOOR_HEATING config incomplete", path);
    return false;
  }

  setDefaults(tmp);
  parseConfig(root, tmp);
  // Old disabled zones could have an empty target.
  for (uint8_t i = 0; i < tmp.zone_count; i++) {
    FloorHeatingZone& z = tmp.zones[i];
    if (!z.enabled && (!isfinite(z.setpoint_c) || z.setpoint_c < 5.0f || z.setpoint_c > 45.0f))
      z.setpoint_c = 22.0f;
  }

  String verr;
  if (!validate(tmp, verr)) {
    to_debug(3, "FLOOR_HEATING config invalid", verr);
    return false;
  }
  return true;
}

bool FloorHeatingModel::load(bool matchState) {
  const String paths[] = {FLOOR_HEATING_CONFIG_PATH, String(FLOOR_HEATING_CONFIG_PATH) + ".bak", FLOOR_HEATING_CONFIG_BAK};
  for (uint8_t attempt = matchState ? 1 : 0; attempt < 3; attempt++) {
    const String& path = paths[attempt];
    FloorHeatingConfig tmp;
    bool bound;
    {
      DynamicJsonDocument root(FLOOR_HEATING_JSON_BUF);
      if (!readConfig(path, root, tmp))
        continue;
      bound = root.containsKey("zone_binding");
    }
    if (matchState) {
      // The first migration leaves both .json.bak files without bindings.
      bool legacyPair = attempt == 1 && !bound && boundState && tmp.zone_count == cfg.zone_count;
      for (uint8_t i = 0; legacyPair && i < cfg.zone_count; i++) {
        legacyPair = tmp.zones[i].name == cfg.zones[i].name &&
                     tmp.zones[i].valve_addr == cfg.zones[i].valve_addr;
      }
      String err;
      if (!loadState(&tmp, legacyPair) || !validate(tmp, err))
        continue;
    }
    cfg = tmp;
    boundState = bound;
    recoveredConfig = attempt > 0;
    if (attempt > 0)
      to_debug(2, "FLOOR_HEATING restored config from backup");
    return true;
  }
  return false;
}

void FloorHeatingModel::serializeConfig(JsonDocument& root) const {
  varToDict(cfg.floor_name, "floor_name", root);
  varToDict(cfg.pump_addr, "pump_addr", root);
  varToDict(cfg.boiler_feedback_enabled, "boiler_feedback_enabled", root);
  varToDict(cfg.boiler_feedback_addr, "boiler_feedback_addr", root);
  varToDict(cfg.boiler_feedback_stale_s, "boiler_feedback_stale_s", root);
  varToDict(cfg.maintenance_mode, "maintenance_mode", root);
  varToDict(cfg.with_master, "with_master", root);
  varToDict(cfg.master_result_addr, "master_result_addr", root);
  varToDict(cfg.maintenance_delay_s, "maintenance_delay_s", root);
  varToDict(cfg.ha_mqtt_prefix, "ha_mqtt_prefix", root);
  varToDict(cfg.supply_min_c, "supply_min_c", root);
  varToDict(cfg.supply_max_c, "supply_max_c", root);
  varToDict(cfg.supply_max_turbo_c, "supply_max_turbo_c", root);
  varToDict(cfg.supply_max_rate_c_per_min, "supply_max_rate_c_per_min", root);
  varToDict(cfg.pump_postrun_s, "pump_postrun_s", root);
  varToDict(cfg.pump_startup_delay_s, "pump_startup_delay_s", root);
  varToDict(cfg.pump_exercise_period_s, "pump_exercise_period_s", root);
  varToDict(cfg.pump_exercise_duration_s, "pump_exercise_duration_s", root);
  varToDict(cfg.pump_min_run_s, "pump_min_run_s", root);
  varToDict(cfg.pump_min_idle_s, "pump_min_idle_s", root);

  JsonArray arr = root.createNestedArray("zones");
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    JsonObject zo = arr.createNestedObject();
    zo["name"] = z.name;
    zo["turbo_allowed"] = z.turbo_allowed;
    zo["air_aggregate"] = z.air_aggregate;
    zo["floor_aggregate"] = z.floor_aggregate;
    JsonArray aa = zo.createNestedArray("air_addrs");
    for (uint8_t k = 0; k < z.air_sensor_count; k++)
      aa.add(z.air_addrs[k]);
    JsonArray fa = zo.createNestedArray("floor_addrs");
    for (uint8_t k = 0; k < z.floor_sensor_count; k++)
      fa.add(z.floor_addrs[k]);
    zo["valve_addr"] = z.valve_addr;
    zo["load_coefficient"] = z.load_coefficient;
    zo["supply_error_span_c"] = z.supply_error_span_c;
    zo["valve_type"] = z.valve_type;
    zo["hyst_on_c"] = z.hyst_on_c;
    zo["hyst_off_c"] = z.hyst_off_c;
    zo["floor_max_c"] = z.floor_max_c;
    zo["floor_emergency_c"] = z.floor_emergency_c;
    zo["valve_min_open_s"] = z.valve_min_open_s;
    zo["valve_min_close_s"] = z.valve_min_close_s;
    zo["valve_actuator_open_s"] = z.valve_actuator_open_s;
    zo["air_stale_s"] = z.air_stale_s;
    zo["air_degraded_s"] = z.air_degraded_s;
    zo["air_offline_s"] = z.air_offline_s;
    zo["floor_stale_s"] = z.floor_stale_s;
    zo["floor_degraded_s"] = z.floor_degraded_s;
    zo["floor_offline_s"] = z.floor_offline_s;
    zo["fallback_max_s"] = z.fallback_max_s;
    zo["fallback_air_lost"] = z.fallback_air_lost;
    zo["fallback_floor_lost"] = z.fallback_floor_lost;
    zo["fallback_both_lost"] = z.fallback_both_lost;
    zo["backup_air_zone"] = z.backup_air_zone;
    zo["backup_floor_zone"] = z.backup_floor_zone;
    zo["backup_setpoint_offset_c"] = z.backup_setpoint_offset_c;
    zo["backup_floor_margin_c"] = z.backup_floor_margin_c;
    zo["exercise_interval_days"] = z.exercise_interval_days;
    zo["exercise_duration_s"] = z.exercise_duration_s;
  }
}

bool FloorHeatingModel::readState(const String& path, JsonDocument& root) const {
  File f = FileFS.open(path, "r");
  if (!f) return false;
  if (!SignalStore::read(root, f)) { f.close(); return false; }
  f.close();
  JsonArray zones = root["zones"].as<JsonArray>();
  auto validFlag = [](JsonVariant value) {
    return value.is<bool>() || (value.is<uint8_t>() && value.as<uint8_t>() <= 1);
  };
  if (!zones || zones.size() > FLOOR_HEATING_MAX_ZONES ||
      (root.containsKey("summer_mode") && !validFlag(root["summer_mode"])))
    return false;
  for (JsonVariant zone : zones) {
    if (root.containsKey("zone_binding") &&
        (!zone["name"].is<const char*>() || !zone["valve_addr"].is<const char*>()))
      return false;
    float target = zone["setpoint_c"] | 0.0f;
    if (!validFlag(zone["enabled"]) || !zone["setpoint_c"].is<float>() || !isfinite(target) ||
        ((target < 5 || target > 45) && (target != 0 || zone["enabled"].as<bool>())))
      return false;
  }
  return true;
}

bool FloorHeatingModel::loadState(FloorHeatingConfig* backupConfig, bool legacyPair) {
  FloorHeatingConfig& target = backupConfig ? *backupConfig : cfg;
  const String paths[] = {FLOOR_HEATING_STATE_PATH, String(FLOOR_HEATING_STATE_PATH) + ".bak", FLOOR_HEATING_STATE_BAK};
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    const String& path = paths[attempt];
    DynamicJsonDocument root(4096);
    if (!readState(path, root))
      continue;
    JsonArray zones = root["zones"].as<JsonArray>();
    if (zones.size() != target.zone_count)
      continue;
    if (root.containsKey("zone_binding")) {
      bool match = true;
      for (uint8_t i = 0; i < target.zone_count; i++) {
        if (target.zones[i].name != zones[i]["name"].as<const char*>() ||
            target.zones[i].valve_addr != zones[i]["valve_addr"].as<const char*>()) {
          match = false;
          break;
        }
      }
      if (!match)
        continue;
    } else if ((boundState || backupConfig) && !(legacyPair && attempt == 1)) {
      continue;
    }
    recoveredState = attempt > 0;
    if (root.containsKey("summer_mode")) target.summer_mode = root["summer_mode"].as<bool>();
    for (uint8_t i = 0; i < target.zone_count; i++) {
      const float value = zones[i]["setpoint_c"].as<float>();
      target.zones[i].setpoint_c = value == 0 ? 22.0f : value;
      target.zones[i].enabled = zones[i]["enabled"].as<bool>();
    }
    return true;
  }
  return false;
}

bool FloorHeatingModel::saveState() {
  DynamicJsonDocument root(4096);
  // The primary file can become unreadable after startup. Keep the last good backup.
  const bool keepBackup = recoveredState || !readState(FLOOR_HEATING_STATE_PATH, root);
  root.clear();
  root["zone_binding"] = 1;
  root["summer_mode"] = cfg.summer_mode;
  JsonArray zones = root.createNestedArray("zones");
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    JsonObject z = zones.createNestedObject();
    z["name"] = cfg.zones[i].name;
    z["valve_addr"] = cfg.zones[i].valve_addr;
    z["setpoint_c"] = cfg.zones[i].setpoint_c;
    z["enabled"] = cfg.zones[i].enabled;
  }
  if (!saveJsonFileAtomic(FLOOR_HEATING_STATE_PATH, root, StorageHeating, keepBackup))
    return false;
  recoveredState = false;
  return true;
}

bool FloorHeatingModel::save() {
  String verr;
  if (!validate(cfg, verr)) {
    to_debug(3, "FLOOR_HEATING refuse save", verr);
    return false;
  }

  DynamicJsonDocument root(FLOOR_HEATING_JSON_BUF);
  bool keepBackup = true;
  if (!recoveredConfig && FileFS.exists(FLOOR_HEATING_CONFIG_PATH)) {
    std::unique_ptr<FloorHeatingConfig> tmp(new (std::nothrow) FloorHeatingConfig);
    keepBackup = !tmp || !readConfig(FLOOR_HEATING_CONFIG_PATH, root, *tmp);
    root.clear();
  }
  serializeConfig(root);
  root["zone_binding"] = 1;

  if (!saveJsonFileAtomic(FLOOR_HEATING_CONFIG_PATH, root, StorageHeating, keepBackup))
    return false;
  recoveredConfig = false;
  boundState = true;
  return true;
}

void FloorHeatingModel::requestSave(bool config_changed) {
#ifdef ESP32
  portENTER_CRITICAL(&save_mux);
#endif
  if (!save_config_pending && !save_state_pending)
    save_since_ms = millis();
  save_config_pending = save_config_pending || config_changed;
  save_state_pending = true;
  save_revision++;
#ifdef ESP32
  portEXIT_CRITICAL(&save_mux);
#endif
}

void FloorHeatingModel::flushPendingSave() {
  const uint32_t now_ms = millis();
#ifdef ESP32
  portENTER_CRITICAL(&save_mux);
#endif
  const bool write_config = save_config_pending;
  const bool write_state = save_state_pending;
  const uint32_t revision = save_revision;
  const bool due = (write_config || write_state) &&
                   (uint32_t)(now_ms - save_since_ms) >= 10000UL;
  if (due) save_since_ms = now_ms;
#ifdef ESP32
  portEXIT_CRITICAL(&save_mux);
#endif
  if (!due) return;

  // State must still be attempted if the larger static config cannot be saved.
  const bool config_saved = !write_config || save();
  const bool state_saved = !write_state || saveState();
  // Keep the last matching pair if more changes arrive before a retry.
  if (!config_saved && write_state && state_saved) recoveredState = true;
  if (!state_saved && write_config && config_saved) recoveredConfig = true;
#ifdef ESP32
  portENTER_CRITICAL(&save_mux);
#endif
  save_error = !config_saved || !state_saved;
  if (save_revision == revision) {
    if (config_saved) save_config_pending = false;
    if (state_saved) save_state_pending = false;
  }
#ifdef ESP32
  portEXIT_CRITICAL(&save_mux);
#endif
  if (save_error)
    to_debug(3, "FLOOR_HEATING save failed; retry in 10s");
}

void FloorHeatingModel::loop() {
  flushPendingSave();
}

bool FloorHeatingModel::parseTemp(const String& s, float lo, float hi, float& out) const {
  if (s.length() == 0)
    return false;
  char* end = nullptr;
  float v = strtof(s.c_str(), &end);
  if (end == s.c_str())
    return false;
  while (*end == ' ' || *end == '\t') end++;
  if (*end != '\0')
    return false;
  if (isnan(v) || isinf(v))
    return false;
  if (v < lo || v > hi)
    return false;
  out = v;
  return true;
}

void FloorHeatingModel::ingestSample(FloorHeatingSensorRuntime& s, uint32_t now_ms, float v) const {
  // Rate check: reject implausible jumps (ignore before we have two points).
  if (s.last_ms != 0) {
    uint32_t dt_ms = (uint32_t)(now_ms - s.last_ms);
    if (dt_ms > 0) {
      float max_delta = FH_RATE_MAX_C_PER_S * (float)dt_ms / 1000.0f + 0.5f;
      float d = v - s.value;
      if (d < 0) d = -d;
      if (d > max_delta) {
        // Keep the last accepted value through a short RS-485 read glitch.
        if (s.bad_streak < 255)
          s.bad_streak++;
        if (s.bad_streak >= FH_BAD_READ_TOLERANCE && s.good_streak > 0)
          s.good_streak = 0;
        return;
      }
    }
  }
  // Stuck detector: identical value accumulation.
  if (s.last_ms != 0 && v == s.value) {
    if (s.stuck_count < 255)
      s.stuck_count++;
  } else {
    s.stuck_count = 0;
  }

  s.prev_ms = s.last_ms;
  s.prev_value = s.value;
  s.value = v;
  s.last_ms = now_ms ? now_ms : 1;
  s.bad_streak = 0;

  if (s.good_streak < 255)
    s.good_streak++;
  if (s.quality != FH_Q_VALID && s.good_streak >= FH_Q_GOOD_STREAK)
    s.quality = FH_Q_VALID;
}

void FloorHeatingModel::tickSensor(FloorHeatingSensorRuntime& s, uint32_t now_ms,
                                   uint16_t stale_s, uint16_t degraded_s,
                                   uint16_t fault_s) const {
  if (s.last_ms == 0) {
    // Wait for valid startup readings. An empty sensor is not yet a fault;
    // an RS485 device may need several polling cycles.
    s.quality = FH_Q_UNKNOWN;
    return;
  }
  uint32_t age_ms = (uint32_t)(now_ms - s.last_ms);

  // One missed reply is not a loss. Use the interval between the two
  // latest readings; use the default 5 s until the second reading.
  // Mark loss only after three consecutive missed polling cycles.
  uint32_t sample_interval_ms = 5000UL;
  if (s.prev_ms && s.last_ms > s.prev_ms)
    sample_interval_ms = s.last_ms - s.prev_ms;
  if (sample_interval_ms < 1000UL) sample_interval_ms = 1000UL;
  if (sample_interval_ms > 60000UL) sample_interval_ms = 60000UL;
  uint32_t missed_reads = age_ms > sample_interval_ms
                            ? age_ms / sample_interval_ms - 1UL
                            : 0UL;

  if (missed_reads >= FH_BAD_READ_TOLERANCE ||
      (fault_s && age_ms > (uint32_t)fault_s * 1000UL)) {
    s.quality = FH_Q_FAULT;
    s.good_streak = 0;
    return;
  }

  if (missed_reads > 0) {
    if (s.quality == FH_Q_VALID)
      s.quality = FH_Q_STALE;
    return;
  }

  // Retain stale/degraded configuration fields for compatibility, but
  // short RS485 delays no longer put the sensor into a fault state.
  (void)stale_s;
  (void)degraded_s;

  // An inertial floor may legitimately remain on the same tenth of a degree
  // for a long time. Do not mark it failed solely for repeated equal samples.
}

void FloorHeatingModel::aggregateSensors(FloorHeatingSensorRuntime& aggregate,
                                         FloorHeatingSensorRuntime* sensors,
                                         uint8_t count, uint8_t mode) const {
  if (count == 0) {
    aggregate.quality = FH_Q_UNKNOWN;
    aggregate.last_ms = 0;
    return;
  }

  float value = 0.0f;
  float min_value = 0.0f;
  float max_value = 0.0f;
  uint8_t usable_count = 0;
  uint8_t best_q = FH_Q_UNKNOWN;
  uint8_t worst_q = FH_Q_UNKNOWN;
  uint32_t newest_ms = 0;
  for (uint8_t i = 0; i < count; i++) {
    const FloorHeatingSensorRuntime& sensor = sensors[i];
    if (sensor.quality > worst_q)
      worst_q = sensor.quality;
    if (!sensorUsable(sensor))
      continue;
    if (usable_count == 0) {
      value = min_value = max_value = sensor.value;
    } else {
      value += sensor.value;
      if (sensor.value < min_value)
        min_value = sensor.value;
      if (sensor.value > max_value)
        max_value = sensor.value;
    }
    if (best_q == FH_Q_UNKNOWN || sensor.quality < best_q)
      best_q = sensor.quality;
    if (sensor.last_ms > newest_ms)
      newest_ms = sensor.last_ms;
    usable_count++;
  }

  if (usable_count == 0) {
    aggregate.quality = worst_q;
    return;
  }
  if (mode == FH_AGG_AVERAGE)
    value /= usable_count;
  else if (mode == FH_AGG_MAX)
    value = max_value;
  else if (mode == FH_AGG_BALANCED)
    value = min_value;
  aggregate.value = value;
  aggregate.quality = best_q;
  aggregate.last_ms = newest_ms;
}

bool FloorHeatingModel::sensorUsable(const FloorHeatingSensorRuntime& s) const {
  return s.quality == FH_Q_VALID || s.quality == FH_Q_STALE;
}

bool FloorHeatingModel::parseResetToken(const String& value, uint8_t (&token)[16]) const {
  if (value.length() != 44 || !value.startsWith("reset_fault:")) return false;
  for (uint8_t i = 0; i < 32; i++) {
    const char c = value[12 + i];
    uint8_t hex;
    if (c >= '0' && c <= '9') hex = c - '0';
    else if (c >= 'a' && c <= 'f') hex = c - 'a' + 10;
    else return false;
    if (i % 2) token[i / 2] |= hex;
    else token[i / 2] = hex << 4;
  }
  return true;
}

String FloorHeatingModel::resetReceipt(uint8_t zone) const {
  if (!reset_token_seen[zone]) return String();
  const char* digits = "0123456789abcdef";
  char token[33];
  for (uint8_t i = 0; i < 16; i++) {
    token[2 * i] = digits[reset_tokens[zone][i] >> 4];
    token[2 * i + 1] = digits[reset_tokens[zone][i] & 15];
  }
  token[32] = 0;
  return String(token);
}

void FloorHeatingModel::dataIn(const String &addr, const String &v) {
  if (!config_ok || !addr.length())
    return;
  String local_addr;
  const bool prefixed = addr[0] == 'l';
  const char *source = addr.c_str() + prefixed;
  if (!strncmp(source, "boiler_ctrl.", 12) || !strncmp(source, "floor_heating.", 14)) {
    local_addr = addr;
    if (prefixed) local_addr.remove(0, 1);
  }
  if (local_addr == "boiler_ctrl.maintenance_mode") {
    if (v != "0" && v != "1" && v != "255") return;
    const bool command = v != "0";
    maintenance_command_ms = millis() ? millis() : 1;
    if (command != maintenance_command) {
      uint32_t handover_s = 0;
      for (uint8_t i = 0; i < cfg.zone_count; i++) {
        const uint32_t open_s = cfg.zones[i].valve_min_close_s +
                                cfg.zones[i].valve_actuator_open_s;
        if (cfg.zones[i].enabled && open_s > handover_s)
          handover_s = open_s;
      }
      maintenance_command = command;
      maintenance_handover_until_s = millis() / 1000UL + handover_s;
      if (command)
        for (uint8_t i = 0; i < cfg.zone_count; i++)
          rt[i].maintenance_reached = false;
      agg_valid = false;
    }
    return;
  }
  if (local_addr == "floor_heating.summer_command" || local_addr == "floor_heating.summer_mode") {
    if (!cfg.with_master && local_addr == "floor_heating.summer_command") return;
    if (v != "0" && v != "1" && v != "255") return;
    bool summer = v != "0";
    if (cfg.summer_mode != summer) {
      cfg.summer_mode = summer;
      requestSave();
      agg_valid = false;
    }
    return;
  }
  if (local_addr.startsWith("floor_heating.z")) {
    const int dot = local_addr.indexOf('.', 15);
    if (dot > 15) {
      const int zone = local_addr.substring(15, dot).toInt();
      const String command = local_addr.substring(dot + 1);
      if (zone >= 0 && zone < (int)cfg.zone_count && command == "enabled") {
        String s = v; s.toLowerCase();
        const bool want = s == "1" || s == "on" || s == "true" || s == "enable";
        if (cfg.zones[zone].enabled != want) {
          cfg.zones[zone].enabled = want;
          FloorHeatingZoneRuntime& r = rt[zone];
          r.state = want ? FH_ZS_IDLE : FH_ZS_DISABLED;
          r.block = want ? FH_BLK_NONE : FH_BLK_DISABLED;
          r.state_since_s = millis() / 1000UL;
          r.manual_until_s = 0;
          r.manual_cmd = false;
          r.exercise_active = false;
          requestSave();
        }
        return;
      }
      if (zone >= 0 && zone < (int)cfg.zone_count && command == "setpoint_c") {
        const float setpoint = v.toFloat();
        if (setpoint >= 5.0f && setpoint <= 45.0f && cfg.zones[zone].setpoint_c != setpoint) {
          cfg.zones[zone].setpoint_c = setpoint;
          requestSave();
        }
        return;
      }
      if (command == "reset_fault_command") {
        if (zone < 0 || zone >= (int)cfg.zone_count ||
            local_addr.substring(15, dot) != String(zone) || !cfg.zones[zone].enabled)
          return;
        uint8_t token[16];
        if (!parseResetToken(v, token) ||
            (reset_token_seen[zone] && !memcmp(reset_tokens[zone], token, sizeof(token))))
          return;
        rt[zone].state = FH_ZS_IDLE;
        rt[zone].state_since_s = millis() / 1000UL;
        rt[zone].fallback_entered_s = 0;
        memcpy(reset_tokens[zone], token, sizeof(token));
        reset_token_seen[zone] = true;
        // Receipt confirms acceptance, not that the fault is gone.
        pub_value_t("l" + local_addr.substring(0, dot + 1) + "reset_fault_receipt", v.substring(12));
        return;
      }
      if (zone >= 0 && zone < (int)cfg.zone_count && command == "control_mode") {
        if (!cfg.zones[zone].enabled) return;
        String cmd = v; cmd.toLowerCase();
        const uint32_t now_s = millis() / 1000UL;
        if (cmd == "auto") {
          rt[zone].manual_until_s = 0;
          rt[zone].manual_cmd = false;
          rt[zone].exercise_active = false;
        } else if (cmd == "open" || cmd == "close") {
          rt[zone].manual_cmd = cmd == "open";
          rt[zone].manual_until_s = now_s + 3600UL;
          rt[zone].exercise_active = false;
        } else if (cmd == "exercise") {
          uint16_t duration = cfg.zones[zone].exercise_duration_s;
          if (!duration) duration = 60;
          rt[zone].manual_cmd = true;
          rt[zone].manual_until_s = now_s + duration;
          rt[zone].exercise_active = true;
        } else if (cmd == "reset_fault") {
          rt[zone].state = FH_ZS_IDLE;
          rt[zone].state_since_s = now_s;
          rt[zone].fallback_entered_s = 0;
        }
        return;
      }
    }
  }
  if (mqtt_zone_prefix.length() && addr.startsWith(mqtt_zone_prefix)) {
    String tail = addr.substring(mqtt_zone_prefix.length());
    int slash = tail.indexOf('/');
    int zone = slash > 0 ? tail.substring(0, slash).toInt() : -1;
    String command = slash > 0 ? tail.substring(slash + 1) : String();
    if (zone >= 0 && zone < (int)cfg.zone_count && command == "command") {
      if (!cfg.zones[zone].enabled) return;
      String cmd = v;
      cmd.toLowerCase();
      uint32_t now_s = millis() / 1000UL;
      uint32_t dur = 3600;
      if (cmd == "open" || cmd == "close") {
        rt[zone].manual_cmd = cmd == "open";
        rt[zone].manual_until_s = now_s + dur;
        rt[zone].exercise_active = false;
      } else if (cmd == "auto") {
        rt[zone].manual_until_s = 0;
        rt[zone].manual_cmd = false;
        rt[zone].exercise_active = false;
      } else if (cmd == "exercise") {
        uint16_t edur = cfg.zones[zone].exercise_duration_s;
        if (edur == 0) edur = 60;
        rt[zone].manual_cmd = true;
        rt[zone].manual_until_s = now_s + edur;
        rt[zone].exercise_active = true;
        rt[zone].last_valve_open_s = now_s;
      } else if (cmd == "reset_fault") {
        rt[zone].state = FH_ZS_IDLE;
        rt[zone].state_since_s = now_s;
        rt[zone].fallback_entered_s = 0;
      }
      return;
    }
    if (zone >= 0 && zone < (int)cfg.zone_count && command == "setpoint_command") {
      float setpoint = v.toFloat();
      if (setpoint >= 5.0f && setpoint <= 45.0f) {
        if (cfg.zones[zone].setpoint_c != setpoint) {
          cfg.zones[zone].setpoint_c = setpoint;
          requestSave();
        }
      }
      return;
    }
    if (zone >= 0 && zone < (int)cfg.zone_count && command == "enable_command") {
      String s = v; s.toLowerCase();
      bool want = (s == "1" || s == "on" || s == "true" || s == "enable");
      if (cfg.zones[zone].enabled != want) {
        cfg.zones[zone].enabled = want;
        FloorHeatingZoneRuntime& r = rt[zone];
        uint32_t now_s = millis() / 1000UL;
        r.state = want ? FH_ZS_IDLE : FH_ZS_DISABLED;
        r.block = want ? FH_BLK_NONE : FH_BLK_DISABLED;
        r.state_since_s = now_s;
        r.manual_until_s = 0;
        r.manual_cmd = false;
        r.exercise_active = false;
        requestSave();
      }
      return;
    }
  }
  uint32_t now = millis();
  if (cfg.with_master && cfg.master_result_addr.length() && addr == cfg.master_result_addr) {
    if (v == "0" || v == "1" || v == "2") {
      master_result = v.toInt();
      master_result_ms = now ? now : 1;
    }
    return;
  }
  if (cfg.with_master && cfg.boiler_feedback_enabled && cfg.boiler_feedback_addr.length() &&
      addr == cfg.boiler_feedback_addr) {
    boiler_feedback_enable = v.toInt() != 0;
    boiler_feedback_ms = now ? now : 1;
    boiler_feedback_seen = true;
    return;
  }
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    for (uint8_t k = 0; k < z.air_sensor_count; k++) {
      if (!z.air_addrs[k].length() || addr != z.air_addrs[k])
        continue;
      float t;
      if (parseTemp(v, -50.0f, 60.0f, t))
        ingestSample(rt[i].air_raw[k], now, t);
      else {
        if (rt[i].air_raw[k].bad_streak < 255)
          rt[i].air_raw[k].bad_streak++;
        if (rt[i].air_raw[k].bad_streak >= FH_BAD_READ_TOLERANCE &&
            rt[i].air_raw[k].good_streak > 0)
          rt[i].air_raw[k].good_streak = 0;
      }
      return;
    }
    for (uint8_t k = 0; k < z.floor_sensor_count; k++) {
      if (!z.floor_addrs[k].length() || addr != z.floor_addrs[k])
        continue;
      float t;
      if (parseTemp(v, -10.0f, 80.0f, t))
        ingestSample(rt[i].floor_raw[k], now, t);
      else {
        if (rt[i].floor_raw[k].bad_streak < 255)
          rt[i].floor_raw[k].bad_streak++;
        if (rt[i].floor_raw[k].bad_streak >= FH_BAD_READ_TOLERANCE &&
            rt[i].floor_raw[k].good_streak > 0)
          rt[i].floor_raw[k].good_streak = 0;
      }
      return;
    }
  }
}

void FloorHeatingModel::evaluateZone(const FloorHeatingZone& z,
                                     FloorHeatingZoneRuntime& r,
                                     const FloorHeatingSensorRuntime* backup_air,
                                     const FloorHeatingSensorRuntime* backup_floor,
                                     float floor_average_c,
                                     uint32_t now_s,
                                     bool maintenance_request,
                                     bool handover_hold) const {
  const bool was_maintenance = r.maintenance_valve;
  r.maintenance_valve = false;
  r.normal_request = false;
  if (!z.enabled) {
    if (r.state != FH_ZS_DISABLED) {
      r.state = FH_ZS_DISABLED;
      r.state_since_s = now_s;
    }
    r.block = FH_BLK_DISABLED;
    r.valve_cmd = false;
    r.fallback_entered_s = 0;
    return;
  }

  if (z.valve_addr.length() == 0) {
    r.state = FH_ZS_FAULT;
    r.block = FH_BLK_NO_VALVE;
    r.valve_cmd = false;
    return;
  }

  const bool has_floor = z.floor_sensor_count > 0;
  const bool has_air   = z.air_sensor_count > 0;
  const bool floor_ok = has_floor && sensorUsable(r.floor);
  const bool air_ok   = has_air && sensorUsable(r.air);

  // Manual service override.
  // Honoured until timeout, but hard floor-emergency always wins
  // (handled below if conditions trigger it in subsequent ticks).
  if (r.manual_until_s && now_s < r.manual_until_s && !r.exercise_active) {
    bool phys_cmd = r.manual_cmd;
    if (has_floor && r.floor_safety_valid &&
        r.floor_safety_max >= z.floor_emergency_c) {
      // emergency path — fall through to normal logic to latch FAULT
    } else {
      // Working-limit guard still applies.
      if (has_floor && r.floor_safety_valid &&
          r.floor_safety_max >= z.floor_max_c)
        phys_cmd = false;
      r.valve_cmd = phys_cmd;
      r.state = FH_ZS_IDLE;
      r.block = FH_BLK_MANUAL;
      return;
    }
  } else if (r.manual_until_s && now_s >= r.manual_until_s) {
    r.manual_until_s = 0;
    r.manual_cmd = false;
    r.exercise_active = false;
  }

  // Emergency floor overheat latches FAULT regardless of state.
  if (has_floor && r.floor_safety_valid &&
      r.floor_safety_max >= z.floor_emergency_c) {
    if (r.state != FH_ZS_FAULT) {
      r.state = FH_ZS_FAULT;
      r.state_since_s = now_s;
    }
    r.block = FH_BLK_FLOOR_EMERGENCY;
    r.valve_cmd = false;
    return;
  }

  // FAULT recovery requires every configured sensor group to be valid.
  if (r.state == FH_ZS_FAULT) {
    bool floor_recovered = !has_floor ||
                           (r.floor.quality == FH_Q_VALID && r.floor_safety_valid &&
                            r.floor_safety_max < (z.floor_max_c - 2.0f));
    bool air_recovered = !has_air || r.air.quality == FH_Q_VALID;
    if (floor_recovered && air_recovered) {
      r.state = FH_ZS_IDLE;
      r.state_since_s = now_s;
    } else {
      // Safe mode: valve closed but allow antifreeze if any usable reading
      // shows the zone is actually freezing.
      r.block = FH_BLK_SAFE;
      r.valve_cmd = false;
      bool floor_cold = floor_ok && r.floor.value < 5.0f;
      bool air_cold   = air_ok   && r.air.value   < 5.0f;
      bool bk_floor_cold = backup_floor && sensorUsable(*backup_floor) &&
                           backup_floor->value < 5.0f;
      bool bk_air_cold   = backup_air   && sensorUsable(*backup_air) &&
                           backup_air->value   < 5.0f;
      if (floor_cold || air_cold || bk_floor_cold || bk_air_cold)
        r.valve_cmd = true;
      return;
    }
  }

  // Cross-zone backup when own sensor is DEGRADED/FAULT but a neighbour works.
  float eff_air_v = r.air.value;
  float eff_floor_v = r.floor.value;
  float eff_setpoint = z.setpoint_c;
  float eff_floor_max = z.floor_max_c;
  bool  air_from_backup = false;
  bool  floor_from_backup = false;
  bool  air_usable   = !has_air || air_ok;
  bool  floor_usable = !has_floor || floor_ok;

  if (has_air && !air_ok && backup_air && sensorUsable(*backup_air)) {
    eff_air_v = backup_air->value;
    eff_setpoint = z.setpoint_c - z.backup_setpoint_offset_c;  // undershoot vs overshoot
    air_usable = true;
    air_from_backup = true;
  }
  if (has_floor && !floor_ok && backup_floor && sensorUsable(*backup_floor)) {
    eff_floor_v = backup_floor->value;
    eff_floor_max = z.floor_max_c - z.backup_floor_margin_c;  // tighter guard
    floor_usable = true;
    floor_from_backup = true;
  }
  float floor_guard_v = eff_floor_v;
  if (has_floor && !floor_from_backup && r.floor_safety_valid)
    floor_guard_v = r.floor_safety_max;

  // The air loop slowly changes the floor target.  The floor loop below
  // opens/closes the valve against that target.  This keeps the two physical
  // processes separate: air may continue warming after the valve closes.
  if (has_floor && floor_usable && !floor_from_backup) {
    // Without an air sensor, the configured setpoint is the floor setpoint.
    // There is no hidden derived target in this mode.
    if (!has_air) {
      r.floor_target_c = eff_setpoint;
    } else {
      if (r.floor_target_c <= 0.0f)
        r.floor_target_c = z.floor_max_c - 5.0f;

      float desired = r.floor_target_c;
      if (air_usable)
        desired += (eff_setpoint - eff_air_v) * FH_FLOOR_AIR_GAIN;
      if (floor_average_c >= 0.0f) {
        float balance = floor_average_c - eff_floor_v;
        if (balance > FH_FLOOR_BALANCE_LIMIT_C)
          balance = FH_FLOOR_BALANCE_LIMIT_C;
        else if (balance < -FH_FLOOR_BALANCE_LIMIT_C)
          balance = -FH_FLOOR_BALANCE_LIMIT_C;
        desired += balance * FH_FLOOR_BALANCE_GAIN;
      }
      if (desired < FH_FLOOR_TARGET_MIN_C)
        desired = FH_FLOOR_TARGET_MIN_C;
      if (desired > z.floor_max_c - 0.5f)
        desired = z.floor_max_c - 0.5f;
      if (desired > r.floor_target_c + FH_FLOOR_TARGET_STEP_C)
        r.floor_target_c += FH_FLOOR_TARGET_STEP_C;
      else if (desired < r.floor_target_c - FH_FLOOR_TARGET_STEP_C)
        r.floor_target_c -= FH_FLOOR_TARGET_STEP_C;
      else
        r.floor_target_c = desired;
    }
  }

  // Any time we lean on a backup — count against fallback_max_s.
  if (air_from_backup || floor_from_backup) {
    if (r.fallback_entered_s == 0)
      r.fallback_entered_s = now_s;
    if (z.fallback_max_s &&
        (uint32_t)(now_s - r.fallback_entered_s) >= z.fallback_max_s) {
      r.state = FH_ZS_FAULT;
      r.state_since_s = now_s;
      r.block = FH_BLK_FAULT;
      r.valve_cmd = false;
      return;
    }
  }

  // Fallback branches when a sensor is DEGRADED/FAULT AND no usable backup.
  bool air_lost = has_air && !air_usable;
  bool floor_lost = has_floor && !floor_usable;
  if (air_lost || floor_lost) {
    if (r.fallback_entered_s == 0)
      r.fallback_entered_s = now_s;

    // Hard timeout: any fallback longer than fallback_max_s → FAULT.
    if (z.fallback_max_s &&
        (uint32_t)(now_s - r.fallback_entered_s) >= z.fallback_max_s) {
      r.state = FH_ZS_FAULT;
      r.state_since_s = now_s;
      r.block = FH_BLK_FAULT;
      r.valve_cmd = false;
      return;
    }

    uint8_t strat;
    if (air_lost && floor_lost)
      strat = z.fallback_both_lost;
    else if (air_lost)
      strat = z.fallback_air_lost;
    else
      strat = z.fallback_floor_lost;

    r.block = air_lost ? FH_BLK_AIR_LOST : FH_BLK_FLOOR_LOST;
    r.state = FH_ZS_DEGRADED;

    switch (strat) {
      case FH_FB_HOLD_LAST:
        // keep whatever the valve was commanded to; fallback_max_s caps duration
        break;

      case FH_FB_ANTIFREEZE:
        if (has_floor && floor_usable)
          r.valve_cmd = (eff_floor_v < 7.0f);
        else if (has_air && air_usable)
          r.valve_cmd = (eff_air_v < 7.0f);
        else
          r.valve_cmd = false;
        break;

      case FH_FB_LIMITED_HEAT: {
        if (has_floor && floor_usable && air_lost) {
          // Heat by floor only, aim for a conservative target.
          float target = z.floor_max_c - z.backup_floor_margin_c;
          if (target > 30.0f)
            target = 30.0f;
          if (eff_floor_v < target - 1.0f)
            r.valve_cmd = true;
          else if (eff_floor_v >= target)
            r.valve_cmd = false;
          // between target-1 and target: keep current (hysteresis)
        } else if (has_air && air_usable && floor_lost) {
          // Heat by air with reduced setpoint; bound max continuous ON time
          // using min_open*3 so we never run away without a floor sensor.
          float sp = eff_setpoint - z.backup_setpoint_offset_c;
          uint32_t on_s = r.valve_cmd ? (uint32_t)(now_s - r.valve_change_s) : 0;
          if (!r.valve_cmd && eff_air_v <= sp - z.hyst_on_c)
            r.valve_cmd = true;
          else if (r.valve_cmd &&
                   (eff_air_v >= sp + z.hyst_off_c ||
                    on_s >= (uint32_t)z.valve_min_open_s * 3UL))
            r.valve_cmd = false;
        } else {
          r.valve_cmd = false;
        }
        break;
      }

      case FH_FB_CYCLIC: {
        // Duty cycle reusing min_open as ON and min_close as OFF.
        uint32_t on_s_cfg  = z.valve_min_open_s;
        uint32_t off_s_cfg = z.valve_min_close_s;
        uint32_t period = on_s_cfg + off_s_cfg;
        if (period == 0) {
          r.valve_cmd = false;
          break;
        }
        uint32_t phase = (uint32_t)(now_s - r.fallback_entered_s) % period;
        r.valve_cmd = (phase < on_s_cfg);
        break;
      }

      case FH_FB_CLOSE:
      default:
        r.valve_cmd = false;
        break;
    }

    // Floor overheat guard applies even in fallback.
    if (has_floor && floor_usable && floor_guard_v >= eff_floor_max) {
      r.valve_cmd = false;
      r.block = FH_BLK_FLOOR_OVERHEAT;
    }
    return;
  }

  // Both sensors effectively available (own or backup).
  // Keep fallback_entered_s running if any backup is in use; clear only when fully on own data.
  if (!air_from_backup && !floor_from_backup)
    r.fallback_entered_s = 0;
  if (r.state == FH_ZS_DEGRADED) {
    r.state = FH_ZS_IDLE;
    r.state_since_s = now_s;
  }

  if (air_from_backup)
    r.block = FH_BLK_BACKUP_AIR;
  else if (floor_from_backup)
    r.block = FH_BLK_BACKUP_FLOOR;

  // Working floor limit — close now, treat as normal cycle.
  if (has_floor && floor_guard_v >= eff_floor_max) {
    if (r.state == FH_ZS_HEATING || r.state == FH_ZS_WAIT_OPEN) {
      r.state = FH_ZS_WAIT_CLOSE;
      r.state_since_s = now_s;
    } else {
      r.state = FH_ZS_IDLE;
    }
    r.block = FH_BLK_FLOOR_OVERHEAT;
    r.valve_cmd = false;
    return;
  }

  // Combined zones control the floor against its calculated target.  A zone
  // without a floor sensor keeps the simple air thermostat fallback.
  const float control_target = has_floor ? r.floor_target_c : eff_setpoint;
  const float control_v = has_floor ? eff_floor_v : eff_air_v;
  const bool normal_request = control_v <= (control_target - z.hyst_on_c);
  r.normal_request = normal_request;
  if (r.exercise_active) {
    if (!normal_request && !maintenance_request) {
      r.valve_cmd = true;
      r.state = FH_ZS_IDLE;
      r.block = FH_BLK_EXERCISE;
      return;
    }
    r.exercise_active = false;
    r.manual_until_s = 0;
    r.manual_cmd = false;
    if (r.valve_cmd) {
      r.state = FH_ZS_WAIT_OPEN;
      r.state_since_s = now_s;
      r.maintenance_valve = maintenance_request && !normal_request;
    }
  }
  const bool want_on  = handover_hold || maintenance_request || normal_request;
  const bool want_off = !handover_hold && !maintenance_request &&
                        control_v >= (control_target + z.hyst_off_c);

  switch (r.state) {
    case FH_ZS_IDLE: {
      uint32_t off_s = (r.valve_change_s == 0)
                        ? z.valve_min_close_s
                        : (uint32_t)(now_s - r.valve_change_s);
      if (!want_on) {
        r.block = FH_BLK_SETPOINT;
        r.valve_cmd = false;
      } else if (off_s < z.valve_min_close_s) {
        r.block = FH_BLK_MIN_CLOSE;
        r.valve_cmd = false;
      } else {
        r.state = FH_ZS_WAIT_OPEN;
        r.state_since_s = now_s;
        r.block = FH_BLK_NONE;
        r.valve_cmd = true;
        r.maintenance_valve = maintenance_request && !normal_request;
      }
      break;
    }
    case FH_ZS_WAIT_OPEN: {
      r.valve_cmd = true;
      r.block = FH_BLK_NONE;
      if ((uint32_t)(now_s - r.state_since_s) >= z.valve_actuator_open_s) {
        r.state = FH_ZS_HEATING;
        r.state_since_s = now_s;
      }
      break;
    }
    case FH_ZS_HEATING: {
      r.valve_cmd = true;
      r.block = FH_BLK_NONE;
      uint32_t on_s = (uint32_t)(now_s - r.state_since_s);
      if (want_off) {
        if (on_s >= z.valve_min_open_s) {
          r.state = FH_ZS_WAIT_CLOSE;
          r.state_since_s = now_s;
          r.valve_cmd = false;
          r.block = FH_BLK_SETPOINT;
        } else {
          r.block = FH_BLK_MIN_OPEN;
        }
      }
      break;
    }
    case FH_ZS_WAIT_CLOSE: {
      r.valve_cmd = false;
      if ((uint32_t)(now_s - r.state_since_s) >= z.valve_actuator_open_s) {
        r.state = FH_ZS_IDLE;
        r.state_since_s = now_s;
      }
      break;
    }
    default:
      r.state = FH_ZS_IDLE;
      r.state_since_s = now_s;
      r.valve_cmd = false;
      break;
  }

  if (r.valve_cmd)
    r.maintenance_valve = was_maintenance || (maintenance_request && !normal_request);
  if (maintenance_request)
    r.maintenance_reached = false;
  else if (was_maintenance && !handover_hold && !r.valve_cmd)
    r.maintenance_reached = true;

  // Flag backup usage last — more informative than SETPOINT/MIN_* reasons.
  if (floor_from_backup)
    r.block = FH_BLK_BACKUP_FLOOR;
  else if (air_from_backup)
    r.block = FH_BLK_BACKUP_AIR;
}

void FloorHeatingModel::driveValve(const FloorHeatingZone& z,
                                   FloorHeatingZoneRuntime& r) {
  if (z.valve_addr.length() == 0)
    return;
  // Keep the requested safe valve state even when the boiler interlock is
  // blocked.  A normally-open valve needs an energized relay to physically
  // close; forcing every relay physically OFF would leave NO zones open while
  // the UI incorrectly reports them as logically closed.
  bool phys = !cfg.summer_mode &&
              ((z.valve_type == FH_VALVE_NO) ? !r.valve_cmd : r.valve_cmd);
  const uint32_t now_ms = millis();
  const uint32_t now_s = now_ms / 1000UL;
  const bool open = z.valve_type == FH_VALVE_NO ? !phys : phys;
  const uint32_t full_ms = z.valve_actuator_open_s * 1000UL;
  if (r.valve_motion_left_ms) {
    const uint32_t elapsed_ms = now_ms - r.valve_motion_since_ms;
    r.valve_motion_left_ms = elapsed_ms < r.valve_motion_total_ms
                               ? r.valve_motion_total_ms - elapsed_ms : 0;
    if (!r.valve_motion_left_ms)
      r.valve_motion_known = true;
  }
  const bool changed = !r.last_pub_valid || phys != r.last_pub_phys;
  if (!r.valve_motion_started || open != r.valve_motion_open) {
    // Пока исходное положение неизвестно, реверс требует полного хода.
    r.valve_motion_total_ms = r.valve_motion_known
                                 ? full_ms - min(full_ms, r.valve_motion_left_ms)
                                 : full_ms;
    r.valve_motion_left_ms = r.valve_motion_total_ms;
    r.valve_motion_since_ms = now_ms;
    r.valve_motion_open = open;
    r.valve_motion_started = true;
    if (!full_ms)
      r.valve_motion_known = true;
  }
  if (changed || (uint32_t)(now_s - r.last_valve_pub_s) >= 60UL) {
    pub_value_t(z.valve_addr, phys ? 255 : 0);
    r.last_pub_phys = phys;
    r.last_pub_valid = true;
    r.last_valve_pub_s = now_s;
  }
}

void FloorHeatingModel::loopSecond() {
  if (!config_ok)
    return;
  uint32_t now_ms = millis();
  uint32_t now_s  = now_ms / 1000UL;
  if (last_tick_s == now_s)
    return;
  last_tick_s = now_s;

  // Two-pass: first update quality for every zone so backup lookups
  // see fresh neighbour quality on the same tick.
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    FloorHeatingZoneRuntime& r = rt[i];
    for (uint8_t k = 0; k < z.air_sensor_count; k++)
      tickSensor(r.air_raw[k], now_ms,
                 z.air_stale_s, z.air_degraded_s, z.air_offline_s);
    aggregateSensors(r.air, r.air_raw, z.air_sensor_count, z.air_aggregate);

    for (uint8_t k = 0; k < z.floor_sensor_count; k++) {
      tickSensor(r.floor_raw[k], now_ms,
                 z.floor_stale_s, z.floor_degraded_s, z.floor_offline_s);
    }
    aggregateSensors(r.floor, r.floor_raw, z.floor_sensor_count, z.floor_aggregate);
    r.floor_safety_valid = false;
    for (uint8_t k = 0; k < z.floor_sensor_count; k++) {
      if (!sensorUsable(r.floor_raw[k]))
        continue;
      if (!r.floor_safety_valid || r.floor_raw[k].value > r.floor_safety_max)
        r.floor_safety_max = r.floor_raw[k].value;
      r.floor_safety_valid = true;
    }
  }
  const bool boiler_feedback_configured =
      cfg.with_master && cfg.boiler_feedback_enabled && cfg.boiler_feedback_addr.length() != 0;
  const bool boiler_feedback_fresh = boiler_feedback_configured &&
      boiler_feedback_seen &&
      (uint32_t)(now_ms - boiler_feedback_ms) <=
          (uint32_t)cfg.boiler_feedback_stale_s * 1000UL;
  // An explicitly configured manager feedback is a fail-safe interlock.  A
  // false or stale value means the remote boiler is not available, so this
  // floor must not keep its valves energised with a heating request.
  bool master_online = true;
#ifdef MY_HOME_LINK
  if (cfg.with_master)
    master_online = my_home_link_model &&
        (!my_home_link_model->isFloorController() || my_home_link_model->receiveOnline("lfloor_heating.summer_command"));
#endif
  if (master_online != master_link_online) {
    to_debug(2, "FLOOR_HEATING master",
             config.my_ip + " zone=all reason=" + (master_online ? "master_online" : "master_offline") +
             " hold_s=0");
    master_link_online = master_online;
  }
  const bool result_configured = cfg.with_master && cfg.master_result_addr.length();
  const bool boiler_allows_heat = master_online &&
      (!result_configured || (masterResultFresh(now_ms) && master_result != 0)) &&
      (!boiler_feedback_configured || (boiler_feedback_fresh && boiler_feedback_enable));
  force_relays_off = cfg.summer_mode ||
                     !boiler_allows_heat;

  // One common reference keeps rooms from drifting too far apart.  Invalid
  // or floor-less zones do not participate in the average.
  float floor_sum = 0.0f;
  uint8_t floor_count = 0;
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    if (cfg.zones[i].enabled && cfg.zones[i].floor_sensor_count &&
        sensorUsable(rt[i].floor)) {
      floor_sum += rt[i].floor.value;
      floor_count++;
    }
  }
  floor_average_c = floor_count ? floor_sum / floor_count : -1.0f;

  updateMaintenance(now_s, boiler_allows_heat);
  const bool maintenance_allowed = cfg.with_master && maintenance_command_ms &&
      (uint32_t)(now_ms - maintenance_command_ms) <=
          (uint32_t)cfg.boiler_feedback_stale_s * 1000UL && maintenance_command;
  const bool handover = now_s < maintenance_handover_until_s;

  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    FloorHeatingZoneRuntime& r = rt[i];
    const FloorHeatingSensorRuntime* bk_air = nullptr;
    const FloorHeatingSensorRuntime* bk_floor = nullptr;
    if (z.backup_air_zone >= 0 && z.backup_air_zone < (int8_t)cfg.zone_count)
      bk_air = &rt[z.backup_air_zone].air;
    if (z.backup_floor_zone >= 0 && z.backup_floor_zone < (int8_t)cfg.zone_count)
      bk_floor = &rt[z.backup_floor_zone].floor;
    bool prev_cmd = r.valve_cmd;
    uint8_t prev_state = r.state;
    uint8_t prev_block = r.block;
    const bool maintenance_uses_air = z.air_sensor_count > 0;
    const FloorHeatingSensorRuntime& sensor = maintenance_uses_air ? r.air : r.floor;
    const bool maintenance_request = maintenance_allowed && maintenance_heat &&
        (maintenance_uses_air ? z.air_sensor_count > 0 : !z.air_sensor_count && z.floor_sensor_count) &&
        sensorUsable(sensor) &&
        ((r.maintenance_valve || !r.maintenance_reached)
             ? sensor.value < z.setpoint_c + z.hyst_off_c
             : sensor.value <= z.setpoint_c - z.hyst_on_c);
    const bool handover_hold = handover && r.valve_cmd &&
        (maintenance_allowed ? !r.maintenance_valve : r.maintenance_valve);
    evaluateZone(z, r, bk_air, bk_floor, floor_average_c, now_s,
                 maintenance_request, handover_hold);
    if (cfg.summer_mode && r.valve_cmd) {
      r.valve_cmd = false;
      r.state = FH_ZS_DISABLED;
      r.state_since_s = now_s;
      r.block = FH_BLK_DISABLED;
    }
    if (r.block == FH_BLK_BOILER_INTERLOCK &&
        (boiler_allows_heat || r.state != FH_ZS_WAIT_CLOSE))
      r.block = FH_BLK_NONE;
    if (!boiler_allows_heat && r.valve_cmd) {
      r.valve_cmd = false;
      if (r.state != FH_ZS_DISABLED && r.state != FH_ZS_IDLE) {
        r.state = FH_ZS_WAIT_CLOSE;
        r.state_since_s = now_s;
      }
      if (r.block != FH_BLK_SAFE)
        r.block = FH_BLK_BOILER_INTERLOCK;
    }
    if (!r.valve_cmd)
      r.maintenance_valve = false;
    if (r.valve_cmd != prev_cmd)
      r.valve_change_s = now_s;
    if (r.valve_cmd)
      r.last_valve_open_s = now_s;
    else if (r.last_valve_open_s == 0)
      r.last_valve_open_s = now_s;  // lazy init so exercise counts from boot

    // Valve exercise: periodically open an idle valve to prevent sticking.
    if (boiler_allows_heat && !cfg.summer_mode && z.enabled && z.exercise_interval_days > 0 && z.valve_addr.length() &&
        r.manual_until_s == 0 &&
        (r.state == FH_ZS_IDLE || r.state == FH_ZS_DISABLED) &&
        !r.valve_cmd && r.last_valve_open_s != 0 &&
        (uint32_t)(now_s - r.last_valve_open_s) >=
            (uint32_t)z.exercise_interval_days * 86400UL) {
      r.manual_cmd = true;
      r.manual_until_s = now_s + z.exercise_duration_s;
      r.exercise_active = true;
      r.last_valve_open_s = now_s;
      to_debug(2, "FLOOR_HEATING exercise zone", String(i));
    }

    driveValve(z, r);
    if (prev_cmd != r.valve_cmd || prev_state != r.state || prev_block != r.block) {
      uint32_t hold_s = 0;
      if (r.state == FH_ZS_WAIT_OPEN || r.state == FH_ZS_WAIT_CLOSE) {
        uint32_t elapsed = (uint32_t)(now_s - r.state_since_s);
        if (elapsed < z.valve_actuator_open_s) hold_s = z.valve_actuator_open_s - elapsed;
      } else if (r.block == FH_BLK_MIN_OPEN || r.block == FH_BLK_MIN_CLOSE) {
        uint32_t elapsed = (uint32_t)(now_s - r.valve_change_s);
        uint32_t minimum = r.block == FH_BLK_MIN_OPEN ? z.valve_min_open_s : z.valve_min_close_s;
        if (elapsed < minimum) hold_s = minimum - elapsed;
      }
      if (r.manual_until_s > now_s && r.manual_until_s - now_s > hold_s)
        hold_s = r.manual_until_s - now_s;
      to_debug(2, "FLOOR_HEATING state",
               config.my_ip + " zone=" + String(i) + " name=" + z.name +
               " from=" + stateName(prev_state) + " to=" + stateName(r.state) +
               " valve_cmd=" + String(r.valve_cmd ? 1 : 0) +
               " reason=" + (!master_online ? "master_offline" : blockName(r.block)) +
               " hold_s=" + String(hold_s));
    }
  }

  // The optional floor pump follows valves that have finished opening.  A
  // thermo-actuator may take 3-5 minutes, so a command in WAIT_OPEN must not
  // start the pump early.  pump_startup_delay_s is still measured from the
  // first demand, but the pump also waits for at least one ready valve.  This
  // prevents circulation against closed valves while retaining the existing
  // configurable delay.  The minimum run and postrun keep long cold loops
  // supplied long enough; pipe temperature is intentionally not used as an
  // immediate stop condition because a long loop can have a cold return for
  // many minutes after startup.  An empty address disables the pump.
  if (cfg.pump_addr.length()) {
    bool demand = false;
    bool ready_demand = false;
    for (uint8_t i = 0; i < cfg.zone_count; i++) {
      if (!cfg.zones[i].enabled || !rt[i].valve_cmd)
        continue;
      // Exercise opens a valve mechanically but must not start the heating
      // pump. WAIT_OPEN means the actuator is still travelling.
      if (rt[i].exercise_active)
        continue;
      demand = true;
      if (rt[i].state != FH_ZS_WAIT_OPEN)
        ready_demand = true;
    }
    if (demand) {
      if (pump_demand_since_s == 0)
        pump_demand_since_s = now_s;
      pump_postrun_until_s = 0;
      uint32_t idle_s = pump_off_since_s ? (uint32_t)(now_s - pump_off_since_s) : cfg.pump_min_idle_s;
      if (!pump_cmd && ready_demand && idle_s >= cfg.pump_min_idle_s &&
          (uint32_t)(now_s - pump_demand_since_s) >= cfg.pump_startup_delay_s) {
        pump_cmd = true;
        pump_on_since_s = now_s;
      }
    } else {
      pump_demand_since_s = 0;
      if (!pump_cmd && cfg.pump_exercise_period_s &&
          (pump_last_exercise_s == 0 ||
           (uint32_t)(now_s - pump_last_exercise_s) >= cfg.pump_exercise_period_s) &&
          (!pump_off_since_s || (uint32_t)(now_s - pump_off_since_s) >= cfg.pump_min_idle_s)) {
        pump_cmd = true;
        pump_on_since_s = now_s;
        pump_exercise_until_s = now_s + cfg.pump_exercise_duration_s;
        pump_last_exercise_s = now_s;
      }
      if (pump_cmd) {
        uint32_t run_s = pump_on_since_s ? (uint32_t)(now_s - pump_on_since_s) : 0;
        bool exercising = pump_exercise_until_s && now_s < pump_exercise_until_s;
        if (!exercising) {
          pump_exercise_until_s = 0;
        }
        if (!exercising && run_s >= cfg.pump_min_run_s) {
          if (pump_postrun_until_s == 0)
            pump_postrun_until_s = now_s + cfg.pump_postrun_s;
          if (now_s >= pump_postrun_until_s) {
            pump_cmd = false;
            pump_off_since_s = now_s;
            pump_postrun_until_s = 0;
          }
        }
      }
    }
    if (!master_online) {
      pump_cmd = false;
      pump_demand_since_s = pump_postrun_until_s = pump_exercise_until_s = 0;
      pump_off_since_s = now_s;
    }
    if (!pump_last_pub_valid || pump_cmd != pump_last_pub_cmd ||
        (uint32_t)(now_s - last_pump_pub_s) >= 60UL) {
      pub_value_t(cfg.pump_addr, pump_cmd ? 255 : 0);
      pump_last_pub_valid = true;
      pump_last_pub_cmd = pump_cmd;
      last_pump_pub_s = now_s;
    }
  } else if (pump_last_pub_valid || pump_cmd) {
    pump_cmd = false;
    pump_last_pub_valid = false;
    pump_demand_since_s = pump_on_since_s = pump_off_since_s = pump_postrun_until_s = 0;
    pump_exercise_until_s = 0;
  }
  publishAggregates();
}

bool FloorHeatingModel::estimatedValveOpen(const FloorHeatingZone& z, const FloorHeatingZoneRuntime& r) const {
  // Actuator position is estimated from the last relay command and travel time.
  return z.valve_addr.length() && r.last_pub_valid && r.valve_motion_known &&
         r.valve_motion_open && !r.valve_motion_left_ms;
}

bool FloorHeatingModel::zoneCritical(const FloorHeatingZoneRuntime& r) const {
  return r.state == FH_ZS_FAULT || r.block == FH_BLK_NO_VALVE ||
         r.block == FH_BLK_FLOOR_OVERHEAT || r.block == FH_BLK_FLOOR_EMERGENCY ||
         r.block == FH_BLK_SAFE || r.block == FH_BLK_BOILER_INTERLOCK;
}

const char* FloorHeatingModel::controlModeState(const FloorHeatingZone& z,
                                               const FloorHeatingZoneRuntime& r, uint32_t now_s) const {
  if (!config_ok || !z.enabled) return nullptr;
  if (!r.manual_until_s || now_s >= r.manual_until_s) return "auto";
  if (r.exercise_active) return "exercise";
  return r.manual_cmd ? "open" : "close";
}

void FloorHeatingModel::publishAggregates() {
  uint8_t active_zones = 0;
  uint8_t open_valves = 0;
  uint8_t fault_zones = 0;
  bool    normal_request = false;
  uint8_t worst_q = FH_Q_UNKNOWN;
  bool    turbo_req = false;
  int16_t max_floor_dc = INT16_MIN;
  int16_t max_air_err_dc = INT16_MIN;
  float heat_load = 0.0f;
  float heat_fraction = 0.0f;
  uint8_t total_enabled = 0;
  uint8_t error_level = 0;
  String error_code = "ok";
  String error_text = "No errors";
  const bool maintenance_active = cfg.with_master && maintenance_command &&
      maintenance_command_ms &&
      (uint32_t)(millis() - maintenance_command_ms) <=
          (uint32_t)cfg.boiler_feedback_stale_s * 1000UL;

  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    const FloorHeatingZoneRuntime& r = rt[i];
    if (estimatedValveOpen(z, r))
      open_valves++;
    if (!z.enabled)
      continue;
    total_enabled++;
    if (r.normal_request)
      normal_request = true;
    const bool valve_ready = r.valve_cmd && r.state != FH_ZS_WAIT_OPEN &&
                             r.valve_motion_known && r.valve_motion_left_ms == 0;
    if (valve_ready && !r.exercise_active && !cfg.summer_mode) {
      active_zones++;
      heat_load += z.load_coefficient;
      bool air_ok = z.air_sensor_count && sensorUsable(r.air);
      bool floor_ok = sensorUsable(r.floor);
      float error = air_ok ? z.setpoint_c - r.air.value :
                    (floor_ok ? (z.air_sensor_count ? r.floor_target_c : z.setpoint_c) - r.floor.value : 0.0f);
      float fraction = constrain(error / z.supply_error_span_c, 0.0f, 1.0f);
      if (fraction > heat_fraction) heat_fraction = fraction;
    }
    const bool critical = zoneCritical(r);
    if (critical)
      fault_zones++;
    const bool warning = !critical &&
                         (r.state == FH_ZS_DEGRADED ||
                          r.air.quality >= FH_Q_STALE ||
                          r.floor.quality >= FH_Q_STALE ||
                          r.block == FH_BLK_AIR_LOST ||
                          r.block == FH_BLK_FLOOR_LOST ||
                          r.block == FH_BLK_BACKUP_AIR ||
                          r.block == FH_BLK_BACKUP_FLOOR);
    if (critical && error_level < 2) {
      error_level = 2;
      error_code = "zone_critical";
      error_text = z.name + ": " + String(blockName(r.block));
    } else if (warning && error_level == 0) {
      error_level = 1;
      error_code = "zone_warning";
      error_text = z.name + ": " + String(blockName(r.block));
    }
    // worst quality across sensors
    uint8_t zq = (r.air.quality > r.floor.quality) ? r.air.quality : r.floor.quality;
    if (zq > worst_q)
      worst_q = zq;
    if (sensorUsable(r.floor)) {
      float floor_v = r.floor_safety_valid ? r.floor_safety_max : r.floor.value;
      int16_t v = (int16_t)(floor_v * 10.0f);
      if (max_floor_dc == INT16_MIN || v > max_floor_dc)
        max_floor_dc = v;
    }
    bool control_ok = z.air_sensor_count ? sensorUsable(r.air) : sensorUsable(r.floor);
    if (control_ok && r.state != FH_ZS_FAULT) {
      float control_v = z.air_sensor_count ? r.air.value : r.floor.value;
      float err = z.setpoint_c - control_v;
      if (err > 0) {
        int16_t v = (int16_t)(err * 10.0f);
        if (max_air_err_dc == INT16_MIN || v > max_air_err_dc)
          max_air_err_dc = v;
      }
    }
    // Turbo is useful for floor-only zones as well as air-controlled zones.
    // Prefer the configured air reading when present; otherwise use the floor
    // control reading so a cold floor can request a short boiler boost.
    bool turbo_sensor_valid = false;
    float turbo_control_value = 0.0f;
    if (z.air_sensor_count && r.air.quality == FH_Q_VALID) {
      turbo_sensor_valid = true;
      turbo_control_value = r.air.value;
    } else if (!z.air_sensor_count && sensorUsable(r.floor)) {
      turbo_sensor_valid = true;
      turbo_control_value = r.floor.value;
    }
    if (z.turbo_allowed && r.state == FH_ZS_HEATING && turbo_sensor_valid &&
        (z.setpoint_c - turbo_control_value) > 0.8f &&
        sensorUsable(r.floor) && r.floor.value < (z.floor_max_c - 2.0f))
      turbo_req = true;
  }
  const uint32_t feedback_now_ms = millis();
  if (force_relays_off && cfg.with_master && cfg.boiler_feedback_enabled &&
      cfg.boiler_feedback_addr.length()) {
    error_level = 2;
    error_code = "boiler_feedback";
    error_text = String("Boiler feedback: ") + boilerFeedbackState(feedback_now_ms);
  }
  uint8_t demand_percent =
      total_enabled ? (uint8_t)((uint16_t)active_zones * 100U / total_enabled) : 0;
  const String status = error_level >= 2 ? "critical" :
                        (error_level == 1 ? "warning" : "ok");
  // A bad zone is isolated by evaluateZone().  Other healthy zones must still
  // be able to request the boiler.
  bool boiler_enable = cfg.with_master && active_zones > 0;
  float boiler_temp = cfg.supply_min_c;
  if (boiler_enable) {
    if (!maintenance_active) {
      boiler_temp += (cfg.supply_max_c - cfg.supply_min_c) *
                     heat_fraction;
      if (turbo_req && boiler_temp < cfg.supply_max_turbo_c)
        boiler_temp = cfg.supply_max_turbo_c;
    }
  } else {
    boiler_temp = 0.0f;
  }
  int16_t boiler_temp_dc = (int16_t)roundf(boiler_temp * 10.0f);

  const String base = "l" + url + ".";
#ifdef MQTT_CLIENT
  const String mqtt_base = cfg.ha_mqtt_prefix.length() ? ("m" + cfg.ha_mqtt_prefix + "/") : String();
#endif
  auto pub_both = [&](const String& key, unsigned int v) {
    pub_value_t(base + key, v);
#ifdef MQTT_CLIENT
    if (mqtt_base.length())
      pub_value_t(mqtt_base + key, v);
#endif
  };
  auto pub_both_s = [&](const String& key, const String& v) {
    pub_value_t(base + key, v);
#ifdef MQTT_CLIENT
    if (mqtt_base.length())
      pub_value_t(mqtt_base + key, v);
#endif
  };
  if (!agg_valid)
    pub_both("ok", config_ok ? 1 : 0);
  if (!agg_valid || demand_percent != agg_demand_percent)
    pub_both("demand_percent", demand_percent);
  if (!agg_valid || open_valves != agg_open_valves)
    pub_value_t(base + "open_valves", open_valves);
  if (!agg_valid || fault_zones != agg_fault_zones)
    pub_value_t(base + "fault_zones", fault_zones);
  if (!agg_valid || active_zones != agg_active_zones)
    pub_value_t(base + "active_zones", active_zones);
  // The local consumer already receives refreshed requests below.
  // Only the changed values need an additional WS update.
  if (!agg_valid || boiler_enable != agg_boiler_enable)
    ModelSendSocket(url + ".boiler_enable", boiler_enable ? "1" : "0");
  if (!agg_valid || turbo_req != agg_turbo_req)
    ModelSendSocket(url + ".turbo", turbo_req ? "1" : "0");
  const char* feedback_status = boilerFeedbackState(millis());
  if (!agg_valid || feedback_status != agg_feedback_status)
    pub_value_t(base + "boiler_feedback_status", feedback_status);
  if (!agg_valid || boiler_feedback_seen != agg_feedback_seen)
    pub_value_t(base + "boiler_feedback_seen", boiler_feedback_seen ? 1 : 0);
  if (!agg_valid || normal_request != agg_normal_request)
    pub_both("normal_request", normal_request ? 1 : 0);
  if (!agg_valid || heat_load != agg_heat_load)
    pub_both_s("heat_load", String(heat_load, 3));
  if (!agg_valid || worst_q != agg_quality)
    pub_both("quality", worst_q);
  if (!agg_valid || error_level != agg_error_level)
    pub_both("error_level", error_level);
  if (!agg_valid || error_code != agg_error_code)
    pub_both_s("error_code", error_code);
  if (!agg_valid || error_text != agg_error_text)
    pub_both_s("error", error_text);
  if (!agg_valid || status != agg_status)
    pub_both_s("status", status);
  if (!agg_valid || boiler_temp_dc != agg_boiler_temp_dc)
    pub_both_s("boiler_temperature", String(boiler_temp, 1));
  const int16_t maintenance_temp_dc = maintenance_average_c >= 0.0f
      ? (int16_t)roundf(maintenance_average_c * 10.0f) : INT16_MIN;
  const int16_t maintenance_target_dc = maintenance_setpoint_c >= 0.0f
      ? (int16_t)roundf(maintenance_setpoint_c * 10.0f) : INT16_MIN;
  const char* maintenance_status = maintenanceStatus();
  if (!agg_valid || maintenance_status != agg_maintenance_status)
    pub_both_s("maintenance_status", maintenance_status);
  if (!agg_valid || maintenance_target_dc != agg_maintenance_target_dc)
    pub_both_s("maintenance_setpoint", maintenance_target_dc == INT16_MIN
              ? "null" : String(maintenance_setpoint_c, 1));
  if (!agg_valid)
    pub_both_s("heating_control", heatingControl());
  if (!agg_valid || maintenance_temp_dc != agg_maintenance_temp_dc)
    pub_both_s("maintenance_temperature",
               maintenance_temp_dc != INT16_MIN ? String(maintenance_average_c, 1) : "-");
  if (max_floor_dc != INT16_MIN &&
      (!agg_valid || max_floor_dc != agg_max_floor_dc))
    pub_both_s("max_floor_t", String((float)max_floor_dc / 10.0f, 1));
  if (max_air_err_dc != INT16_MIN &&
      (!agg_valid || max_air_err_dc != agg_max_air_err_dc))
    pub_both_s("max_air_err", String((float)max_air_err_dc / 10.0f, 1));

  const uint32_t uptime_pub_ms = millis();
  const uint32_t now_s = uptime_pub_ms / 1000UL;
  const bool online = networkManager_connected;
  if (!agg_valid || online != agg_online)
    pub_value_t(base + "online", online ? 1 : 0);
  if (!last_uptime_pub_ms)
    pub_value_t(base + "last_reset", (int)esp_reset_reason());
  if (!last_uptime_pub_ms || (uint32_t)(uptime_pub_ms - last_uptime_pub_ms) >= 10000UL) {
    pub_value_t(base + "uptime", now_s);
    last_uptime_pub_ms = uptime_pub_ms;
  }
  if (!agg_valid || config_ok != agg_config_ok)
    pub_value_t(base + "config_ok", config_ok ? 1 : 0);
  const uint32_t pump_left_s = pump_postrun_until_s > now_s ? pump_postrun_until_s - now_s : 0;
  const uint8_t pump_state = pump_cmd ? (pump_postrun_until_s ? 3 : 2)
                                     : (pump_demand_since_s ? 1 : 0);
  const bool pump_changed = !agg_valid || pump_state != agg_pump_state;
  if (pump_changed) {
    const char* const pump_states[] = {"off", "startup_delay", "run", "postrun"};
    pub_value_t(base + "pump_state", pump_states[pump_state]);
  }
  if (!agg_valid || pump_cmd != (agg_pump_state >= 2))
    pub_value_t(base + "pump_cmd", pump_cmd ? 1 : 0);
  if (pump_changed || (pump_left_s && uptime_pub_ms - last_pump_left_pub_ms >= 5000UL)) {
    pub_value_t(base + "pump_left_s", pump_left_s);
    last_pump_left_pub_ms = uptime_pub_ms;
  }
  publishZoneDiagnostics(base);

#ifdef MQTT_CLIENT
  if (cfg.ha_mqtt_prefix.length()) {
    const String mqtt_base = "m" + cfg.ha_mqtt_prefix + "/zone/";
    for (uint8_t i = 0; i < cfg.zone_count; i++) {
      const FloorHeatingZone& z = cfg.zones[i];
      FloorHeatingZoneRuntime& r = rt[i];
      const String base = mqtt_base + String(i) + "/";
      const String zone_value = "m" + cfg.ha_mqtt_prefix + "/z" + String(i) + ".";
      pub_value_t(zone_value + "valve_state", valveState(r));
      pub_value_t(zone_value + "valve_motion_remaining_s", max(0, (int)valveMotionSeconds(r)));
      pub_value_t(base + "quality", qualityName(r.floor.quality));
      pub_value_t(base + "setpoint", String(z.setpoint_c, 1));
      pub_value_t(base + "enabled", z.enabled ? "1" : "0");
      const bool publish_sensors = r.last_mqtt_sensor_pub_s == 0 ||
          (uint32_t)(now_s - r.last_mqtt_sensor_pub_s) >= 30UL;
      if (publish_sensors) {
        if (r.floor_target_c > 0.0f)
          pub_value_t(base + "floor_target", String(r.floor_target_c, 1));
        if (floor_average_c >= 0.0f)
          pub_value_t(base + "floor_average", String(floor_average_c, 1));
        if (sensorUsable(r.air))
          pub_value_t(base + "air_temperature", String(r.air.value, 1));
        if (sensorUsable(r.floor))
          pub_value_t(base + "floor_temperature", String(r.floor.value, 1));
        for (uint8_t k = 0; k < z.air_sensor_count; k++)
          if (sensorUsable(r.air_raw[k]))
            pub_value_t(base + "air_raw/" + String(k), String(r.air_raw[k].value, 1));
        for (uint8_t k = 0; k < z.floor_sensor_count; k++)
          if (sensorUsable(r.floor_raw[k]))
            pub_value_t(base + "floor_raw/" + String(k), String(r.floor_raw[k].value, 1));
        r.last_mqtt_sensor_pub_s = now_s;
      }
    }
  }

#endif

  // Calculated values are also available on the local bus, independently of
  // Home Assistant configuration.
  const uint32_t calc_now_s = millis() / 1000UL;
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    FloorHeatingZoneRuntime& r = rt[i];
    if (!z.enabled || r.floor_target_c <= 0.0f ||
        (r.last_calc_pub_s && (uint32_t)(calc_now_s - r.last_calc_pub_s) < 30UL))
      continue;
    const String base = "l" + url + ".z" + String(i) + ".";
    pub_value_t(base + "floor_target", String(r.floor_target_c, 1));
    if (floor_average_c >= 0.0f)
      pub_value_t(base + "floor_average", String(floor_average_c, 1));
    r.last_calc_pub_s = calc_now_s;
  }

#if defined(BOILER_CTRL) || defined(MY_HOME_LINK)
  // Renew the local request even when its values have not changed.
  const uint32_t now_ms = millis();
  if (!agg_valid || now_ms - boiler_request_refresh_ms >= 5000UL ||
      boiler_enable != agg_boiler_enable || boiler_temp_dc != agg_boiler_temp_dc ||
      demand_percent != agg_demand_percent || turbo_req != agg_turbo_req ||
      worst_q != agg_quality || normal_request != agg_normal_request) {
    boiler_request_refresh_ms = now_ms;
    ModelRefreshLocalStart(url + ".boiler_temperature", String(boiler_temp, 1));
    ModelRefreshLocalStart(url + ".heat_load", String(heat_load, 3));
    ModelRefreshLocalStart(url + ".demand_percent", String(demand_percent));
    ModelRefreshLocalStart(url + ".turbo", turbo_req ? "1" : "0");
    ModelRefreshLocalStart(url + ".quality", String(worst_q));
    ModelRefreshLocalStart(url + ".boiler_enable", boiler_enable ? "1" : "0");
    ModelRefreshLocalStart(url + ".normal_request", normal_request ? "1" : "0");
  }
#endif

  agg_valid = true;
  agg_maintenance_temp_dc = maintenance_temp_dc;
  agg_maintenance_target_dc = maintenance_target_dc;
  agg_maintenance_status = maintenance_status;
  agg_online = online;
  agg_config_ok = config_ok;
  agg_pump_state = pump_state;
  agg_heat_load = heat_load;
  agg_demand_percent = demand_percent;
  agg_open_valves = open_valves;
  agg_fault_zones = fault_zones;
  agg_active_zones = active_zones;
  agg_feedback_status = feedback_status;
  agg_feedback_seen = boiler_feedback_seen;
  agg_quality = worst_q;
  agg_error_level = error_level;
  agg_error_code = error_code;
  agg_error_text = error_text;
  agg_status = status;
  agg_turbo_req = turbo_req;
  agg_max_floor_dc = max_floor_dc;
  agg_max_air_err_dc = max_air_err_dc;
  agg_boiler_temp_dc = boiler_temp_dc;
  agg_boiler_enable = boiler_enable;
  agg_normal_request = normal_request;
}

const char* FloorHeatingModel::valveState(const FloorHeatingZoneRuntime& r) const {
  if (r.state == FH_ZS_FAULT || r.block == FH_BLK_NO_VALVE ||
      (r.state != FH_ZS_DISABLED && (r.air.quality == FH_Q_FAULT || r.floor.quality == FH_Q_FAULT)) ||
      r.block == FH_BLK_FLOOR_EMERGENCY ||
      (r.block == FH_BLK_AIR_LOST && r.air.quality != FH_Q_UNKNOWN) ||
      (r.block == FH_BLK_FLOOR_LOST && r.floor.quality != FH_Q_UNKNOWN))
    return "fault";
  if (r.valve_cmd && r.valve_motion_open && (r.maintenance_valve || r.exercise_active))
    return r.valve_motion_left_ms ? "maintenance_opening" : "maintenance_open";
  if (r.valve_motion_left_ms)
    return r.valve_motion_open ? "opening" : "closing";
  if (!r.valve_motion_known)
    return "unavailable";
  return r.valve_motion_open ? "open" : "closed";
}

int32_t FloorHeatingModel::valveMotionSeconds(const FloorHeatingZoneRuntime& r) const {
  if (!r.valve_motion_started)
    return -1;
  return (r.valve_motion_left_ms + 999UL) / 1000UL;
}

void FloorHeatingModel::publishZoneDiagnostics(const String &localBase) {
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone &zone = cfg.zones[i];
    const FloorHeatingZoneRuntime &runtime = rt[i];
    FloorHeatingZoneDiagnostics &previous = publishedZone[i];
    const bool first = !agg_valid || !previous.valid;
    const String base = localBase + "z" + String(i) + ".";

    const String floor = sensorUsable(runtime.floor) ? String(runtime.floor.value, 1) : "-";
    const String air = zone.air_sensor_count && sensorUsable(runtime.air) ? String(runtime.air.value, 1) : "null";
    const String setpoint(zone.setpoint_c, 1);
    const String target = runtime.floor_target_c > 0.0f ? String(runtime.floor_target_c, 1) : "-";

    if (first)
      pub_value_t(base + "zone_index", i);
    if (first || floor != previous.floorTemperature) {
      pub_value_t(base + "floor_temperature", floor);
      pub_value_t(base + "floor", floor);
    }
    if (first || air != previous.airTemperature) {
      pub_value_t(base + "air_temperature", air);
      pub_value_t(base + "air", air == "null" ? String("-") : air);
    }
    if (first || setpoint != previous.setpoint)
      pub_value_t(base + "setpoint_c", setpoint);
    if (first || target != previous.floorTarget)
      pub_value_t(base + "floor_target", target);
    if (first || zone.enabled != previous.enabled)
      pub_value_t(base + "enabled", zone.enabled ? 1 : 0);
    const char* control_mode = controlModeState(zone, runtime, millis() / 1000UL);
    // State and commands use different addresses. Never replay a command from the local bus.
    if (first || control_mode != previous.controlMode)
      pub_value_t(base + "control_mode_state", control_mode ? control_mode : "null");
    previous.controlMode = control_mode;
    const char* valve_state = valveState(runtime);
    const int32_t motion_s = valveMotionSeconds(runtime);
    if (first || valve_state != previous.valveState)
      pub_value_t(base + "valve_state", valve_state);
    if (first || motion_s != previous.valveMotionSeconds) {
      if (motion_s < 0)
        pub_value_t(base + "valve_motion_remaining_s", "null");
      else
        pub_value_t(base + "valve_motion_remaining_s", (int)motion_s);
    }
    previous.valveState = valve_state;
    previous.valveMotionSeconds = motion_s;
    const uint8_t airQuality = runtime.air.quality;
    const uint8_t floorQuality = runtime.floor.quality;
    if (first || max(airQuality, floorQuality) != max(previous.airQuality, previous.floorQuality))
      pub_value_t(base + "sensor_quality", qualityName(max(airQuality, floorQuality)));
    if (first || airQuality != previous.airQuality)
      pub_value_t(base + "quality_air", qualityName(airQuality));
    if (first || floorQuality != previous.floorQuality)
      pub_value_t(base + "quality_floor", qualityName(floorQuality));
    previous.floorTemperature = floor;
    previous.airTemperature = air;
    previous.setpoint = setpoint;
    previous.floorTarget = target;
    previous.airQuality = airQuality;
    previous.floorQuality = floorQuality;
    previous.enabled = zone.enabled;
    previous.valid = true;
  }
}

const char* FloorHeatingModel::stateName(uint8_t s) const {
  switch (s) {
    case FH_ZS_DISABLED:   return "DISABLED";
    case FH_ZS_IDLE:       return "IDLE";
    case FH_ZS_WAIT_OPEN:  return "WAIT_OPEN";
    case FH_ZS_HEATING:    return "HEATING";
    case FH_ZS_WAIT_CLOSE: return "WAIT_CLOSE";
    case FH_ZS_DEGRADED:   return "FAULT";
    case FH_ZS_FAULT:      return "FAULT";
  }
  return "?";
}

const char* FloorHeatingModel::qualityName(uint8_t q) const {
  switch (q) {
    case FH_Q_VALID:    return "valid";
    case FH_Q_STALE:    return "stale";
    case FH_Q_DEGRADED: return "degraded";
    case FH_Q_FAULT:    return "fault";
  }
  return "unknown";
}

const char* FloorHeatingModel::blockName(uint8_t b) const {
  switch (b) {
    case FH_BLK_NONE:            return "";
    case FH_BLK_DISABLED:        return "disabled";
    case FH_BLK_NO_VALVE:        return "no_valve";
    case FH_BLK_AIR_LOST:        return "air_lost";
    case FH_BLK_FLOOR_LOST:      return "floor_lost";
    case FH_BLK_FLOOR_OVERHEAT:  return "floor_overheat";
    case FH_BLK_FLOOR_EMERGENCY: return "floor_emergency";
    case FH_BLK_MIN_CLOSE:       return "min_close";
    case FH_BLK_MIN_OPEN:        return "min_open";
    case FH_BLK_SETPOINT:        return "setpoint";
    case FH_BLK_FAULT:           return "fault";
    case FH_BLK_BACKUP_AIR:      return "backup_air";
    case FH_BLK_BACKUP_FLOOR:    return "backup_floor";
    case FH_BLK_SAFE:            return "safe";
    case FH_BLK_MANUAL:          return "manual";
    case FH_BLK_EXERCISE:        return "exercise";
    case FH_BLK_BOILER_INTERLOCK: return "boiler_interlock";
  }
  return "?";
}

void FloorHeatingModel::updateMaintenance(uint32_t now_s, bool heat_allowed) {
  float measured = 0.0f;
  float target = 0.0f;
  uint8_t count = 0;
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    if (!z.enabled || !z.valve_addr.length())
      continue;
    const bool uses_air = z.air_sensor_count > 0;
    const FloorHeatingSensorRuntime& sensor = uses_air ? rt[i].air : rt[i].floor;
    if ((!uses_air && !z.floor_sensor_count) || !sensorUsable(sensor))
      continue;
    // A zone participates until it reaches its own upper limit.  Once it is
    // warm enough it drops out, and the aggregate is recalculated from the
    // remaining valves without interrupting their maintenance cycle.
    if (sensor.value >= z.setpoint_c + z.hyst_off_c)
      continue;
    measured += sensor.value;
    target += z.setpoint_c;
    count++;
  }

  maintenance_average_c = count ? measured / count : -1.0f;
  maintenance_setpoint_c = count ? target / count : -1.0f;
  if (!cfg.maintenance_mode || cfg.summer_mode || !heat_allowed || !count) {
    maintenance_heat = false;
    maintenance_since_s = 0;
  } else if (!maintenance_heat) {
    if (!maintenance_since_s)
      maintenance_since_s = now_s;
    if ((uint32_t)(now_s - maintenance_since_s) >= cfg.maintenance_delay_s)
      maintenance_heat = true;
  }
}

const char* FloorHeatingModel::heatingControl() const {
  if (cfg.with_master)
    return cfg.maintenance_mode ? "with_master+maintenance" : "with_master";
  return cfg.maintenance_mode ? "maintenance" : "manual";
}

const char* FloorHeatingModel::maintenanceStatus() const {
  if (!maintenance_heat)
    return "idle";
  if (cfg.with_master && (!maintenance_command || !maintenance_command_ms ||
      (uint32_t)(millis() - maintenance_command_ms) >
          (uint32_t)cfg.boiler_feedback_stale_s * 1000UL))
    return "idle";
  if (cfg.with_master && cfg.master_result_addr.length() &&
      (master_result != 2 || !masterResultFresh(millis())))
    return "requested";
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZoneRuntime& r = rt[i];
    if (r.maintenance_valve && strcmp(valveState(r), "maintenance_open") == 0)
      return "heating";
  }
  return "requested";
}

bool FloorHeatingModel::masterResultFresh(uint32_t now_ms) const {
  return master_result_ms &&
      (uint32_t)(now_ms - master_result_ms) <= (uint32_t)cfg.boiler_feedback_stale_s * 1000UL;
}

const char* FloorHeatingModel::boilerFeedbackState(uint32_t now_ms) const {
  if (!cfg.with_master || !cfg.boiler_feedback_enabled)
    return "disabled";
  if (!cfg.boiler_feedback_addr.length())
    return "not_configured";
  if (!boiler_feedback_seen)
    return "waiting";
  if ((uint32_t)(now_ms - boiler_feedback_ms) >
      (uint32_t)cfg.boiler_feedback_stale_s * 1000UL)
    return "stale";
  return boiler_feedback_enable ? "allow" : "boiler_off";
}

bool FloorHeatingModel::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

#if defined(WEB_VALUES_STATIC_BUFFER) && defined(ESP32)
  JsonDocument& reply = webValuesBuffer;
  reply.clear();
#else
  DynamicJsonDocument reply(FLOOR_HEATING_HTTP_BUF);
  if (!reply.capacity()) {
    server.send(503, "text/plain", "Floor heating temporarily unavailable");
    return true;
  }
#endif

  bool seen_prefix = false, seen_pump = false, seen_valve = false;
  bool write = false;
  const bool edit_zone = server.hasArg("save_zone") || server.hasArg("delete_zone");
  bool seen_index = false, seen_id = false;
  byte zone_index = 0;
  for (int i = 0; i < server.args(); i++) {
    String key = server.argName(i);
    if (key == "save_general" || key == "reset_boiler_feedback" || key == "add_zone" ||
        key == "delete_zone" || key == "save_zone" || key == "cmd" || key == "raw_json") {
      if (write || server.method() != HTTP_POST || server.hasArg("export")) {
        server.send(400, "application/json", "{\"err\":\"Submit one heating operation by POST.\"}");
        return true;
      }
      write = true;
    }
    if (edit_zone && (key == "zone_index" || key == "id")) {
      String text = server.arg(i);
      byte index;
      if ((key == "zone_index" ? seen_index : seen_id) ||
          !parseByteField(text, 0, text.length(), 255, index) || index >= cfg.zone_count ||
          ((seen_index || seen_id) && index != zone_index)) {
        server.send(400, "application/json", "{\"err\":\"Invalid zone index.\"}");
        return true;
      }
      if (key == "zone_index") seen_index = true;
      else seen_id = true;
      zone_index = index;
    }
    if (key == "pump_addr[]" || key == "valve_addr[]" ||
        (key == "pump_addr" && (seen_pump || (cfg.pump_addr.length() && server.arg(i) != cfg.pump_addr))) ||
        (key == "valve_addr" && seen_valve)) {
      server.send(400, "application/json", "{\"err\":\"Invalid output address.\"}");
      return true;
    }
    if (key == "pump_addr") seen_pump = true;
    if (key == "valve_addr") seen_valve = true;
    if (key == "ha_mqtt_prefix[]" ||
        (key == "ha_mqtt_prefix" && (seen_prefix || server.arg(i) != cfg.ha_mqtt_prefix))) {
      server.send(400, "application/json", "{\"err\":\"MQTT prefix is read-only.\"}");
      return true;
    }
    if (key == "ha_mqtt_prefix") seen_prefix = true;
  }
  if (edit_zone && !seen_index && (!seen_id || server.hasArg("delete_zone"))) {
    server.send(400, "application/json", "{\"err\":\"Invalid zone request.\"}");
    return true;
  }
  if (server.hasArg("save_zone") && seen_valve && cfg.zones[zone_index].valve_addr.length() &&
      server.arg("valve_addr") != cfg.zones[zone_index].valve_addr) {
    server.send(400, "application/json", "{\"err\":\"Valve address is read-only.\"}");
    return true;
  }
  if (server.hasArg("raw_json") && server.args() != 1) {
    server.send(400, "application/json", "{\"err\":\"Submit one configuration.\"}");
    return true;
  }

  if (server.hasArg("export")) {
    if (server.hasArg("state")) {
      reply["summer_mode"] = cfg.summer_mode;
      JsonArray zones = reply.createNestedArray("zones");
      for (uint8_t i = 0; i < cfg.zone_count; i++) {
        JsonObject z = zones.createNestedObject();
        z["setpoint_c"] = cfg.zones[i].setpoint_c;
        z["enabled"] = cfg.zones[i].enabled;
      }
    } else serializeConfig(reply);
    String out;
    serializeJson(reply, out);
    server.send(200, "application/json", out);
    return true;
  }

  if (server.hasArg("save_general")) {
    FloorHeatingConfig next = cfg;
    if (server.hasArg("floor_name")) next.floor_name = server.arg("floor_name");
    if (server.hasArg("pump_addr")) next.pump_addr = server.arg("pump_addr");
    if (server.hasArg("boiler_feedback_enabled"))
      next.boiler_feedback_enabled = server.arg("boiler_feedback_enabled").toInt() != 0;
    if (server.hasArg("boiler_feedback_addr"))
      next.boiler_feedback_addr = server.arg("boiler_feedback_addr");
    if (server.hasArg("boiler_feedback_stale_s"))
      next.boiler_feedback_stale_s = server.arg("boiler_feedback_stale_s").toInt();
    if (server.hasArg("summer_mode"))
      next.summer_mode = server.arg("summer_mode").toInt() != 0;
    if (server.hasArg("maintenance_mode"))
      next.maintenance_mode = server.arg("maintenance_mode").toInt() != 0;
    if (server.hasArg("with_master"))
      next.with_master = server.arg("with_master").toInt() != 0;
    if (server.hasArg("heating_control")) {
      const String control = server.arg("heating_control");
      if (control != "manual" && control != "maintenance" &&
          control != "with_master" && control != "with_master+maintenance") {
        server.send(400, "application/json", "{\"error\":\"invalid heating_control\"}");
        return true;
      }
      next.with_master = control == "with_master" || control == "with_master+maintenance";
      next.maintenance_mode = control == "maintenance" || control == "with_master+maintenance";
    }
    if (server.hasArg("master_result_addr"))
      next.master_result_addr = server.arg("master_result_addr");
    if (server.hasArg("maintenance_delay_s"))
      next.maintenance_delay_s = server.arg("maintenance_delay_s").toInt();
    if (server.hasArg("supply_min_c")) next.supply_min_c = server.arg("supply_min_c").toFloat();
    if (server.hasArg("supply_max_c")) next.supply_max_c = server.arg("supply_max_c").toFloat();
    if (server.hasArg("supply_max_turbo_c")) next.supply_max_turbo_c = server.arg("supply_max_turbo_c").toFloat();
    if (server.hasArg("supply_max_rate_c_per_min"))
      next.supply_max_rate_c_per_min = server.arg("supply_max_rate_c_per_min").toFloat();
    if (server.hasArg("pump_postrun_s")) next.pump_postrun_s = server.arg("pump_postrun_s").toInt();
    if (server.hasArg("pump_startup_delay_s")) next.pump_startup_delay_s = server.arg("pump_startup_delay_s").toInt();
    if (server.hasArg("pump_exercise_period_s")) next.pump_exercise_period_s = server.arg("pump_exercise_period_s").toInt();
    if (server.hasArg("pump_exercise_duration_s")) next.pump_exercise_duration_s = server.arg("pump_exercise_duration_s").toInt();
    if (server.hasArg("pump_min_run_s")) next.pump_min_run_s = server.arg("pump_min_run_s").toInt();
    if (server.hasArg("pump_min_idle_s")) next.pump_min_idle_s = server.arg("pump_min_idle_s").toInt();
    String verr;
    if (!validate(next, verr)) {
      reply["err"] = verr;
    } else {
      if (cfg.with_master != next.with_master || cfg.master_result_addr != next.master_result_addr)
        master_result_ms = 0;
      config_ok = true;
      applyConfig(&next);
      agg_valid = false;
      reply["msg"] = "General settings applied; save pending (10s)";
      reply["refresh"] = true;
    }
  }

  if (server.hasArg("reset_boiler_feedback")) {
    boiler_feedback_ms = 0;
    boiler_feedback_seen = false;
    boiler_feedback_enable = false;
    force_relays_off = cfg.with_master && cfg.boiler_feedback_enabled && cfg.boiler_feedback_addr.length() != 0;
    agg_valid = false;
    reply["msg"] = "Boiler feedback reset; waiting for a fresh signal";
  }

  if (server.hasArg("add_zone")) {
    if (cfg.zone_count >= FLOOR_HEATING_MAX_ZONES) {
      reply["err"] = "maximum zone count reached";
    } else {
      FloorHeatingConfig defaults;
      setDefaults(defaults);
      FloorHeatingConfig next = cfg;
      next.zones[next.zone_count] = defaults.zones[0];
      next.zones[next.zone_count].name = "Zone " + String(next.zone_count + 1);
      next.zone_count++;
      config_ok = true;
      applyConfig(&next);
      agg_valid = false;
      reply["msg"] = "Zone added; save pending (10s)";
      reply["refresh"] = true;
    }
  }

  if (server.hasArg("delete_zone")) {
    int zi = zone_index;
    if (zi < 0 || zi >= cfg.zone_count) {
      reply["err"] = "bad zone";
    } else {
      FloorHeatingConfig next = cfg;
      for (uint8_t i = zi; i + 1 < next.zone_count; i++)
        next.zones[i] = next.zones[i + 1];
      next.zone_count--;
      auto remap = [zi](int8_t& index) {
        if (index == zi) index = -1;
        else if (index > zi) index--;
      };
      for (uint8_t i = 0; i < next.zone_count; i++) {
        remap(next.zones[i].backup_air_zone);
        remap(next.zones[i].backup_floor_zone);
      }
      String verr;
      if (!validate(next, verr)) {
        reply["err"] = verr;
      } else {
        config_ok = true;
        applyConfig(&next);
        agg_valid = false;
        reply["msg"] = "Zone removed; save pending (10s)";
        reply["refresh"] = true;
      }
    }
  }

  if (server.hasArg("save_zone")) {
    int zi = zone_index;
    if (zi < 0 || zi >= cfg.zone_count) {
      reply["err"] = "bad zone";
    } else {
      FloorHeatingConfig next = cfg;
      FloorHeatingZone& z = next.zones[zi];
      if (server.hasArg("zone_name")) z.name = server.arg("zone_name");
      if (server.hasArg("zone_enabled")) z.enabled = server.arg("zone_enabled").toInt() != 0;
      if (server.hasArg("turbo_allowed")) z.turbo_allowed = server.arg("turbo_allowed").toInt() != 0;
      if (server.hasArg("air_aggregate")) z.air_aggregate = server.arg("air_aggregate").toInt();
      if (server.hasArg("floor_aggregate")) z.floor_aggregate = server.arg("floor_aggregate").toInt();
      if (server.hasArg("air_addr_1")) {
        z.air_sensor_count = 0;
        for (uint8_t i = 0; i < FLOOR_HEATING_AIRS_PER_ZONE; i++) {
          String a = server.arg("air_addr_" + String(i + 1));
          a.trim();
          if (a.length()) z.air_addrs[z.air_sensor_count++] = a;
        }
      }
      if (server.hasArg("floor_addr_1")) {
        z.floor_sensor_count = 0;
        for (uint8_t i = 0; i < FLOOR_HEATING_FLOORS_PER_ZONE; i++) {
          String a = server.arg("floor_addr_" + String(i + 1));
          a.trim();
          if (a.length()) z.floor_addrs[z.floor_sensor_count++] = a;
        }
      }
#define FH_HTTP_SET_INT(field) if (server.hasArg(#field)) z.field = server.arg(#field).toInt()
#define FH_HTTP_SET_FLOAT(field) if (server.hasArg(#field)) z.field = server.arg(#field).toFloat()
      if (server.hasArg("valve_addr")) z.valve_addr = server.arg("valve_addr");
      FH_HTTP_SET_INT(valve_type);
      FH_HTTP_SET_FLOAT(load_coefficient);
      FH_HTTP_SET_FLOAT(supply_error_span_c);
      FH_HTTP_SET_FLOAT(setpoint_c);
      FH_HTTP_SET_FLOAT(hyst_on_c);
      FH_HTTP_SET_FLOAT(hyst_off_c);
      FH_HTTP_SET_FLOAT(floor_max_c);
      FH_HTTP_SET_FLOAT(floor_emergency_c);
      FH_HTTP_SET_INT(valve_min_open_s);
      FH_HTTP_SET_INT(valve_min_close_s);
      FH_HTTP_SET_INT(valve_actuator_open_s);
      FH_HTTP_SET_INT(air_stale_s);
      FH_HTTP_SET_INT(air_degraded_s);
      FH_HTTP_SET_INT(air_offline_s);
      FH_HTTP_SET_INT(floor_stale_s);
      FH_HTTP_SET_INT(floor_degraded_s);
      FH_HTTP_SET_INT(floor_offline_s);
      FH_HTTP_SET_INT(fallback_max_s);
      FH_HTTP_SET_INT(fallback_air_lost);
      FH_HTTP_SET_INT(fallback_floor_lost);
      FH_HTTP_SET_INT(fallback_both_lost);
      FH_HTTP_SET_INT(backup_air_zone);
      FH_HTTP_SET_INT(backup_floor_zone);
      FH_HTTP_SET_FLOAT(backup_setpoint_offset_c);
      FH_HTTP_SET_FLOAT(backup_floor_margin_c);
      FH_HTTP_SET_INT(exercise_interval_days);
      FH_HTTP_SET_INT(exercise_duration_s);
#undef FH_HTTP_SET_INT
#undef FH_HTTP_SET_FLOAT
      String verr;
      if (!validate(next, verr)) {
        reply["err"] = verr;
      } else {
        config_ok = true;
        applyConfig(&next);
        agg_valid = false;
        reply["msg"] = "Zone applied; save pending (10s)";
        reply["refresh"] = true;
      }
    }
  }

  // Service commands: cmd=open/close/auto/reset_fault/exercise, zone=N, dur=seconds
  if (server.hasArg("cmd")) {
    String cmd = server.arg("cmd");
    int zone = server.hasArg("zone") ? server.arg("zone").toInt() : -1;
    uint32_t dur = server.hasArg("dur") ? (uint32_t)server.arg("dur").toInt() : 60;
    if (dur > FH_MANUAL_MAX_S) dur = FH_MANUAL_MAX_S;
    uint32_t now_s = millis() / 1000UL;
    if (zone < 0 || zone >= (int)cfg.zone_count) {
      reply["err"] = "bad zone";
    } else if (cmd == "open" || cmd == "close") {
      rt[zone].manual_cmd = (cmd == "open");
      rt[zone].manual_until_s = now_s + dur;
      rt[zone].exercise_active = false;
      reply["msg"] = cmd + " zone " + String(zone) + " for " + String(dur) + "s";
    } else if (cmd == "auto") {
      rt[zone].manual_until_s = 0;
      rt[zone].manual_cmd = false;
      rt[zone].exercise_active = false;
      reply["msg"] = "auto zone " + String(zone);
    } else if (cmd == "reset_fault") {
      rt[zone].state = FH_ZS_IDLE;
      rt[zone].state_since_s = now_s;
      rt[zone].fallback_entered_s = 0;
      reply["msg"] = "fault reset zone " + String(zone);
    } else if (cmd == "exercise") {
      uint16_t edur = cfg.zones[zone].exercise_duration_s;
      if (edur == 0) edur = 60;
      rt[zone].manual_cmd = true;
      rt[zone].manual_until_s = now_s + edur;
      rt[zone].exercise_active = true;
      rt[zone].last_valve_open_s = now_s;
      reply["msg"] = "exercise zone " + String(zone);
    } else {
      reply["err"] = "unknown cmd";
    }
    String out;
    serializeJson(reply, out);
    server.send(200, "application/json", out);
    return true;
  }

  if (server.hasArg("raw_json")) {
    DynamicJsonDocument incoming(FLOOR_HEATING_JSON_BUF);
    DeserializationError err = deserializeJson(incoming, server.arg("raw_json"));
    if (err) {
      reply["err"] = String("parse: ") + err.c_str();
    } else {
      FloorHeatingConfig tmp;
      setDefaults(tmp);
      tmp.ha_mqtt_prefix = cfg.ha_mqtt_prefix;
      tmp.pump_addr = cfg.pump_addr;
      for (uint8_t i = 0; i < cfg.zone_count; i++)
        tmp.zones[i].valve_addr = cfg.zones[i].valve_addr;
      parseConfig(incoming, tmp);
      bool changed = cfg.pump_addr.length() && tmp.pump_addr != cfg.pump_addr;
      for (uint8_t i = 0; i < cfg.zone_count; i++) {
        const String& valve = cfg.zones[i].valve_addr;
        if (valve.length() && (i >= tmp.zone_count || tmp.zones[i].valve_addr != valve))
          changed = true;
      }
      if (changed || incoming["zones"].size() > FLOOR_HEATING_MAX_ZONES) {
        server.send(400, "application/json", "{\"err\":\"Invalid heating outputs.\"}");
        return true;
      }
      if (tmp.ha_mqtt_prefix != cfg.ha_mqtt_prefix ||
          (incoming.containsKey("ha_mqtt_prefix") && !incoming["ha_mqtt_prefix"].is<const char*>())) {
        server.send(400, "application/json", "{\"err\":\"MQTT prefix is read-only.\"}");
        return true;
      }
      String verr;
      if (!validate(tmp, verr)) {
        reply["err"] = verr;
      } else {
        config_ok = true;
        applyConfig(&tmp);
        agg_valid = false;
        reply["msg"] = "Applied; save pending (10s)";
      }
    }
  }

  reply["save_pending"] = save_config_pending || save_state_pending;
  reply["save_error"] = save_error;
  reply["config_ok"] = config_ok;
  reply["zone_count"] = cfg.zone_count;
  reply["heat_load"] = agg_heat_load;
  reply["floor_name"] = cfg.floor_name;
  reply["pump_addr"] = cfg.pump_addr;
  reply["boiler_feedback_enabled"] = cfg.boiler_feedback_enabled ? 1 : 0;
  reply["boiler_feedback_addr"] = cfg.boiler_feedback_addr;
  reply["boiler_feedback_stale_s"] = cfg.boiler_feedback_stale_s;
  reply["summer_mode"] = cfg.summer_mode ? 1 : 0;
  reply["master_result_addr"] = cfg.master_result_addr;
  reply["heating_control"] = heatingControl();
  reply["maintenance_status"] = maintenanceStatus();
  if (maintenance_setpoint_c >= 0.0f)
    reply["maintenance_setpoint"] = maintenance_setpoint_c;
  reply["maintenance_delay_s"] = cfg.maintenance_delay_s;
  reply["maintenance_temperature"] = maintenance_average_c;
  reply["ha_mqtt_prefix"] = cfg.ha_mqtt_prefix;
  reply["supply_min_c"] = cfg.supply_min_c;
  reply["supply_max_c"] = cfg.supply_max_c;
  reply["supply_max_turbo_c"] = cfg.supply_max_turbo_c;
  reply["supply_max_rate_c_per_min"] = cfg.supply_max_rate_c_per_min;
  reply["pump_postrun_s"] = cfg.pump_postrun_s;
  reply["pump_startup_delay_s"] = cfg.pump_startup_delay_s;
  reply["pump_exercise_period_s"] = cfg.pump_exercise_period_s;
  reply["pump_exercise_duration_s"] = cfg.pump_exercise_duration_s;
  reply["pump_min_run_s"] = cfg.pump_min_run_s;
  reply["pump_min_idle_s"] = cfg.pump_min_idle_s;
  reply["pump_cmd"] = pump_cmd;
  reply["pump_state"] = pump_cmd ? (pump_postrun_until_s ? "postrun" : "run")
                                  : (pump_demand_since_s ? "startup_delay" : "off");
  reply["pump_left_s"] = pump_postrun_until_s > millis() / 1000UL
                            ? pump_postrun_until_s - millis() / 1000UL : 0;

#ifdef OPENTHERM
  writeOpenThermTelemetry(reply.createNestedObject("opentherm"));
#endif
  auto add_air = [&](JsonObject item, uint8_t zone) {
    const auto& air = rt[zone].air;
    const bool available = cfg.zones[zone].air_sensor_count && sensorUsable(air);
    item["air_temperature"] = nullptr;
    item["air_temperature_age_s"] = nullptr;
    if (available) {
      item["air_temperature"] = air.value;
      item["air_temperature_age_s"] = (millis() - air.last_ms) / 1000UL;
    }
  };

  if (server.hasArg("id")) {
    int zi = server.arg("id").toInt();
    if (zi >= 0 && zi < cfg.zone_count) {
      const FloorHeatingZone& z = cfg.zones[zi];
      reply["zone_index"] = zi;
      reply["zone_number"] = zi + 1;
      reply["zone_name"] = z.name;
      add_air(reply.as<JsonObject>(), zi);
      reply["zone_enabled"] = z.enabled ? 1 : 0;
      reply["turbo_allowed"] = z.turbo_allowed ? 1 : 0;
      reply["air_aggregate"] = z.air_aggregate;
      reply["floor_aggregate"] = z.floor_aggregate;
      for (uint8_t i = 0; i < FLOOR_HEATING_AIRS_PER_ZONE; i++)
        reply["air_addr_" + String(i + 1)] = i < z.air_sensor_count ? z.air_addrs[i] : "";
      for (uint8_t i = 0; i < FLOOR_HEATING_FLOORS_PER_ZONE; i++)
        reply["floor_addr_" + String(i + 1)] = i < z.floor_sensor_count ? z.floor_addrs[i] : "";
      reply["valve_addr"] = z.valve_addr;
      reply["valve_type"] = z.valve_type;
      reply["load_coefficient"] = z.load_coefficient;
      reply["supply_error_span_c"] = z.supply_error_span_c;
      reply["setpoint_c"] = z.setpoint_c;
      reply["hyst_on_c"] = z.hyst_on_c;
      reply["hyst_off_c"] = z.hyst_off_c;
      reply["floor_max_c"] = z.floor_max_c;
      reply["floor_emergency_c"] = z.floor_emergency_c;
      reply["valve_min_open_s"] = z.valve_min_open_s;
      reply["valve_min_close_s"] = z.valve_min_close_s;
      reply["valve_actuator_open_s"] = z.valve_actuator_open_s;
      reply["air_stale_s"] = z.air_stale_s;
      reply["air_degraded_s"] = z.air_degraded_s;
      reply["air_offline_s"] = z.air_offline_s;
      reply["floor_stale_s"] = z.floor_stale_s;
      reply["floor_degraded_s"] = z.floor_degraded_s;
      reply["floor_offline_s"] = z.floor_offline_s;
      reply["fallback_max_s"] = z.fallback_max_s;
      reply["fallback_air_lost"] = z.fallback_air_lost;
      reply["fallback_floor_lost"] = z.fallback_floor_lost;
      reply["fallback_both_lost"] = z.fallback_both_lost;
      reply["backup_air_zone"] = z.backup_air_zone;
      reply["backup_floor_zone"] = z.backup_floor_zone;
      reply["backup_setpoint_offset_c"] = z.backup_setpoint_offset_c;
      reply["backup_floor_margin_c"] = z.backup_floor_margin_c;
      reply["exercise_interval_days"] = z.exercise_interval_days;
      reply["exercise_duration_s"] = z.exercise_duration_s;
      reply["back_href"] = "#floor_heating";
      reply["back_name"] = "Back to zones";
    } else {
      reply["err"] = "bad zone";
    }
  }
  JsonArray zones = reply.createNestedArray("zones");
  uint32_t now_s = millis() / 1000UL;
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    const FloorHeatingZoneRuntime& r = rt[i];
    JsonObject item = zones.createNestedObject();
    item["zone_index"] = i;
    item["zone"] = i + 1;
    item["name"] = z.name;
    item["href"] = "#floor_heating_zone:id=" + String(i);
    item["href_name"] = "Configure";
    item["mode"] = z.air_sensor_count && z.floor_sensor_count
                       ? "air + floor"
                       : (z.air_sensor_count ? "air" : "floor/radiator");
    item["air"] = sensorUsable(r.air) ? String(r.air.value, 1) : "-";
    add_air(item, i);
    item["air_quality"] = z.air_sensor_count ? qualityName(r.air.quality) : "not configured";
    item["floor"] = sensorUsable(r.floor) ? String(r.floor.value, 1) : "-";
    item["floor_target"] = r.floor_target_c > 0.0f ? String(r.floor_target_c, 1) : "-";
    item["floor_quality"] = z.floor_sensor_count ? qualityName(r.floor.quality) : "not configured";
    const int32_t motion_s = valveMotionSeconds(r);
    item["valve_state"] = valveState(r);
    if (motion_s < 0)
      item["valve_motion_remaining_s"] = nullptr;
    else
      item["valve_motion_remaining_s"] = motion_s;
  }

  String out;
  serializeJson(reply, out);
  server.send(200, "application/json", out);
  return true;
}

void FloorHeatingModel::val(JsonDocument& root) {
  writeValues(root, true, 0, cfg.zone_count);
}

bool FloorHeatingModel::socketValuesPage(JsonDocument &root, size_t page) {
  if (page > cfg.zone_count)
    return false;
  if (page == 0)
    writeValues(root, true, 0, 0);
  else
    writeValues(root, false, page - 1, page);
  return true;
}

void FloorHeatingModel::writeValues(JsonDocument &root, bool aggregates, uint8_t firstZone, uint8_t endZone) {
  JsonObject group = root.createNestedObject();
  if (aggregates) {
    group["title"] = "Floor Heating";
    group["href"] = "/#" + url;
  } else {
    const String zone_title = cfg.zones[firstZone].name.length()
                                ? cfg.zones[firstZone].name
                                : (String("Zone ") + String(firstZone + 1));
    group["title"] = zone_title;
    group["href"] = "#floor_heating_zone:id=" + String(firstZone);
  }
  JsonArray values = group.createNestedArray("data");
  const String mqtt_prefix = cfg.ha_mqtt_prefix.length() ? ("m" + cfg.ha_mqtt_prefix) : String();
  auto add_text = [&](const String& code, const String& value, bool mqtt = true) {
    JsonObject item = values.createNestedObject();
    item["code"] = code;
    item["local"] = "l" + code;
    item["type"] = "in.text";
    item["val"] = value;
    if (mqtt && mqtt_prefix.length()) item["mqtt"] = mqtt_prefix + "/" + code.substring(url.length() + 1);
  };
  auto add_int = [&](const String& code, int value, bool available = true, bool mqtt = true) {
    JsonObject item = values.createNestedObject();
    item["code"] = code;
    item["local"] = "l" + code;
    item["type"] = "in.int";
    if (available)
      item["val"] = value;
    else
      item["val"] = nullptr;
    if (mqtt && mqtt_prefix.length()) item["mqtt"] = mqtt_prefix + "/" + code.substring(url.length() + 1);
  };
  auto add_digital = [&](const String& code, int value) {
    JsonObject item = values.createNestedObject();
    item["code"] = code;
    item["local"] = "l" + code;
    item["type"] = "out.digital";
    item["val"] = value;
    if (mqtt_prefix.length()) item["mqtt"] = mqtt_prefix + "/" + code.substring(url.length() + 1);
  };
  auto add_output_analog = [&](const String& code, float value, const char* unit,
                               float min_value, float max_value, float step) {
    JsonObject item = values.createNestedObject();
    item["code"] = code;
    item["local"] = "l" + code;
    item["type"] = "out.analog";
    item["val"] = value;
    item["unit"] = unit;
    item["min"] = min_value;
    item["max"] = max_value;
    item["step"] = step;
    if (mqtt_prefix.length()) item["mqtt"] = mqtt_prefix + "/" + code.substring(url.length() + 1);
  };
  auto add_analog = [&](const String& code, float value, const char* unit) {
    JsonObject item = values.createNestedObject();
    item["code"] = code;
    item["local"] = "l" + code;
    item["type"] = "in.analog";
    item["val"] = value;
    item["unit"] = unit;
    if (mqtt_prefix.length()) item["mqtt"] = mqtt_prefix + "/" + code.substring(url.length() + 1);
  };
  uint32_t now_s = millis() / 1000UL;
  if (aggregates) {
    add_int(url + ".online", networkManager_connected ? 1 : 0);
    add_int(url + ".uptime", now_s);
    add_int(url + ".last_reset", (int)esp_reset_reason());
    add_int(url + ".config_ok", config_ok ? 1 : 0);
    add_text(url + ".status", agg_status);
    add_text(url + ".error", agg_error_text);
    add_text(url + ".error_code", agg_error_code);
    add_int(url + ".error_level", agg_error_level);
    add_analog(url + ".heat_load", agg_heat_load, "load");
    add_text(url + ".heating_control", heatingControl());
    add_text(url + ".maintenance_status", maintenanceStatus());
    add_analog(url + ".maintenance_setpoint", maintenance_setpoint_c >= 0.0f ? maintenance_setpoint_c : NAN, "°C");
    add_analog(url + ".maintenance_temperature", maintenance_average_c >= 0.0f ? maintenance_average_c : NAN, "°C");
    if (cfg.with_master) {
      add_analog(url + ".boiler_temperature", agg_boiler_temp_dc == INT16_MIN ? 0.0f : (float)agg_boiler_temp_dc / 10.0f, "°C");
    }
    add_int(url + ".demand_percent", agg_demand_percent);
    add_int(url + ".open_valves", agg_open_valves, agg_valid && config_ok, false);
    add_int(url + ".fault_zones", agg_fault_zones, agg_valid && config_ok, false);
    add_int(url + ".ok", config_ok ? 1 : 0, true, false);
    add_int(url + ".active_zones", agg_active_zones, agg_valid && config_ok, false);
    add_int(url + ".boiler_enable", agg_boiler_enable, agg_valid && config_ok, false);
    add_int(url + ".turbo", agg_turbo_req, agg_valid && config_ok, false);
    const uint32_t feedback_now_ms = millis();
    add_text(url + ".boiler_feedback_status", boilerFeedbackState(feedback_now_ms), false);
    add_int(url + ".boiler_feedback_seen", boiler_feedback_seen ? 1 : 0, true, false);
    add_int(url + ".boiler_feedback_age_s", (feedback_now_ms - boiler_feedback_ms) / 1000UL,
            boiler_feedback_seen, false);
    add_text(url + ".quality", qualityName(agg_quality));
    add_analog(url + ".max_floor_t", agg_max_floor_dc == INT16_MIN ? 0.0f : (float)agg_max_floor_dc / 10.0f, "°C");
    add_analog(url + ".max_air_err", agg_max_air_err_dc == INT16_MIN ? 0.0f : (float)agg_max_air_err_dc / 10.0f, "°C");

    add_text(url + ".pump_state", pump_cmd ? (pump_postrun_until_s ? "postrun" : "run") : (pump_demand_since_s ? "startup_delay" : "off"));
    add_int(url + ".pump_cmd", pump_cmd ? 1 : 0);
    add_int(url + ".pump_left_s", pump_postrun_until_s > now_s ? pump_postrun_until_s - now_s : 0);
    add_digital(url + ".summer_mode", cfg.summer_mode ? 1 : 0);
  }

  for (uint8_t i = firstZone; i < endZone; i++) {
    const FloorHeatingZone& z = cfg.zones[i];
    const FloorHeatingZoneRuntime& r = rt[i];
    const String base = url + ".z" + String(i) + ".";
    add_int(base + "zone_index", i);
    add_analog(base + "floor_temperature", sensorUsable(r.floor) ? r.floor.value : 0.0f, "°C");
    const bool air_available = z.air_sensor_count && sensorUsable(r.air);
    JsonObject air = values.createNestedObject();
    air["code"] = base + "air_temperature";
    air["local"] = "l" + base + "air_temperature";
    air["type"] = "in.analog";
    air["unit"] = "°C";
    if (mqtt_prefix.length()) air["mqtt"] = mqtt_prefix + "/" + base.substring(url.length() + 1) + "air_temperature";
    air["val"] = nullptr;
    air["age_s"] = nullptr;
    if (air_available) {
      air["val"] = r.air.value;
      air["age_s"] = (millis() - r.air.last_ms) / 1000UL;
    }
    if (z.air_sensor_count == 1)
      air["source"] = z.air_addrs[0][0] == 'l' ? z.air_addrs[0].text().substring(1) : z.air_addrs[0].text();
    add_output_analog(base + "setpoint_c", z.setpoint_c, "°C", 5.0f, 45.0f, 0.1f);
    add_analog(base + "floor_target", r.floor_target_c > 0.0f ? r.floor_target_c : 0.0f, "°C");
    add_digital(base + "enabled", z.enabled ? 1 : 0);
    JsonObject command = values.createNestedObject();
    command["code"] = base + "control_mode";
    command["local"] = "l" + base + "control_mode";
    command["type"] = "out.text";
    command["val"] = nullptr;
    JsonObject mode = values.createNestedObject();
    mode["code"] = base + "control_mode_state";
    mode["local"] = "l" + base + "control_mode_state";
    mode["type"] = "in.text";
    const char* mode_state = controlModeState(z, r, now_s);
    if (mode_state) mode["val"] = mode_state;
    else mode["val"] = nullptr;
    JsonObject reset = values.createNestedObject();
    reset["code"] = base + "reset_fault_command";
    reset["local"] = "l" + base + "reset_fault_command";
    reset["type"] = "out.text";
    reset["val"] = nullptr;
    JsonObject receipt = values.createNestedObject();
    receipt["code"] = base + "reset_fault_receipt";
    receipt["local"] = "l" + base + "reset_fault_receipt";
    receipt["type"] = "in.text";
    if (reset_token_seen[i]) receipt["val"] = resetReceipt(i);
    else receipt["val"] = nullptr;
    if (!aggregates) {
      add_text(base + "quality_air", qualityName(r.air.quality));
      add_text(base + "quality_floor", qualityName(r.floor.quality));
    }
    add_text(base + "valve_state", valveState(r));
    const int32_t motion_s = valveMotionSeconds(r);
    add_int(base + "valve_motion_remaining_s", motion_s, motion_s >= 0);
    add_text(base + "sensor_quality", qualityName(max(r.air.quality, r.floor.quality)));
    add_text(base + "q_air", qualityName(r.air.quality));
    add_text(base + "q_floor", qualityName(r.floor.quality));
    add_text(base + "air", sensorUsable(r.air) ? String(r.air.value, 1) : "-");
    add_text(base + "floor", sensorUsable(r.floor) ? String(r.floor.value, 1) : "-");
    if (z.air_sensor_count > 1) {
      for (uint8_t k = 0; k < z.air_sensor_count; k++) {
        add_analog(base + "air_raw." + String(k), sensorUsable(r.air_raw[k]) ? r.air_raw[k].value : 0.0f, "°C");
      }
    }
    if (z.floor_sensor_count > 1) {
      for (uint8_t k = 0; k < z.floor_sensor_count; k++) {
        add_analog(base + "floor_raw." + String(k), sensorUsable(r.floor_raw[k]) ? r.floor_raw[k].value : 0.0f, "°C");
      }
    }
  }
}

void FloorHeatingModel::haDiscovery(bool remove) {
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  if (cfg.ha_mqtt_prefix.length() == 0)
    return;
  String devId = url;
  devId.replace("-", "_");
  const char* keys[] = { "demand_percent", "max_floor_t", "max_air_err", "quality",
                         "error_level", "error_code", "error", "heating_control", "maintenance_status" };
  const char* units[] = { "%", "°C", "°C", "", "", "", "", "", "" };
  const char* icons[] = { "mdi:gauge", "mdi:thermometer-high", "mdi:thermometer",
                          "mdi:check-decagram", "mdi:alert-circle", "mdi:alert-circle",
                          "mdi:message-alert", "mdi:thermostat", "mdi:radiator" };
  haDiscoveryRemove("sensor", devId + "_open_valves");
  haDiscoveryRemove("sensor", devId + "_active_zones");
  haDiscoveryRemove("sensor", devId + "_fault_zones");
  haDiscoveryRemove("binary_sensor", devId + "_turbo_req");
  for (uint8_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
    String oid = devId + "_" + keys[i];
    if (remove) {
      haDiscoveryRemove("sensor", oid);
      continue;
    }
    DynamicJsonDocument p(512);
    p["name"] = String(cfg.floor_name.length() ? cfg.floor_name : name) + " " + keys[i];
    p["state_topic"] = cfg.ha_mqtt_prefix + "/" + keys[i];
    if (units[i][0]) {
      p["unit_of_measurement"] = units[i];
      if (i == 1 || i == 2) p["device_class"] = "temperature";
    }
    if (icons[i][0]) p["icon"] = icons[i];
    haDiscoveryPublish("sensor", oid, p, devId, name);
  }
  String problem_oid = devId + "_problem";
  if (remove) {
    haDiscoveryRemove("binary_sensor", problem_oid);
  } else {
    DynamicJsonDocument p(640);
    p["name"] = String(cfg.floor_name.length() ? cfg.floor_name : name) + " problem";
    p["state_topic"] = cfg.ha_mqtt_prefix + "/error_level";
    p["payload_on"] = "2";
    p["payload_off"] = "0";
    p["device_class"] = "problem";
    p["icon"] = "mdi:alert-circle";
    haDiscoveryPublish("binary_sensor", problem_oid, p, devId, name);
  }
  for (uint8_t i = 0; i < cfg.zone_count; i++) {
    const String zid = devId + "_z" + String(i);
    const String base = cfg.ha_mqtt_prefix + "/zone/" + String(i) + "/";
    const String zone_name = cfg.zones[i].name.length()
                               ? cfg.zones[i].name
                               : (String("Zone ") + String(i + 1));
    const char* sensors[] = { "air_temperature", "floor_temperature", "setpoint", "floor_target", "valve_state", "quality" };
    const char* names[] = { "air temperature", "floor temperature", "setpoint", "floor target", "valve state", "quality" };
    const char* units[] = { "°C", "°C", "°C", "°C", "", "" };
    for (uint8_t s = 0; s < sizeof(sensors) / sizeof(sensors[0]); s++) {
      String oid = zid + "_" + sensors[s];
      if (remove) {
        haDiscoveryRemove("sensor", oid);
        continue;
      }
      DynamicJsonDocument p(640);
      p["name"] = zone_name + " " + names[s];
      p["state_topic"] = s == 4 ? cfg.ha_mqtt_prefix + "/z" + String(i) + ".valve_state"
                                 : base + sensors[s];
      if (units[s][0]) p["unit_of_measurement"] = units[s];
      p["icon"] = s == 4 ? "mdi:valve" : "mdi:thermometer";
      haDiscoveryPublish("sensor", oid, p, devId, name);
    }
    haDiscoveryRemove("binary_sensor", zid + "_valve");
    haDiscoveryRemove("binary_sensor", zid + "_problem");
    haDiscoveryRemove("sensor", zid + "_state");
    haDiscoveryRemove("sensor", zid + "_error");
    haDiscoveryRemove("select", zid + "_mode");
    if (remove) {
      haDiscoveryRemove("number", zid + "_setpoint_control");
      haDiscoveryRemove("switch", zid + "_enabled");
      continue;
    }
    DynamicJsonDocument setpoint(768);
    setpoint["name"] = zone_name + " setpoint control";
    setpoint["state_topic"] = base + "setpoint";
    setpoint["command_topic"] = base + "setpoint_command";
    setpoint["min"] = 5;
    setpoint["max"] = 45;
    setpoint["step"] = 0.5;
    setpoint["unit_of_measurement"] = "°C";
    setpoint["mode"] = "box";
    setpoint["icon"] = "mdi:target";
    haDiscoveryPublish("number", zid + "_setpoint_control", setpoint, devId, name);
    DynamicJsonDocument enable_sw(768);
    enable_sw["name"] = zone_name + " enabled";
    enable_sw["state_topic"] = base + "enabled";
    enable_sw["command_topic"] = base + "enable_command";
    enable_sw["payload_on"] = "1";
    enable_sw["payload_off"] = "0";
    enable_sw["icon"] = "mdi:radiator";
    haDiscoveryPublish("switch", zid + "_enabled", enable_sw, devId, name);

    for (uint8_t k = 0; k < cfg.zones[i].air_sensor_count; k++) {
      DynamicJsonDocument raw(640);
      raw["name"] = zone_name + " air sensor " + String(k + 1);
      raw["state_topic"] = base + "air_raw/" + String(k);
      raw["unit_of_measurement"] = "°C";
      raw["device_class"] = "temperature";
      raw["icon"] = "mdi:thermometer";
      haDiscoveryPublish("sensor", zid + "_air_raw" + String(k) + "_temperature", raw, devId, name);
    }
    for (uint8_t k = 0; k < cfg.zones[i].floor_sensor_count; k++) {
      DynamicJsonDocument raw(640);
      raw["name"] = zone_name + " floor sensor " + String(k + 1);
      raw["state_topic"] = base + "floor_raw/" + String(k);
      raw["unit_of_measurement"] = "°C";
      raw["device_class"] = "temperature";
      raw["icon"] = "mdi:thermometer";
      haDiscoveryPublish("sensor", zid + "_floor_raw" + String(k) + "_temperature", raw, devId, name);
    }
  }
#endif
}

void FLOOR_HEATING_Model_init() {
  addModel(new FloorHeatingModel());
}
