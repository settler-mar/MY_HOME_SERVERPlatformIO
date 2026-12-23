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
static portMUX_TYPE timingLock = portMUX_INITIALIZER_UNLOCKED;

// Только задача HTTP управляет окном. На втором ядре работает loopSecond.
static void timingStop(uint32_t now) {
  portENTER_CRITICAL(&timingLock);
  __atomic_store_n(&timingActive, 0, __ATOMIC_RELAXED);
  portEXIT_CRITICAL(&timingLock);
  timingFinished = now;
}

static void timingClear() {
  free(moduleTimings);
  moduleTimings = nullptr;
  timingCount = 0;
}

static void timingTick(uint32_t now) {
  if (!moduleTimings) return;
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
  auto data = (ModuleTiming *)calloc(count, sizeof(ModuleTiming));
  if (!data) return false;
  uint8_t i = 0;
  for (auto m = first; m; m = m->next())
    data[i++].model = m;
  timingClear();
  moduleTimings = data;
  timingCount = count;
  timingStarted = now;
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
    portENTER_CRITICAL(&timingLock);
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
    portEXIT_CRITICAL(&timingLock);
  }

private:
  BaseModule *model;
  ModuleHook hook;
  uint32_t generation, started;
};
#endif
