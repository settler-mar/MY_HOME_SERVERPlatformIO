#ifndef SYSTEM_METRICS_H
#define SYSTEM_METRICS_H

#include <stdint.h>

class SystemCpuSample {
public:
  int percent = -1;

  void update(uint32_t now_us, uint32_t idle_us, uint32_t interval_ms) {
    const uint32_t elapsed = now_us - previous_us;
    const uint32_t idle = idle_us - previous_idle;
    percent = -1;
    if (ready && interval_ms <= 60000 && elapsed && idle <= elapsed)
      percent = ((uint64_t)(elapsed - idle) * 100 + elapsed / 2) / elapsed;
    previous_us = now_us;
    previous_idle = idle_us;
    ready = true;
  }

private:
  bool ready = false;
  uint32_t previous_us = 0;
  uint32_t previous_idle = 0;
};

class SystemLoopTimer {
public:
  SystemLoopTimer(uint32_t &result) : duration_us(result), started_us(micros()) {}
  ~SystemLoopTimer() {
    __atomic_store_n(&duration_us, uint32_t(micros() - started_us), __ATOMIC_RELAXED);
  }

private:
  uint32_t &duration_us;
  uint32_t started_us;
};

static uint32_t processing_us = UINT32_MAX;
static uint32_t main_us = UINT32_MAX;

#if defined(ESP32) && ESP_IDF_VERSION_MAJOR == 5 && ESP_IDF_VERSION_MINOR >= 5 && \
    !CONFIG_FREERTOS_SMP && configGENERATE_RUN_TIME_STATS && \
    INCLUDE_xTaskGetIdleTaskHandle && CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER
#define SYSTEM_CPU_STATS
static SystemCpuSample system_cpu[configNUMBER_OF_CORES];

static void sampleSystemCpu() {
  static uint32_t previous_ms = 0;
  const uint32_t now = millis();
  const uint32_t interval = now - previous_ms;
  if (interval < 1000)
    return;
  previous_ms = now;
  for (int core = 0; core < configNUMBER_OF_CORES; core++) {
    const uint32_t idle = ulTaskGetIdleRunTimeCounterForCore(core);
    system_cpu[core].update(micros(), idle, interval);
  }
}
#endif

#endif
