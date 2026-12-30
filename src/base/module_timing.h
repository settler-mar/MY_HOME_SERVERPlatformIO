#ifndef MY_HOME_MODULE_TIMING_H
#define MY_HOME_MODULE_TIMING_H

// Индексы соответствуют именам методов в ответе HTTP.
enum ModuleHook { NormalHook, FastHook, SecondHook, SensorHook, RenderHook, HookCount };

struct ModuleSample {
  uint32_t count, total, peak;
};

struct ModuleTiming {
  BaseModule *model;
  ModuleSample samples[HookCount];
};

static ModuleTiming *moduleTimings;
static uint8_t timingCount;
static uint32_t timingStarted, timingFinished, timingGeneration, timingActive;
#ifdef ESP32
static portMUX_TYPE timingLock = portMUX_INITIALIZER_UNLOCKED;
#else
static uint32_t timingHeapChecked;
static bool timingLowMemory;
#endif

// Только задача HTTP управляет окном. На втором ядре работает loopSecond.
static void timingStop(uint32_t now) {
#ifdef ESP32
  portENTER_CRITICAL(&timingLock);
#endif
  __atomic_store_n(&timingActive, 0, __ATOMIC_RELAXED);
#ifdef ESP32
  portEXIT_CRITICAL(&timingLock);
#endif
  timingFinished = now;
}

static void timingClear() {
  free(moduleTimings);
  moduleTimings = nullptr;
  timingCount = 0;
#ifdef ESP8266
  timingLowMemory = false;
#endif
}

static void timingTick(uint32_t now) {
  if (!moduleTimings) return;
#ifdef ESP8266
  if (now - timingHeapChecked >= 1000) {
    timingHeapChecked = now;
    if (ESP.getFreeHeap() < 10240) {
      timingStop(now);
      timingClear();
      timingLowMemory = true;
      return;
    }
  }
#endif
  if (__atomic_load_n(&timingActive, __ATOMIC_RELAXED)) {
    if (now - timingStarted >= 30000) timingStop(now);
  } else if (now - timingFinished >= 300000) {
    timingClear();
  }
}

static bool timingStart(BaseModule *first, uint32_t now) {
  uint8_t count = 0;
  for (auto m = first; m; m = m->next()) {
    if (count == 32) return false;
    ++count;
  }
  if (!count) return false;
#ifdef ESP8266
  // Keep space for network traffic and the result while the samples exist.
  if (ESP.getFreeHeap() < 12288 + count * sizeof(ModuleTiming) ||
      ESP.getMaxFreeBlockSize() < count * sizeof(ModuleTiming)) return false;
#endif
  auto data = (ModuleTiming *)calloc(count, sizeof(ModuleTiming));
  if (!data) return false;
  uint8_t i = 0;
  for (auto m = first; m; m = m->next())
    data[i++].model = m;
  timingClear();
  moduleTimings = data;
  timingCount = count;
  timingStarted = now;
#ifdef ESP8266
  timingHeapChecked = now;
#endif
  if (!++timingGeneration) ++timingGeneration;
  __atomic_store_n(&timingActive, timingGeneration, __ATOMIC_RELEASE);
  return true;
}

class ModuleCallTimer {
public:
  ModuleCallTimer(BaseModule *model, ModuleHook hook) : model(model), hook(hook) {
    generation = __atomic_load_n(&timingActive, __ATOMIC_ACQUIRE);
    if (generation) started = micros();
  }

  ~ModuleCallTimer() {
    if (!generation) return;
    const uint32_t elapsed = micros() - started;
    const uint32_t now = millis();
#ifdef ESP32
    portENTER_CRITICAL(&timingLock);
#endif
    if (__atomic_load_n(&timingActive, __ATOMIC_ACQUIRE) == generation &&
        now - timingStarted < 30000) {
      for (uint8_t i = 0; i < timingCount; ++i) {
        if (moduleTimings[i].model != model) continue;
        ModuleSample &sample = moduleTimings[i].samples[hook];
        ++sample.count;
        sample.total += elapsed;
        if (elapsed > sample.peak) sample.peak = elapsed;
        break;
      }
    }
#ifdef ESP32
    portEXIT_CRITICAL(&timingLock);
#endif
  }

private:
  BaseModule *model;
  ModuleHook hook;
  uint32_t generation, started;
};
#endif
