// g++ -std=c++11 tools/test_system_metrics.cpp -o /tmp/test_metrics && /tmp/test_metrics
#include <cassert>
#include <initializer_list>
#include <stdint.h>

static uint32_t clock_us;
static uint32_t micros() { return clock_us; }

#ifdef TEST_STATS
static uint32_t clock_ms;
#define ESP32
#define ESP_IDF_VERSION_MAJOR 5
#define ESP_IDF_VERSION_MINOR 5
#define configGENERATE_RUN_TIME_STATS 1
#define INCLUDE_xTaskGetIdleTaskHandle 1
#define CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER 1
#ifndef configNUMBER_OF_CORES
#define configNUMBER_OF_CORES 2
#endif
static uint32_t millis() { return clock_ms; }
static uint32_t ulTaskGetIdleRunTimeCounterForCore(int core) {
  return core ? clock_us : 0;
}
#endif

#include "../src/module/system_metrics.h"

int main() {
  LoopWindow window;
  const uint32_t start = UINT32_MAX - 1000000;
  window.record(start, 300000);
  window.record(start + 500000, 50000);
  window.record(start + 59999999, 250000);
  assert(window.maximum == UINT32_MAX);
  window.record(start + 60000000, 1);
  assert(window.maximum == 300000 && window.average == 200000);
  assert(window.over50 == 2 && window.over250 == 1);
  window.record(start + 60000001, 2);
  assert(window.maximum == 300000);
  window.record(start + 120000000, 3);
  assert(window.maximum == 2 && window.average == 1 && window.over50 == 0);

  SystemCpuSample cpu;
  cpu.update(UINT32_MAX - 999999, UINT32_MAX - 499999, 1000);
  assert(cpu.percent == -1);
  cpu.update(0, 0, 1000);
  assert(cpu.percent == 50);
  cpu.update(1000000, 1000000, 1000);
  assert(cpu.percent == 0);
  cpu.update(2000000, 1000000, 1000);
  assert(cpu.percent == 100);
  cpu.update(3000000, 3000000, 1000);
  assert(cpu.percent == -1);
  cpu.update(3000000, 3000000, 1000);
  assert(cpu.percent == -1);
  cpu.update(63000000, 33000000, 60000);
  assert(cpu.percent == 50);
  cpu.update(123001000, 34000000, 60001);
  assert(cpu.percent == -1);

  assert(processing_us == UINT32_MAX && main_us == UINT32_MAX);
  clock_us = UINT32_MAX - 9;
  {
    SystemLoopTimer timer(processing_us);
    clock_us = 5;
  }
  clock_us += 10000;
  assert(processing_us == 15);
  { SystemLoopTimer timer(main_us); }
  assert(main_us == 0);

#ifdef TEST_STATS
  for (uint32_t ms : {999u, 1000u, 1999u, 2000u}) {
    clock_ms = ms;
    clock_us = ms * 1000;
    sampleSystemCpu();
    assert(system_cpu[0].percent == (ms < 2000 ? -1 : 100));
#if configNUMBER_OF_CORES > 1
    assert(system_cpu[1].percent == (ms < 2000 ? -1 : 0));
#endif
  }
  clock_ms = UINT32_MAX - 499;
  clock_us = clock_ms * 1000;
  sampleSystemCpu();
  assert(system_cpu[0].percent == -1);
  clock_ms = 500;
  clock_us = clock_ms * 1000;
  sampleSystemCpu();
  assert(system_cpu[0].percent == 100);
#elif defined(SYSTEM_CPU_STATS)
#error SDK statistics must be optional
#endif
}
