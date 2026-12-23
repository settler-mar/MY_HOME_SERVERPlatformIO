"""Exercise the actual ESP32 supervisor and task startup with host mocks."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

main = (Path(__file__).resolve().parents[1] / 'src/main.cpp').read_text()


def section(start, end):
    offset = main.index(start)
    return main[offset:main.index(end, offset)]


source = r'''
#include <stdint.h>
#include <cassert>
#include <initializer_list>
#include <cstddef>
#define SYSTEM_SUPERVISOR_TIMEOUT_MS 45000UL
#define SYSTEM_SUPERVISOR
#define ENABLE_BOOT_RECOVERY
#define TWO_CORE
#define wifi_ota
using TaskHandle_t = void*;
using esp_err_t = int;
enum { ESP_OK, ESP_ERR_NOT_FOUND, ESP_ERR_INVALID_STATE, pdPASS, BOOT_TASKS, BOOT_SUPERVISOR };
int fail, stage, resets, marks;
bool watched, ota_update_in_progress, start_s = true;
bool tick;
uint32_t now;
void supervisorMarkMain();
uint32_t millis() {
  const auto t = now;
  if (tick) { tick = false; ++now; supervisorMarkMain(); }
  return t;
}
void delay(int) {}
void bootStageMark(int value) { stage = value; }
void recoverySupervisorReset() { ++marks; }
struct { void restart() { ++resets; } } ESP;
struct { void println(const char*) {} } Serial;
struct String { String(int) {} };
template<class... T> void to_debug(T...) {}
int esp_reset_reason() { return 0; }
struct esp_task_wdt_config_t { int timeout_ms, idle_core_mask; bool trigger_panic; };
int esp_task_wdt_status(void*) { return watched ? ESP_OK : ESP_ERR_NOT_FOUND; }
int esp_task_wdt_reconfigure(esp_task_wdt_config_t*) { return fail == 1 ? -1 : ESP_OK; }
int esp_task_wdt_init(esp_task_wdt_config_t*) { return ESP_OK; }
int esp_task_wdt_add(void *handle) {
  if (fail == 2 && !handle) return -1;
  if (handle && fail == 5 + *(int*)handle) return -1;
  if (!handle) watched = true;
  return ESP_OK;
}
void esp_task_wdt_reset() {}
TaskHandle_t loop_core0_handle, loop_core1_handle;
void loopCore0(void*) {}
void loopCore1(void*) {}
int xTaskCreatePinnedToCore(void(*)(void*), const char*, int, void*, int, TaskHandle_t* h, int core) {
  static int ids[2] = {0, 1};
  if (fail == 3 + core) return 0;
  *h = &ids[core];
  return pdPASS;
}
'''
source += section('#ifndef SYSTEM_SUPERVISOR_TIMEOUT_MS', '\n#else\nvoid supervisorMarkProcessing()')
source += section('static void startupFailed(', '#ifdef TWO_CORE\nstatic bool loopTasksReady;')
source += 'static bool loopTasksReady;\nvoid setup() {\n'
source += section('#ifdef SYSTEM_SUPERVISOR\n  bootStageMark(BOOT_SUPERVISOR)', '  bootStageMark(BOOT_NETWORK)')
source += r'''
  stage = -1;
}
int main() {
  for (fail = 1; fail <= 6; ++fail) {
    watched = false;
    setup();
    assert(!loopTasksReady && stage == (fail <= 2 ? BOOT_SUPERVISOR : BOOT_TASKS));
    assert(marks == fail && resets == fail);
  }
  watched = false;
  fail = marks = resets = 0;
  setup();
  assert(watched && loopTasksReady && stage == -1 && !resets);
  now = 119999;
  supervisorCheck();
  assert(!resets);
  now = 120000;
  supervisorCheck();
  assert(!resets);
  for (uint32_t t : {200000u, 25u}) {
    for (uint32_t age : {44999u, 45000u, 45001u}) {
      for (int core : {0,1}) {
        now = t - age;
        supervisorMarkProcessing();
        supervisorMarkMain();
        now = t;
        if (core) supervisorMarkProcessing(); else supervisorMarkMain();
        resets = marks = 0;
        supervisorCheck();
        assert(resets == (age > 45000) && marks == resets);
      }
    }
  }
  // Simulate a concurrent heartbeat during the time sample.
  now = 300000;
  supervisorMarkProcessing(); supervisorMarkMain();
  resets = 0;
  tick = true;
  supervisorCheck();
  assert(!resets && !tick);
  ota_update_in_progress = true;
  now = 500000;
  resets = 0;
  supervisorCheck();
  assert(!resets);
}
'''
with TemporaryDirectory() as folder:
    exe = Path(folder) / 'supervisor'
    run(['g++', '-std=c++11', '-DESP_IDF_VERSION_MAJOR=5', '-O2', '-x', 'c++', '-', '-o', exe],
        input=source, text=True, check=True)
    run([exe], cwd=folder, check=True)
print('Supervisor concurrent update, rollover, timeouts, OTA, task creation and WDT failure checks passed')
