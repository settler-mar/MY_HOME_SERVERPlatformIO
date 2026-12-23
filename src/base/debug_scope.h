#ifndef MY_HOME_DEBUG_SCOPE_H
#define MY_HOME_DEBUG_SCOPE_H

#ifndef MY_HOME_DEBUG
#define MY_DEBUG_SCOPE(...) ((void)0)
#define MY_DEBUG_BEGIN(...) ((void)0)
#define MY_DEBUG_END(...) ((void)0)
#define MY_DEBUG_MARK(...) ((void)0)
#define MY_DEBUG_VALUE(...) ((void)0)
#define MY_DEBUG_STACK(...) ((void)0)
#define MY_DEBUG_REPORT(...) ((void)0)
#else

#include <stdint.h>
#include <string.h>

#ifndef MY_DEBUG_DEPTH
#define MY_DEBUG_DEPTH 16
#endif
#ifndef MY_DEBUG_TASKS
#ifdef ESP32
#define MY_DEBUG_TASKS 2
#else
#define MY_DEBUG_TASKS 1
#endif
#endif
#ifndef MY_DEBUG_SAMPLES
#define MY_DEBUG_SAMPLES 16
#endif
#ifndef MY_DEBUG_OPERATIONS
#define MY_DEBUG_OPERATIONS 8
#endif

namespace MyDebug {
static_assert(MY_DEBUG_DEPTH > 0 && MY_DEBUG_DEPTH <= 255, "Invalid debug depth");
static_assert(MY_DEBUG_TASKS > 0 && MY_DEBUG_SAMPLES > 0 && MY_DEBUG_OPERATIONS > 0,
              "Empty debug table");

#ifdef ESP32
using Task = TaskHandle_t;
inline Task currentTask() { return xTaskGetCurrentTaskHandle(); }
class Lock {
  static portMUX_TYPE *mutex() {
    static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    return &mux;
  }
public:
  Lock() { portENTER_CRITICAL(mutex()); }
  ~Lock() { portEXIT_CRITICAL(mutex()); }
};
#else
using Task = uint8_t;
inline Task currentTask() { return 1; }
struct Lock { Lock() {} };
#endif

struct Frame {
  const char *name;
  uint32_t started;
};

struct Stack {
  Frame frames[MY_DEBUG_DEPTH];
  Task task;
  uint8_t depth;
};

struct Operation {
  Frame frame;
  Task task;
  uint32_t id;
};

enum Kind { Timer, Mark, Value };
struct Sample {
  const char *name;
  Kind kind;
  uint32_t count, peak, last;
  uint64_t total;
  double value;
};

struct Trace {
  Stack stacks[MY_DEBUG_TASKS];
  Operation operations[MY_DEBUG_OPERATIONS];
  Sample samples[MY_DEBUG_SAMPLES];
  uint32_t dropped;

  // Вызывается под блокировкой. Имена хранятся в строковых литералах.
  void record(const char *name, Kind kind, uint32_t us, double value = 0) {
    for (auto &sample : samples) {
      if (sample.name && (sample.kind != kind || strcmp(sample.name, name))) continue;
      if (sample.count == UINT32_MAX) break;
      sample.name = name;
      sample.kind = kind;
      ++sample.count;
      sample.last = us;
      if (kind == Timer) {
        sample.total += us;
        if (us > sample.peak) sample.peak = us;
      } else {
        sample.value = value;
      }
      return;
    }
    ++dropped;
  }
};

inline Trace &trace() {
  static Trace data = {};
  return data;
}

class Scope {
public:
  explicit Scope(const char *name) {
    const Task task = currentTask();
    Lock lock;
    Stack *empty = nullptr;
    for (auto &s : trace().stacks) {
      if (!s.depth) empty = &s;
      else if (s.task == task) {
        stack = &s;
        break;
      }
    }
    if (!stack) stack = empty;
    if (!stack || stack->depth == MY_DEBUG_DEPTH) {
      stack = nullptr;
      ++trace().dropped;
      return;
    }
    stack->task = task;
    stack->frames[stack->depth++] = {name, micros()};
  }

  ~Scope() {
    if (!stack) return;
    const uint32_t now = micros();
    Lock lock;
    const auto &frame = stack->frames[--stack->depth];
    trace().record(frame.name, Timer, now - frame.started);
  }

  Scope(const Scope &) = delete;
  Scope &operator=(const Scope &) = delete;

private:
  Stack *stack = nullptr;
};

// Без идентификатора запрос принадлежит задаче. С идентификатором его
// может завершить другая задача.
inline void operation(bool begin, const char *name, uint32_t id, Task task = {}) {
  Lock lock;
  Operation *empty = nullptr;
  for (auto &op : trace().operations) {
    if (!op.frame.name) {
      empty = &op;
      continue;
    }
    if (op.task != task || op.id != id || strcmp(op.frame.name, name)) continue;
    if (begin) {
      ++trace().dropped;
      return;
    }
    trace().record(name, Timer, micros() - op.frame.started);
    op.frame.name = nullptr;
    return;
  }
  if (begin && empty)
    *empty = {{name, micros()}, task, id};
  else
    ++trace().dropped;
}

inline void operation(bool begin, const char *name) {
  operation(begin, name, 0, currentTask());
}

inline void point(const char *name, Kind kind, double value = 0) {
  Lock lock;
  trace().record(name, kind, micros(), value);
}

inline void printStack(Task task = currentTask()) {
  for (unsigned i = 0; i < MY_DEBUG_DEPTH; ++i) {
    Frame frame = {};
    {
      Lock lock;
      for (auto &stack : trace().stacks)
        if (stack.task == task && i < stack.depth) frame = stack.frames[i];
    }
    if (!frame.name) break;
    Serial.printf("%u %s %lu us\n", i, frame.name, (unsigned long)(uint32_t)(micros() - frame.started));
  }
}

inline void report() {
  for (auto &entry : trace().samples) {
    Sample sample;
    {
      Lock lock;
      sample = entry;
    }
    if (!sample.count) break;
    Serial.printf("%s count=%lu ", sample.name, (unsigned long)sample.count);
    if (sample.kind == Timer)
      Serial.printf("avg=%lu peak=%lu us\n", (unsigned long)(sample.total / sample.count),
                    (unsigned long)sample.peak);
    else {
      if (sample.kind == Value) Serial.printf("value=%g ", sample.value);
      Serial.printf("at=%lu us\n", (unsigned long)sample.last);
    }
  }
  uint32_t dropped;
  {
    Lock lock;
    dropped = trace().dropped;
  }
  Serial.printf("dropped=%lu\n", (unsigned long)dropped);
}
}

#define MY_DEBUG_JOIN_(a, b) a##b
#define MY_DEBUG_JOIN(a, b) MY_DEBUG_JOIN_(a, b)
#define MY_DEBUG_SCOPE(name) MyDebug::Scope MY_DEBUG_JOIN(debugScope_, __COUNTER__)("" name)
#define MY_DEBUG_BEGIN(name, ...) MyDebug::operation(true, #name, ##__VA_ARGS__)
#define MY_DEBUG_END(name, ...) MyDebug::operation(false, #name, ##__VA_ARGS__)
#define MY_DEBUG_MARK(name) MyDebug::point("" name, MyDebug::Mark)
#define MY_DEBUG_VALUE(name, value) MyDebug::point("" name, MyDebug::Value, (value))
#define MY_DEBUG_STACK(...) MyDebug::printStack(__VA_ARGS__)
#define MY_DEBUG_REPORT() MyDebug::report()

#endif
#endif
