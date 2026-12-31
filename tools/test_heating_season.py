#!/usr/bin/env python3
"""Host regression checks for season commands and physical valve outputs."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

def function(text, signature):
    start = text.index(signature)
    body = text.index('{', start)
    depth = 1
    end = body + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]

floor = (ROOT / 'src/module/floor_heating.h').read_text()
boiler = (ROOT / 'src/module/boiler_ctrl.h').read_text()
valve = function(floor, 'void FloorHeatingModel::driveValve(')
# Isolate the season branch before the unrelated source-demand parser.
command = boiler.split('void FloorBoilerManagerModel::dataIn(const String &addr, const String &val) {', 1)[1]
command = command.split('  if (!config_ok || !cfg.enabled)', 1)[0]
floor_command = floor.split('void FloorHeatingModel::dataIn(const String &addr, const String &v) {', 1)[1]
floor_command = floor_command.split('  if (local_addr.startsWith("floor_heating.z"))', 1)[0]
floor_command = floor_command.replace('local_addr.remove(0, 1)', 'local_addr.erase(0, 1)')
code = r'''
#include <algorithm>
#include <cassert>
#include <cstring>
#include <string>
#include <cstdint>
#include <vector>
using String = std::string;
using std::min;
constexpr int FH_VALVE_NO = 1;
uint32_t now = 1000;
uint32_t millis() { return now; }
std::vector<int> physical;
void pub_value_t(String address, int value) {
  if (address == "relay") physical.push_back(value);
}
void pub_value_t(String, const char*) {}
enum { FH_Q_UNKNOWN, FH_Q_FAULT, FH_ZS_DISABLED, FH_ZS_FAULT, FH_BLK_NO_VALVE,
       FH_BLK_FLOOR_EMERGENCY, FH_BLK_AIR_LOST, FH_BLK_FLOOR_LOST };
struct FloorHeatingSensorRuntime { float value; bool usable; int quality; };
struct FloorHeatingZone {
  bool enabled = false;
  uint8_t air_sensor_count = 0, floor_sensor_count = 0;
  float setpoint_c = 22, hyst_on_c = .5f, hyst_off_c = .5f;
  String valve_addr = "relay";
  int valve_type = 0;
  uint16_t valve_actuator_open_s = 300, valve_min_close_s = 0;
};
struct FloorHeatingZoneRuntime {
  FloorHeatingSensorRuntime air{}, floor{};
  int state = 0, block = 0;
  bool maintenance_valve = false, exercise_active = false, maintenance_reached = false;
  bool valve_cmd = false, last_pub_valid = false, last_pub_phys = false;
  uint32_t last_valve_pub_s = 0;
  uint32_t valve_motion_since_ms = 0, valve_motion_total_ms = 0, valve_motion_left_ms = 0;
  bool valve_motion_open = false, valve_motion_known = false, valve_motion_started = false;
};
struct FloorHeatingModel {
  struct {
    bool summer_mode = false, with_master = true, maintenance_mode = false;
    uint8_t zone_count = 3;
    uint16_t maintenance_delay_s = 10, boiler_feedback_stale_s = 30;
    String master_result_addr;
    FloorHeatingZone zones[3];
  } cfg;
  FloorHeatingZoneRuntime rt[3];
  float maintenance_average_c = -1, maintenance_setpoint_c = -1;
  bool maintenance_heat = false, maintenance_command = false;
  uint32_t maintenance_command_ms = 0, maintenance_handover_until_s = 0, master_result_ms = 0;
  int master_result = 0;
  bool masterResultFresh(uint32_t) const;
  uint32_t maintenance_since_s = 0;
  bool sensorUsable(const FloorHeatingSensorRuntime& s) const { return s.usable; }
  void updateMaintenance(uint32_t now_s, bool heat_allowed);
  const char* maintenanceStatus() const;
  String url = "floor_heating";
  bool config_ok = true, agg_valid = true;
  int saves = 0;
  void requestSave() { ++saves; }
  void dataIn(const String &addr, const String &v);
  void driveValve(const FloorHeatingZone&, FloorHeatingZoneRuntime&);
  const char* valveState(const FloorHeatingZoneRuntime&) const;
  int32_t valveMotionSeconds(const FloorHeatingZoneRuntime&) const;
};
struct FloorBoilerManagerModel {
  struct { bool summer_mode = false; } cfg;
  bool config_ok = true, persist_ok = true;
  bool normal_request[2] = {};
  uint32_t normal_request_ms[2] = {};
  int saves = 0, applies = 0, loops = 0;
  bool saveState() { ++saves; return persist_ok; }
  void applyConfig() { ++applies; }
  void loopSecond() { ++loops; }
  void dataIn(const String &addr, const String &val);
};
'''
code += '\nvoid FloorHeatingModel::dataIn(const String &addr, const String &v) {' + floor_command + '}\n'
code += valve + '\nvoid FloorBoilerManagerModel::dataIn(const String &addr, const String &val) {' + command + '}\n'
code += function(floor, 'const char* FloorHeatingModel::valveState(') + '\n'
code += function(floor, 'int32_t FloorHeatingModel::valveMotionSeconds(') + '\n'
code += function(floor, 'void FloorHeatingModel::updateMaintenance(') + '\n'
code += function(floor, 'bool FloorHeatingModel::masterResultFresh(') + '\n'
code += function(floor, 'const char* FloorHeatingModel::maintenanceStatus(') + '\n'
code += r'''
int main() {
  FloorHeatingModel maintenance;
  // Check the aggregate and command separately. A master must confirm maintenance.
  maintenance.cfg.maintenance_mode = true;
  maintenance.updateMaintenance(1, true);
  assert(!maintenance.maintenance_heat && maintenance.maintenance_setpoint_c == -1);
  auto& air_zone = maintenance.cfg.zones[0];
  air_zone.enabled = true;
  air_zone.air_sensor_count = 1;
  auto& floor_zone = maintenance.cfg.zones[1];
  floor_zone.enabled = true;
  floor_zone.floor_sensor_count = 1;
  floor_zone.setpoint_c = 27;
  maintenance.cfg.zones[2].air_sensor_count = 1;
  maintenance.cfg.zones[2].setpoint_c = 35;
  maintenance.rt[2].air = {14, true, 0};
  maintenance.updateMaintenance(2, true);
  assert(maintenance.maintenance_average_c == -1 && !maintenance.maintenance_since_s);
  maintenance.rt[1].floor = {26, true, 0};
  maintenance.updateMaintenance(3, true);
  assert(maintenance.maintenance_setpoint_c == 27 && maintenance.maintenance_average_c == 26);
  maintenance.cfg.summer_mode = true;
  maintenance.updateMaintenance(13, true);
  assert(!maintenance.maintenance_since_s && !maintenance.maintenance_heat);
  assert(String(maintenance.maintenanceStatus()) == "idle");
  maintenance.cfg.summer_mode = false;
  maintenance.rt[0].air = {21, true, 0};
  maintenance.updateMaintenance(14, false);
  assert(!maintenance.maintenance_since_s && !maintenance.maintenance_heat);
  assert(String(maintenance.maintenanceStatus()) == "idle");
  maintenance.updateMaintenance(15, true);
  assert(maintenance.maintenance_setpoint_c == 24.5f && maintenance.maintenance_average_c == 23.5f);
  assert(maintenance.maintenance_since_s == 15);
  assert(String(maintenance.maintenanceStatus()) == "idle");
  maintenance.updateMaintenance(24, true);
  assert(!maintenance.maintenance_heat);
  maintenance.updateMaintenance(25, true);
  assert(maintenance.maintenance_heat && String(maintenance.maintenanceStatus()) == "idle");
  maintenance.dataIn("lboiler_ctrl.maintenance_mode", "1");
  assert(String(maintenance.maintenanceStatus()) == "requested");
  maintenance.rt[0].air = {22.5f, true, 0};
  maintenance.updateMaintenance(26, true);
  assert(maintenance.maintenance_setpoint_c == 27 && maintenance.maintenance_heat);
  maintenance.rt[1].floor = {27.5f, true, 0};
  maintenance.updateMaintenance(27, true);
  assert(!maintenance.maintenance_heat && String(maintenance.maintenanceStatus()) == "idle");
  FloorHeatingModel local, remote;
  for (const char* season : {"1", "0", "1", "0"}) {
    local.dataIn("floor_heating.summer_command", season);
    remote.dataIn("lfloor_heating.summer_command", season);
    assert(local.cfg.summer_mode == (String(season) == "1"));
    assert(remote.cfg.summer_mode == local.cfg.summer_mode);
    assert(!local.agg_valid && !remote.agg_valid);
  }
  assert(local.saves == 4 && remote.saves == 4);
  remote.dataIn("lfloor_heating.summer_command", "0");
  assert(remote.saves == 4);
  remote.cfg.with_master = false;
  remote.dataIn("lfloor_heating.summer_command", "1");
  assert(!remote.cfg.summer_mode && remote.saves == 4);
  remote.dataIn("lfloor_heating.summer_mode", "1");
  assert(remote.cfg.summer_mode && remote.saves == 5);
  FloorHeatingModel floor;
  FloorHeatingZone zone;
  for (int type : {0, FH_VALVE_NO}) {
    zone.valve_type = type;
    for (bool demand : {false, true}) {
      FloorHeatingZoneRuntime rt;
      rt.valve_cmd = demand;
      floor.cfg.summer_mode = false;
      floor.driveValve(zone, rt);
      assert(physical.back() == ((type == FH_VALVE_NO ? !demand : demand) ? 255 : 0));
      floor.cfg.summer_mode = true;
      floor.driveValve(zone, rt);
      assert(physical.back() == 0);
      auto count = physical.size();
      floor.driveValve(zone, rt);
      assert(physical.size() == count);
      now += 61000;
      floor.driveValve(zone, rt);
      assert(physical.size() == count + 1 && physical.back() == 0);
    }
  }
  floor.cfg.summer_mode = false;
  zone.valve_type = 0;
  FloorHeatingZoneRuntime motion;
  now = UINT32_MAX - 999;
  auto check = [&](bool open, const char* state, int seconds) {
    motion.valve_cmd = open;
    floor.driveValve(zone, motion);
    assert(String(floor.valveState(motion)) == state);
    assert(floor.valveMotionSeconds(motion) == seconds);
  };
  assert(String(floor.valveState(motion)) == "unavailable");
  assert(floor.valveMotionSeconds(motion) == -1);
  check(false, "closing", 300);
  now += 120000;
  motion.last_pub_valid = false; // Applying settings republishes the same command.
  check(false, "closing", 180);
  now += 179999;
  check(false, "closing", 1);
  now += 1;
  check(false, "closed", 0);
  check(true, "opening", 300);
  now += 120000;
  check(true, "opening", 180);
  check(false, "closing", 120);
  now += 20000;
  check(false, "closing", 100);
  check(true, "opening", 200);
  now += 200000;
  check(true, "open", 0);
  check(false, "closing", 300);
  now += 300000;
  check(false, "closed", 0);

  motion = FloorHeatingZoneRuntime{};
  zone.valve_type = FH_VALVE_NO;
  check(false, "closing", 300);
  now += 120000;
  check(false, "closing", 180);
  floor.cfg.summer_mode = true;
  check(false, "opening", 300);
  now += 300000;
  check(false, "open", 0);

  FloorBoilerManagerModel boiler;
  boiler.dataIn("boiler_ctrl.summer_mode", "1");
  assert(boiler.cfg.summer_mode && boiler.saves == 1 && boiler.applies == 1 && boiler.loops == 1);
  boiler.dataIn("lboiler_ctrl.summer_mode", "1");
  assert(boiler.saves == 1); // Repeated status must not write flash.
  for (const char* invalid : {"", "255", "summer", "-1", "1junk"})
    boiler.dataIn("boiler_ctrl.summer_mode", invalid);
  assert(boiler.cfg.summer_mode && boiler.saves == 1);
  boiler.persist_ok = false;
  boiler.dataIn("boiler_ctrl.summer_mode", "0");
  assert(boiler.cfg.summer_mode && boiler.applies == 1);
  boiler.persist_ok = true;
  boiler.dataIn("boiler_ctrl.summer_mode", "0");
  assert(!boiler.cfg.summer_mode && boiler.applies == 2);
  boiler.config_ok = false;
  boiler.dataIn("boiler_ctrl.summer_mode", "1");
  assert(!boiler.cfg.summer_mode);
}
'''
with tempfile.TemporaryDirectory(prefix='season-test-') as directory:
    source = Path(directory) / 'test.cpp'
    binary = Path(directory) / 'test'
    source.write_text(code)
    subprocess.run(['g++', '-std=c++11', '-Wall', '-Wextra', '-Werror', str(source), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('PASS: NO/NC, demand override, heartbeat, season commands, persistence failure, invalid input, motion countdown and reversals across clock rollover, calculated maintenance, delay, summer, disabled zones and missing sensors')
