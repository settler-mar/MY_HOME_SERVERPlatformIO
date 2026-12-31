"""Run production TAC scheduling and publication methods with mocked RTU reads.

Each transaction advances a simulated clock by 200 ms. This test measures
request counts and nominal receive wait, not real UART or network timing.
"""
import argparse
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]

HOST = r'''
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>
#include <cstdio>
#include <cstdlib>

using byte = uint8_t;
using String = std::string;
template <typename T> String makeString(T value) { return std::to_string(value); }
String makeString(float value, int digits) {
  char buf[64];
  snprintf(buf, sizeof(buf), "%.*f", digits, value);
  return buf;
}
#define String(...) makeString(__VA_ARGS__)
#define COUNT(array) (sizeof(array)/sizeof(array[0]))
#define TAC11xx_MAX_CNT 3
#define TAC11xx_READ_PERIOD 30
#define T_PERIOD 10
#define TAC11xx_SERIAL 1
#define KWS306L_SERIAL 1
#include "meter_retry.h"

struct JsonDocument {};
struct BaseModule {
  String url = "tac11xx", name = "TAC";
  virtual const String *valueTableTitle() { return nullptr; }
  virtual bool socketValuesPage(JsonDocument &, size_t) { return false; }
  virtual bool ownsBusAddress(byte) { return false; }
};
struct SignalAddress {
  String value = "m/test";
  SignalAddress() = default;
  SignalAddress(const char *v) : value(v) {}
  String text() const { return value; }
  bool empty() const { return value.empty(); }
};
long random(long a, long) { return a; }
struct Bus {
  bool busy = false;
  bool isBusy() const { return busy; }
} rs485SharedBus;
using Request = std::pair<int, int>;
using Publication = std::tuple<String, String, String>;
static std::vector<Request> requests;
static std::vector<Publication> publications;
static uint32_t now_ms;
static bool responds[TAC11xx_MAX_CNT];
static int payload[TAC11xx_MAX_CNT];
uint32_t millis() { return now_ms; }
template <typename T> String toValue(T value) { return std::to_string(value); }
String toValue(const String &value) { return value; }
template <typename T> void ModelSetLocalStart(const String &addr, T value) {
  publications.emplace_back("local", addr, toValue(value));
}
template <typename T> void pub_value_retained(const String &addr, T value) {
  publications.emplace_back("mqtt", addr, toValue(value));
}
'''

