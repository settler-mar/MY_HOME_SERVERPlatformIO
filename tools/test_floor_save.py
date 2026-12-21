#!/usr/bin/env python3
"""Exercise the production deferred-save scheduler with a clock and failing disk."""
from pathlib import Path
import subprocess
import tempfile
ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / 'src/module/floor_heating.h').read_text()
def function(signature):
    start = src.index(signature)
    opening = src.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (src[end] == '{') - (src[end] == '}')
        end += 1
    return src[start:end]
code = r'''
#include <cassert>
#include <cstdint>
uint32_t clock_ms = 0;
uint32_t millis() { return clock_ms; }
void to_debug(int, const char*) {}
struct FloorHeatingModel {
 bool save_config_pending=false, save_state_pending=false, save_error=false;
 bool recoveredConfig=false, recoveredState=false;
 uint32_t save_since_ms=0, save_revision=0;
 bool config_ok=true, state_ok=true, mutate_during_save=false;
 int config_writes=0, state_writes=0, value=0, disk=-1;
 void requestSave(bool config_changed=false);
 void flushPendingSave();
 void loop();
 bool save() { ++config_writes; return config_ok; }
 bool saveState() {
  ++state_writes;
  if (state_ok) disk=value;
  if (mutate_during_save) { mutate_during_save=false; value=42; requestSave(); }
  return state_ok;
 }
};
'''
for signature in ('void FloorHeatingModel::requestSave(', 'void FloorHeatingModel::flushPendingSave(', 'void FloorHeatingModel::loop()'):
    code += function(signature) + '\n'
code += r'''
int main() {
 FloorHeatingModel m;
 m.loop(); assert(m.state_writes==0);
 m.requestSave(); m.value=1;
 clock_ms=9000; m.requestSave(); m.value=2;
 clock_ms=9999; m.loop(); assert(m.state_writes==0);
 clock_ms=10000; m.loop();
 assert(m.state_writes==1 && m.disk==2 && m.config_writes==0 && !m.save_state_pending);
 m.loop(); assert(m.state_writes==1);
 // A failed config write must not suppress the state write.
 m.config_ok=false; m.requestSave(true); m.value=3;
 clock_ms=20000; m.loop();
 assert(m.config_writes==1 && m.state_writes==2 && m.disk==3);
 assert(m.save_config_pending && !m.save_state_pending && m.save_error);
 assert(m.recoveredState && !m.recoveredConfig);
 clock_ms=29999; m.loop(); assert(m.config_writes==1);
 m.config_ok=true; clock_ms=30000; m.loop();
 assert(m.config_writes==2 && m.state_writes==2 && !m.save_error && !m.save_config_pending);
 // Failed state writes retain dirty state and retry the latest value.
 m.state_ok=false; m.requestSave(); clock_ms=40000; m.loop();
 assert(m.save_state_pending && m.save_error);
 m.value=4; m.requestSave(); m.state_ok=true;
 clock_ms=50000; m.loop(); assert(m.disk==4 && !m.save_state_pending && !m.save_error);
 // A command arriving while writing must not be dropped by clearing dirty flags.
 m.requestSave(); m.mutate_during_save=true;
 clock_ms=60000; m.loop(); assert(m.save_state_pending && m.disk==4);
 clock_ms=70000; m.loop(); assert(m.disk==42 && !m.save_state_pending);
 // Unsigned elapsed time continues to work across millis() rollover.
 clock_ms=UINT32_MAX-4999; m.requestSave();
 int count=m.state_writes;
 clock_ms=4999; m.loop(); assert(m.state_writes==count);
 clock_ms=5000; m.loop(); assert(m.state_writes==count+1);
 m.requestSave(true); m.state_ok=false; clock_ms+=10000; m.loop();
 assert(m.recoveredConfig && m.save_state_pending && !m.save_config_pending);
}
'''
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'test.cpp';path.write_text(code)
    exe=Path(d)/'test'
    subprocess.run(['g++','-std=c++11',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
http = function('bool FloorHeatingModel::config_http(')
assert 'save() && saveState()' not in http
assert 'saveState();' not in function('void FloorHeatingModel::dataIn(')
assert 'String(FLOOR_HEATING_STATE_PATH) + ".bak"' in function('bool FloorHeatingModel::loadState(')
print('PASS: fixed 10s window, batching, independent writes, retries, concurrent change, rollover, backup path')
