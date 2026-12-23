"""Check debug macros on a fake 32-bit clock. Do not connect to a board."""
from pathlib import Path
from subprocess import run, check_output
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
source = r'''
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <string>
#ifndef MY_HOME_DEBUG
#include "base/debug_scope.h"
int main() {
  int i = 0;
  MY_DEBUG_SCOPE("scope_marker_404");
  MY_DEBUG_BEGIN(request_marker_404, ++i);
  MY_DEBUG_END(request_marker_404, ++i);
  MY_DEBUG_MARK("mark_marker_404");
  MY_DEBUG_VALUE("value_marker_404", ++i);
  MY_DEBUG_STACK(++i);
  MY_DEBUG_REPORT();
  assert(!i);
}
#else
using TaskHandle_t = void *;
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
static int locked;
#define portENTER_CRITICAL(mux) assert(!locked++ && !*(mux))
#define portEXIT_CRITICAL(mux) assert(locked-- && !*(mux))
int tasks[3];
static TaskHandle_t task = tasks;
inline TaskHandle_t xTaskGetCurrentTaskHandle() { return task; }
static uint32_t now;
static uint32_t micros() { return now; }
struct Console {
  std::string output;
  void printf(const char *fmt, ...) {
    assert(!locked);
    va_list args;
    va_start(args, fmt);
    char buf[200];
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    output += buf;
  }
} Serial;
#define MY_DEBUG_DEPTH 2
#define MY_DEBUG_OPERATIONS 2
#define MY_DEBUG_SAMPLES 8
#include "base/debug_scope.h"
void nested() {
  MY_DEBUG_SCOPE("inner");
  now += 5;
  MY_DEBUG_SCOPE("overflow");
  MY_DEBUG_STACK();
  return;
}
int main() {
  auto &data = MyDebug::trace();
  now = UINT32_MAX - 2;
  {
    MY_DEBUG_SCOPE("outer");
    nested();
    assert(Serial.output == "0 outer 5 us\n1 inner 5 us\n");
    assert(data.dropped == 1);
    Serial.output.clear();
    MY_DEBUG_STACK();
    assert(Serial.output == "0 outer 5 us\n");
#ifdef ESP32
    task = tasks + 1;
    {
      MY_DEBUG_SCOPE("other");
      Serial.output.clear();
      MY_DEBUG_STACK();
      assert(Serial.output == "0 other 0 us\n");
      task = tasks + 2;
      { MY_DEBUG_SCOPE("excess"); }
      assert(data.dropped == 2);
      task = tasks + 1;
    }
    task = tasks;
#endif
    now += 3;
  }
  for (auto &s : data.stacks) assert(!s.depth);
  { MY_DEBUG_SCOPE("outer"); now += 4; }
  const auto base = data.dropped;
  MY_DEBUG_BEGIN(read, 1);
  now += 1;
  MY_DEBUG_BEGIN(read, 2);
  MY_DEBUG_BEGIN(read, 2);
  MY_DEBUG_BEGIN(read, 3);
  now += 2;
#ifdef ESP32
  task = tasks + 1;
#endif
  MY_DEBUG_END(read, 2);
  MY_DEBUG_END(read, 3);
  now += 1;
  MY_DEBUG_END(read, 1);
  assert(data.dropped == base + 3);
  MY_DEBUG_BEGIN(local);
#ifdef ESP32
  task = tasks;
  MY_DEBUG_END(local);
  assert(data.dropped == base + 4);
  task = tasks + 1;
#endif
  MY_DEBUG_END(local);
  MY_DEBUG_MARK("tick");
  MY_DEBUG_VALUE("volts", 2.5);
  MY_DEBUG_VALUE("volts", -3.75);
  Serial.output.clear();
  MY_DEBUG_REPORT();
  assert(Serial.output.find("inner count=1 avg=5 peak=5 us") != std::string::npos);
  assert(Serial.output.find("outer count=2 avg=6 peak=8 us") != std::string::npos);
  assert(Serial.output.find("read count=2 avg=3 peak=4 us") != std::string::npos);
  assert(Serial.output.find("tick count=1 at=") != std::string::npos);
  assert(Serial.output.find("volts count=2 value=-3.75") != std::string::npos);
  auto before = data.dropped;
  MY_DEBUG_MARK("one");
  MY_DEBUG_MARK("two");
  MY_DEBUG_MARK("three");
  assert(data.dropped > before);
  assert(!locked);
}
#endif
'''
with TemporaryDirectory() as tmp:
    path = Path(tmp)
    cpp = path / 'test.cpp'
    cpp.write_text(source)
    for mode in ('off', 'ESP32', 'ESP8266'):
        exe = path / mode
        flags = [] if mode == 'off' else ['-DMY_HOME_DEBUG', '-D' + mode]
        run(['g++', '-std=gnu++11', '-Wall', '-Wextra', '-Werror', '-I', root / 'src',
             *flags, cpp, '-o', exe], check=True)
        run([exe], check=True)
        if mode == 'off':
            assert b'MyDebug' not in check_output(['nm', '-C', exe])
            assert b'marker_404' not in exe.read_bytes()
        print(mode, 'PASS')