CASES = r'''
TACModel::TACModel() {
  for (byte i = 0; i < TAC11xx_MAX_CNT; ++i) {
    addr_list[i] = i + 1;
    device_type[i] = TAC11XX_DEVICE_TAC;
    reset_meter(i);
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
    shared_group[i] = 0;
#endif
    memset(params_settings[i], 0, sizeof(params_settings[i]));
  }
}
bool TACModel::socketValuesPage(JsonDocument &, size_t) { return false; }
bool TACModel::read_int(byte i, byte j) {
  if (i >= addr_cnt || !TAC11xx_get_param(device_type[i], j)) std::abort();
  requests.emplace_back(i, j);
  now_ms += 200;
  if (!responds[i]) return false;
  data[i][j] = payload[i];
  return true;
}
static unsigned passed = 0, failed = 0;
static unsigned max_wait, max_requests;
void check(const char *label, bool ok) {
  std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
  (ok ? passed : failed)++;
}
void tick(TACModel &meter, uint32_t interval = 400) {
  const auto before = requests.size();
  const uint32_t start = now_ms;
#if defined(ENABLE_ADAPTIVE_METER_POLL) && defined(RS485_SHARED_BUS)
  meterProbeSent = false;
#endif
  meter.loopFast();
  max_requests = std::max(max_requests, unsigned(requests.size() - before));
  max_wait = std::max(max_wait, unsigned(now_ms - start));
  now_ms += interval;
}
void setup(TACModel &meter, byte count = 2, byte type = TAC11XX_DEVICE_TAC) {
  now_ms = 100;
  max_wait = max_requests = 0;
  requests.clear();
  publications.clear();
  rs485SharedBus.busy = false;
  meter.addr_cnt = count;
  meter.is_init = true;
  meter.read_period = 1;
  meter.chech_offline_period = 1;
  meter.chech_offline_by_param = 0;
  meter.try_offline_check = 2;
#ifndef ENABLE_ADAPTIVE_METER_POLL
  meter.offline_addr_index = count > 1 ? 1 : 0;
#endif
  for (byte i = 0; i < count; ++i) {
    meter.device_type[i] = type;
    meter.params_settings[i][0] = 1;
    meter.params_settings[i][1] = 1;
    meter.params_settings[i][2] = 1;
    meter.is_online[i] = i == 0;
    responds[i] = i == 0;
    payload[i] = 2000 + i;
  }
}
unsigned requests_for(byte i) {
  return std::count_if(requests.begin(), requests.end(),
      [i](const Request &r) { return r.first == i; });
}
unsigned mqtt_count(const String &address) {
  return std::count_if(publications.begin(), publications.end(),
      [&address](const Publication &p) {
        return std::get<0>(p) == "mqtt" && std::get<1>(p) == address;
      });
}
int main() {
  {
    TACModel meter; setup(meter);
    tick(meter);
    check("normal read wins initial turn", !requests.empty() && requests[0].first == 0);
    std::cout << "simultaneous due: " << max_requests << " requests, " << max_wait << " ms nominal wait\n";
    check("at most one request and 200 ms nominal wait on simultaneous due", max_requests == 1 && max_wait == 200);
    tick(meter);
    check("offline probe not starved by due normal read", requests_for(1) > 0);
    for (unsigned n = 0; n < 30; ++n) tick(meter);
    check("normal polling continues during offline failures", requests_for(0) > 10 && requests_for(1) > 1);
    check("max one request and 200 ms under repeated failure", max_requests == 1 && max_wait == 200);
    check("failed probe does not set online or change data", !meter.is_online[1] && meter.data[1][0] == 0);
    responds[1] = true;
    for (unsigned n = 0; n < 250 && !meter.is_online[1]; ++n) tick(meter);
    check("read retry restores online", meter.is_online[1] && meter.data[1][0] == payload[1]);
    for (unsigned n = 0; n < 20; ++n) tick(meter);
    check("regular read publishes restored value", mqtt_count("m/test.1.0") == 1);
    for (unsigned n = 0; n < 20; ++n) tick(meter);
    check("unchanged value not republished", mqtt_count("m/test.1.0") == 1);
    payload[1]++;
    for (unsigned n = 0; n < 20; ++n) tick(meter);
    check("changed value is published", mqtt_count("m/test.1.0") == 2);
#ifdef RS485_SHARED_BUS
    const auto count = requests.size();
    const auto cursor = meter.read_param_index;
    rs485SharedBus.busy = true;
    tick(meter);
    check("busy bus preserves cursor and sends nothing", meter.read_param_index == cursor && requests.size() == count);
    rs485SharedBus.busy = false;
    for (unsigned n = 0; n < 10; ++n) tick(meter);
    check("polling resumes after bus release", requests.size() > count);
#endif
  }
  {
    TACModel meter; setup(meter, 1);
    responds[0] = false;
    for (unsigned n = 0; n < 20; ++n) tick(meter);
    check("regular failure marks offline at configured threshold", !meter.is_online[0] && meter.offline_counter[0] == 2);
    responds[0] = true;
    for (unsigned n = 0; n < 250 && !meter.is_online[0]; ++n) tick(meter);
    check("single device recovers through probe", meter.is_online[0]);
    check("single-device read/probe limit", max_requests == 1 && max_wait == 200);
  }
#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)
  {
    TACModel meter; setup(meter, 3, TAC11XX_DEVICE_TAC);
    meter.shared_group[0] = meter.shared_group[1] = 1;
    meter.is_online[1] = responds[1] = true;
    for (unsigned n = 0; n < 30; ++n) tick(meter);
    check("shared voltage read only at group source",
        std::find(requests.begin(), requests.end(), Request(0, 0)) != requests.end() &&
        std::find(requests.begin(), requests.end(), Request(1, 0)) == requests.end());
    check("shared value mirrored to second meter", meter.data[1][0] == meter.data[0][0] &&
          meter.data[0][0] == payload[0]);
    check("third offline meter probed with shared group", requests_for(2) > 0);
    check("shared group failure retains single request limit", max_requests == 1 && max_wait == 200);
  }
#endif
  {
    TACModel meter; setup(meter);
    now_ms = 0xffffff00UL;
    meter.next_read_ms = now_ms;
#ifndef ENABLE_ADAPTIVE_METER_POLL
    meter.next_offline_check_ms = now_ms;
#endif
    for (unsigned n = 0; n < 20; ++n) tick(meter);
    check("read and offline probe continue across millis rollover",
          requests_for(0) > 2 && requests_for(1) > 0 && max_requests == 1);
  }
#if defined(TAC11xx_SMART_KWS_SCAN)
  {
    TACModel meter; setup(meter, 2, TAC11XX_DEVICE_KWS303L);
    for (unsigned n = 0; n < 30; ++n) tick(meter);
    check("smart KWS303L read/probe limit", max_requests == 1 && max_wait == 200);
    check("smart scan includes relay and active power",
        std::find(requests.begin(), requests.end(), Request(0, TAC11xx_RELAY_PARAM)) != requests.end() &&
        std::find(requests.begin(), requests.end(), Request(0, TAC11xx_ACTIVE_POWER_PARAM)) != requests.end());
  }
#endif
  std::cout << passed << " PASS / " << failed << " FAIL\n";
  return failed != 0;
}
'''


