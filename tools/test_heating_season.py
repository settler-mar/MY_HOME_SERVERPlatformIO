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
valve = valve.replace('String(zone_index)', 'std::to_string(zone_index)')
# Isolate the season branch before the unrelated source-demand parser.
command = boiler.split('void FloorBoilerManagerModel::dataIn(String addr, String val) {', 1)[1]
command = command.split('  if (!config_ok || !cfg.enabled)', 1)[0]
floor_command = floor.split('void FloorHeatingModel::dataIn(String addr, String v) {', 1)[1]
floor_command = floor_command.split('  if (local_addr.startsWith("floor_heating.z"))', 1)[0]
floor_command = floor_command.replace('local_addr.startsWith("l")', 'local_addr.compare(0, 1, "l") == 0')
floor_command = floor_command.replace('local_addr.remove(0, 1)', 'local_addr.erase(0, 1)')
code = r'''
#include <algorithm>
#include <cassert>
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
struct FloorHeatingSensorRuntime { float value; bool usable; };
struct FloorHeatingZone {
  bool enabled = false;
  uint8_t air_sensor_count = 0, floor_sensor_count = 0;
  float setpoint_c = 22, hyst_on_c = .5f, hyst_off_c = .5f;
  String valve_addr = "relay";
  int valve_type = 0;
  uint16_t valve_actuator_open_s = 300;
};
struct FloorHeatingZoneRuntime {
  FloorHeatingSensorRuntime air{}, floor{};
  bool valve_cmd = false, last_pub_valid = false, last_pub_phys = false;
  uint32_t last_valve_pub_s = 0;
  uint32_t valve_motion_since_ms = 0, valve_motion_total_ms = 0, valve_motion_left_ms = 0;
  bool valve_motion_open = false, valve_motion_known = false, valve_motion_started = false;
};
struct FloorHeatingModel {
  struct {
    bool summer_mode = false, with_master = true, maintenance_mode = false;
    uint8_t zone_count = 3;
    uint16_t maintenance_delay_s = 10;
    FloorHeatingZone zones[3];
  } cfg;
  FloorHeatingZoneRuntime rt[3];
  float maintenance_average_c = -1, maintenance_setpoint_c = -1;
  bool maintenance_has_zones = false, maintenance_heat_allowed = false;
  bool maintenance_uses_air = false, maintenance_heat = false;
  uint32_t maintenance_since_s = 0;
  bool sensorUsable(const FloorHeatingSensorRuntime& s) const { return s.usable; }
  void updateMaintenance(uint32_t now_s, bool heat_allowed);
  const char* maintenanceStatus() const;
  String url = "floor_heating";
  bool config_ok = true, agg_valid = true;
  int saves = 0;
  void requestSave() { ++saves; }
  void dataIn(String addr, String v);
  void driveValve(uint8_t, const FloorHeatingZone&, FloorHeatingZoneRuntime&);
  const char* valveState(const FloorHeatingZoneRuntime&) const;
  int32_t valveMotionSeconds(const FloorHeatingZoneRuntime&) const;
};
struct FloorBoilerManagerModel {
  struct { bool summer_mode = false; } cfg;
  bool config_ok = true, persist_ok = true;
  int saves = 0, applies = 0, loops = 0;
  bool saveState() { ++saves; return persist_ok; }
  void applyConfig() { ++applies; }
  void loopSecond() { ++loops; }
  void dataIn(String addr, String val);
};
'''
code += '\nvoid FloorHeatingModel::dataIn(String addr, String v) {' + floor_command + '}\n'
code += valve + '\nvoid FloorBoilerManagerModel::dataIn(String addr, String val) {' + command + '}\n'
code += function(floor, 'const char* FloorHeatingModel::valveState(') + '\n'
code += function(floor, 'int32_t FloorHeatingModel::valveMotionSeconds(') + '\n'
code += function(floor, 'void FloorHeatingModel::updateMaintenance(') + '\n'
code += function(floor, 'const char* FloorHeatingModel::maintenanceStatus(') + '\n'
code += r'''
int main() {
  FloorHeatingModel maintenance;
  maintenance.cfg.maintenance_mode = true;
  maintenance.updateMaintenance(1, true);
  assert(String(maintenance.maintenanceStatus()) == "no_zones");
  auto& air_zone = maintenance.cfg.zones[0];
  air_zone.enabled = true;
  air_zone.air_sensor_count = 1;
  auto& floor_zone = maintenance.cfg.zones[1];
  floor_zone.enabled = true;
  floor_zone.floor_sensor_count = 1;
  floor_zone.setpoint_c = 27;
  maintenance.cfg.zones[2].air_sensor_count = 1;
  maintenance.cfg.zones[2].setpoint_c = 35;
  maintenance.rt[2].air = {14, true};
  maintenance.updateMaintenance(2, true);
  assert(String(maintenance.maintenanceStatus()) == "no_temperature");
  maintenance.rt[1].floor = {26, true};
  maintenance.updateMaintenance(3, true);
  assert(maintenance.maintenance_setpoint_c == 27 && !maintenance.maintenance_uses_air);
  maintenance.cfg.summer_mode = true;
  maintenance.updateMaintenance(13, true);
  assert(String(maintenance.maintenanceStatus()) == "summer" && !maintenance.maintenance_heat);
  maintenance.cfg.summer_mode = false;
  maintenance.rt[0].air = {21, true};
  maintenance.updateMaintenance(14, false);
  assert(String(maintenance.maintenanceStatus()) == "blocked");
  maintenance.updateMaintenance(15, true);
  assert(maintenance.maintenance_setpoint_c == 22 && maintenance.maintenance_uses_air);
  assert(String(maintenance.maintenanceStatus()) == "delay");
  maintenance.updateMaintenance(24, true);
  assert(!maintenance.maintenance_heat);
  maintenance.updateMaintenance(25, true);
  assert(String(maintenance.maintenanceStatus()) == "requested");
  maintenance.rt[0].air = {22.5, true};
  maintenance.updateMaintenance(26, true);
  assert(String(maintenance.maintenanceStatus()) == "idle");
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
      floor.driveValve(0, zone, rt);
      assert(physical.back() == ((type == FH_VALVE_NO ? !demand : demand) ? 255 : 0));
      floor.cfg.summer_mode = true;
      floor.driveValve(0, zone, rt);
      assert(physical.back() == 0);
      auto count = physical.size();
      floor.driveValve(0, zone, rt);
      assert(physical.size() == count);
      now += 61000;
      floor.driveValve(0, zone, rt);
      assert(physical.size() == count + 1 && physical.back() == 0);
    }
  }
  floor.cfg.summer_mode = false;
  zone.valve_type = 0;
  FloorHeatingZoneRuntime motion;
  now = UINT32_MAX - 999;
  auto check = [&](bool open, const char* state, int seconds) {
    motion.valve_cmd = open;
    floor.driveValve(0, zone, motion);
    assert(String(floor.valveState(motion)) == state);
    assert(floor.valveMotionSeconds(motion) == seconds);
  };
  check(false, "unavailable", -1);
  now += 300000;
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
  check(false, "unavailable", -1);
  now += 120000;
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
