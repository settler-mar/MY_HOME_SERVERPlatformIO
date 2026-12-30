#!/usr/bin/env python3
"""Execute the production zone-request calculation with host fixtures."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / 'src/module/floor_heating.h').read_text()
start = src.index('    const bool valve_ready = r.valve_cmd');
end = src.index('    const bool critical =', start)
block = src[start:end]
code = r'''
#include <cassert>
#include <algorithm>
#include <cmath>
float constrain(float x, float a, float b) { return std::min(b, std::max(a, x)); }
struct Sensor { float value = 20; bool valid = true; };
bool sensorUsable(const Sensor& s) { return s.valid; }
struct Zone { float load_coefficient = 1, setpoint_c = 22, supply_error_span_c = 2; int air_sensor_count = 1; };
enum { FH_ZS_IDLE, FH_ZS_WAIT_OPEN };
struct Runtime { int state = FH_ZS_IDLE; bool valve_cmd = true, exercise_active = false, valve_motion_known = true; unsigned valve_motion_left_ms = 0; Sensor air, floor; float floor_target_c = 26; };
struct Config { bool summer_mode = false; };
void add(Zone z, Runtime r, Config cfg, int& active_zones, float& heat_load, float& heat_fraction) {
  int open_valves = 0;
'''
code += block + '\n}\n'
code += r'''
int main() {
  Zone z; Runtime r; Config cfg;
  int n = 0; float load = 0, fraction = 0;
  r.valve_cmd = false; add(z,r,cfg,n,load,fraction);
  assert(n == 0 && load == 0 && fraction == 0);
  r.valve_cmd = true; r.state = FH_ZS_WAIT_OPEN; add(z,r,cfg,n,load,fraction);
  assert(n == 0 && load == 0);
  r.state = FH_ZS_IDLE; z.load_coefficient = 0.8; r.air.value = 21;
  add(z,r,cfg,n,load,fraction);
  assert(n == 1 && std::abs(load-0.8f)<0.001 && fraction == 0.5);
  z.load_coefficient = 1.2; r.air.value = 18;
  add(z,r,cfg,n,load,fraction);
  assert(n == 2 && std::abs(load-2.0f)<0.001 && fraction == 1);
  r.exercise_active = true; add(z,r,cfg,n,load,fraction);
  assert(n == 2 && std::abs(load-2.0f)<0.001);
  r.exercise_active = false; cfg.summer_mode = true; add(z,r,cfg,n,load,fraction);
  assert(n == 2 && std::abs(load-2.0f)<0.001);
  cfg.summer_mode = false; z.air_sensor_count = 0; r.floor.value = 21;
  fraction = 0; add(z,r,cfg,n,load,fraction); assert(fraction == 0.5);
  r.floor.valid = false; fraction = 0;
  add(z,r,cfg,n,load,fraction); assert(fraction == 0);
}
'''
with tempfile.TemporaryDirectory() as d:
    path = Path(d) / 'test.cpp'
    path.write_text(code)
    exe = Path(d) / 'test'
    subprocess.run(['g++', '-std=c++11', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('PASS: closed valves, weighted sum, temperature deficit, exercise, summer, floor-only, missing sensors')

boiler = (ROOT / 'src/module/boiler_ctrl.h').read_text()
compute = boiler.split('void FloorBoilerManagerModel::compute(uint32_t now_s) {', 1)[1]
loop = compute[compute.index('  for (uint8_t i = 0;'):compute.index('  switch (turbo_state)')]
master = r'''
#include <cassert>
#include <cstdint>
#include <algorithm>
#include <string>
using std::max;
struct String : std::string {
 using std::string::string;
 String(float, int) {}
 String(int value) : std::string(std::to_string(value)) {}
 String(uint32_t value) : std::string(std::to_string(value)) {}
};
struct { std::string my_ip; } config;
void to_debug(int, const char*, std::string) {}
void pub_value_t(const char*, String) {}
struct Address { int length() const { return 1; } std::string text() const { return "lenable"; } };
struct Source { Address load_addr, supply_addr, relative_addr, enable_addr; std::string name; uint16_t stale_s = 120; };
struct Runtime {
 bool active = true, has_load = true, has_supply = true, has_relative = true;
 uint32_t load_ms = 1000, supply_ms = 1000, relative_ms = 1000;
 float load = 1, supply = 35, relative = 100;
};
struct Config { int source_count = 2; float load_capacity = 10; Source sources[2]; } cfg;
Runtime rt[2];
float target_heat_load = 0;
uint32_t hold_until_s = 0, now_s = 2;
bool sourceActive(int i, uint32_t) { return rt[i].active; }
bool sourceDegraded(int, uint32_t) { return false; }
bool sourceTurbo(int, uint32_t) { return false; }
bool fresh(uint32_t stamp, uint32_t now, uint16_t seconds) { return now-stamp <= seconds*1000U; }
bool sourceValueFresh(Address, uint32_t stamp, uint32_t now, uint16_t seconds) { return fresh(stamp,now,seconds); }
float run() {
 uint32_t now_ms = 2000;
 bool demand = false, degraded = false, want_turbo = false;
 float heat_load = 0, relative = 0, supply = 0;
'''
master += loop + '\nreturn relative;\n}\n'
master += r'''
int main() {
 assert(run() == 20);
 rt[1].load = 4; assert(run() == 50);
 rt[1].active = false; assert(run() == 10);
 rt[1].active = true; rt[1].load_ms = 2000U-121000U; assert(run() == 10);
 rt[0].active = false; assert(run() == 0);
}
'''
with tempfile.TemporaryDirectory() as d:
    path = Path(d) / 'master.cpp'
    path.write_text(master)
    exe = Path(d) / 'master'
    subprocess.run(['g++', '-std=c++11', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('PASS: master sums load, ignores legacy percentage for new sources, excludes inactive/stale load')

# Value serialization must use cached aggregates. Resolving the same local
# address here re-enters val() through BaseModule::getLocalVal().
for filename, signature, cache in (
    ('floor_heating.h', 'void FloorHeatingModel::writeValues(', 'agg_heat_load'),
    ('boiler_ctrl.h', 'void FloorBoilerManagerModel::val(', 'target_heat_load'),
):
    text = (ROOT / 'src/module' / filename).read_text()
    body = text.split(signature, 1)[1].split('\n}', 1)[0]
    assert 'getLocalVal(' not in body, filename + ': recursive value lookup'
    assert ', ' + cache + ', "load")' in body
print('PASS: value serialization uses cached heat load without recursive lookup')