def body(source, name):
    pos = source.index("TACModel::" + name + "(")
    start = source.rindex("\n", 0, pos) + 1
    return source[start:source.index("\n}", pos) + 2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT / "src/module/tac11xx.h")
    source = parser.parse_args().source.read_text()
    definitions = source[source.index("#define TAC11xx_GET_INT"):source.index("class TACModel")]
    start = source.index("class TACModel")
    model = source[start:source.index("\n};", start) + 3].replace("private:", "public:")
    common = "\n".join(body(source, n) for n in (
        "reset_meter", "set_online", "process_value", "periodic_param_due", "read_next_param"))
    smart = "\n".join(body(source, n) for n in (
        "smart_scan_enabled", "scan_param_index", "should_read_smart_param",
        "set_smart_idle_values", "update_smart_scan_state"))
    shared = "\n".join(body(source, n) for n in (
        "shared_param", "shared_param_source", "process_shared_value"))
    loop = body(source, "loopFast")
    if "TACModel::read_offline_param(" in source:
        loop = body(source, "read_offline_param") + "\n" + loop
    combined = (HOST + definitions + model + common +
                "\n#if defined(TAC11xx_SMART_KWS_SCAN) || defined(TAC11xx_SMART_TAC_SCAN)\n" +
                smart + "\n#endif\n"
                "#if defined(TAC11xx_SHARED_PARAM_MASK) && defined(TAC11xx_DEFAULT_SHARED_GROUPS)\n" +
                shared + "\n#endif\n" + loop + CASES)
    result = 0
    with TemporaryDirectory() as folder:
        for label, flags in (
            ("adaptive shared", ["ENABLE_ADAPTIVE_METER_POLL", "RS485_SHARED_BUS"]),
            ("adaptive smart shared", ["ENABLE_ADAPTIVE_METER_POLL", "RS485_SHARED_BUS",
                                       "TAC11xx_SMART_KWS_SCAN", "TAC11xx_SMART_TAC_SCAN",
                                       "TAC11xx_SHARED_PARAM_MASK=((1UL<<0)|(1UL<<5)|(1UL<<20))",
                                       "TAC11xx_DEFAULT_SHARED_GROUPS={1,1,1,0}",
                                       "TAC11xx_SLOW_PARAM_CYCLES=20UL", "TAC11xx_AUX_PARAM_CYCLES=60UL"]),
            ("non-adaptive", []),
            ("non-adaptive smart", ["TAC11xx_SMART_KWS_SCAN", "TAC11xx_SMART_TAC_SCAN"]),
        ):
            print("\n" + label, flush=True)
            binary = Path(folder) / "tac_budget"
            run(["g++", "-std=c++11", "-iquote" + str(ROOT / "src/module"),
                 *("-D" + flag for flag in flags), "-x", "c++", "-", "-o", binary],
                input=combined, text=True, check=True)
            result |= run([binary], cwd=folder, timeout=10).returncode
    return result


if __name__ == "__main__":
    raise SystemExit(main())
