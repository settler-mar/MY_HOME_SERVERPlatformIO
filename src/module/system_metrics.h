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

// Один писатель на цикл. Чтение /status не сбрасывает статистику.
#ifdef ARDUINO_ARCH_ESP32
static portMUX_TYPE loopWindowLock = portMUX_INITIALIZER_UNLOCKED;
#endif
struct LoopWindow {
  uint32_t start = 0, count = 0, peak = 0, slow = 0, stalled = 0;
  uint64_t total = 0;
  uint32_t maximum = UINT32_MAX, average = 0, over50 = 0, over250 = 0;

  void record(uint32_t now, uint32_t elapsed) {
    if (!count) start = now;
    if (now - start >= 60000000UL) {
      const uint32_t mean = total / count;
#ifdef ARDUINO_ARCH_ESP32
      portENTER_CRITICAL(&loopWindowLock);
#endif
      average = mean;
      over50 = slow;
      over250 = stalled;
      maximum = peak;
#ifdef ARDUINO_ARCH_ESP32
      portEXIT_CRITICAL(&loopWindowLock);
#endif
      start = now;
      total = count = peak = slow = stalled = 0;
    }
    ++count;
    total += elapsed;
    if (elapsed > peak) peak = elapsed;
    if (elapsed > 50000) ++slow;
    if (elapsed > 250000) ++stalled;
  }
};

static uint32_t processing_us = UINT32_MAX;
static uint32_t main_us = UINT32_MAX;
static LoopWindow processingWindow, mainWindow;

#ifdef ESP8266
// Wall time inside the two application loops, not CPU utilisation.
class AppBusySample {
public:
  int percent = -1;

  void record(uint32_t started, uint32_t now) {
    if (!ready) {
      start = started;
      ready = true;
    }
    const uint32_t interval = now - start;
    if (interval > 60000000UL) {
      percent = -1;
      start = now;
      busy = 0;
      return;
    }
    busy += now - started;
    if (interval < 5000000UL) return;
    percent = (uint64_t(busy) * 100 + interval / 2) / interval;
    if (percent > 100) percent = 100;
    start = now;
    busy = 0;
  }

private:
  bool ready = false;
  uint32_t start = 0, busy = 0;
};

static AppBusySample appBusy;
#endif

class SystemLoopTimer {
public:
  SystemLoopTimer(uint32_t &result) : duration_us(result), started_us(micros()) {}
  ~SystemLoopTimer() {
    const uint32_t now = micros();
    const uint32_t elapsed = now - started_us;
    __atomic_store_n(&duration_us, elapsed, __ATOMIC_RELAXED);
    (&duration_us == &processing_us ? processingWindow : mainWindow).record(now, elapsed);
#ifdef ESP8266
    appBusy.record(started_us, now);
#endif
  }

private:
  uint32_t &duration_us;
  uint32_t started_us;
};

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
