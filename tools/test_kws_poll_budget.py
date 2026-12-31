"""Exercise production KWS polling methods with mocked Modbus transactions.

This host check does not test serial framing or devices. Each read costs a fixed
200 ms of simulated time. It records request order and publications independently
of the loop state. Run with --source to compare the original firmware.
"""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import argparse

ROOT = Path(__file__).resolve().parents[1]

HOST = r'''
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using byte = uint8_t;
using String = std::string;
#define String(value) std::to_string(value)
#define KWS306L_MAX_CNT 2
#define T_PERIOD 10
#define KWS306L_READ_PERIOD 100
#define KWS306L_SLOW_PARAM_CYCLES 20UL
#define KWS306L_AUX_PARAM_CYCLES 60UL
#define KWS306L_SLOW_PARAM_MASK ((1ULL << 0) | (1ULL << 1) | (1ULL << 2) | (1ULL << 22))
#define KWS306L_AUX_PARAM_MASK ((1ULL << 27) | (1ULL << 28) | (1ULL << 29))
#define KWS306L_SERIAL 1
#define TAC11xx_SERIAL 1
#include "meter_retry.h"

struct JsonDocument {};
struct BaseModule {
  String url = "kws306l", name = "KWS-306L";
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
static unsigned max_requests, max_wait_ms;
static bool available_meter[KWS306L_MAX_CNT];
static int fail_param[KWS306L_MAX_CNT];
static bool relay_on[KWS306L_MAX_CNT];

uint32_t millis() { return now_ms; }
template <typename V> String toValue(V value) { return std::to_string(value); }
String toValue(const String &value) { return value; }
String toValue(const char *value) { return value; }
template <typename V> void ModelSetLocalStart(const String &addr, V value) {
  publications.emplace_back("local", addr, toValue(value));
}
template <typename V> void pub_value_retained(const String &addr, V value) {
  publications.emplace_back("mqtt", addr, toValue(value));
}
'''

MOCK = r'''
KWS306LModel::KWS306LModel() {
  for (byte i = 0; i < KWS306L_MAX_CNT; ++i) {
    addr_list[i] = i + 4;
    reset_meter(i);
    memset(params_settings[i], 0, sizeof(params_settings[i]));
  }
}
bool KWS306LModel::read_int(byte i, byte j) {
  if (i >= addr_cnt || j >= KWS306L_PARAM_CNT || !addr_list[i]) {
    std::cout << "invalid mock request: " << unsigned(i) << " " << unsigned(j) << '\n';
    std::abort();
  }
  requests.emplace_back(i, j);
  now_ms += 200;
  if (!available_meter[i] || fail_param[i] == j)
    return false;
  data[i][j] = j == KWS306L_IDX_RELAY_STATUS ? int(relay_on[i]) : 1000 + 100 * i + j;
  return true;
}
bool KWS306LModel::socketValuesPage(JsonDocument &, size_t) { return false; }

static unsigned passed = 0, failed = 0;
void check(const String &label, bool ok) {
  std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
  (ok ? passed : failed)++;
}
void reset() {
  requests.clear();
  publications.clear();
  now_ms = 100;
  max_requests = max_wait_ms = 0;
  rs485SharedBus.busy = false;
  for (unsigned i = 0; i < KWS306L_MAX_CNT; ++i) {
    available_meter[i] = true;
    fail_param[i] = -1;
    relay_on[i] = true;
  }
}
void tick(KWS306LModel &meter) {
  const uint32_t before = now_ms;
  const auto count = requests.size();
#if defined(ENABLE_ADAPTIVE_METER_POLL) && defined(RS485_SHARED_BUS)
  meterProbeSent = false;
#endif
  meter.loopFast();
  max_requests = std::max(max_requests, unsigned(requests.size() - count));
  max_wait_ms = std::max(max_wait_ms, unsigned(now_ms - before));
  now_ms += 10;
}
bool at_start(const KWS306LModel &meter) {
#ifdef NEW_POLL_PHASE
  return meter.poll_phase == KWS306LModel::POLL_START;
#else
  (void)meter;
  return true;
#endif
}
bool finish_first_cycle(KWS306LModel &meter) {
  for (unsigned i = 0; i < 1000 && (!meter.read_cycle_count || !at_start(meter)); ++i) tick(meter);
  return meter.read_cycle_count == 1 && meter.is_init && at_start(meter);
}
bool run_logical(KWS306LModel &meter) {
  tick(meter);
  for (unsigned i = 0; i < 1000 && !at_start(meter); ++i) tick(meter);
  return at_start(meter);
}
void setup(KWS306LModel &meter, unsigned count, uint64_t mask = 1199587327ULL) {
  meter.addr_cnt = count;
  meter.chech_offline_period = 0;
  meter.chech_offline_by_param = 255;
  // RW and R due together; compare a complete logical poll, not elapsed time.
  meter.read_cnt = 1;
  meter.chech_offline_cnt = 1;
  for (byte i = 0; i < count; ++i)
    for (byte j = 0; j < KWS306L_PARAM_CNT; ++j)
      meter.params_settings[i][j] = KWS306L_default_param_setting((mask >> j) & 1, j);
}
std::vector<Request> expected(unsigned count, uint64_t mask = 1199587327ULL, bool idle = false) {
  std::vector<Request> out;
  for (unsigned i = 0; i < count; ++i)
    for (unsigned j = 0; j < KWS306L_PARAM_CNT; ++j) {
#ifdef KWS306L_SMART_SCAN
      if (j == KWS306L_IDX_RELAY_STATUS) continue;
#endif
      if (KWS306L_data_params[j].param_type == KWS306L_TYPE_RW && ((mask >> j) & 1))
        out.emplace_back(i, j);
    }
  for (unsigned i = 0; i < count; ++i) {
#ifdef KWS306L_SMART_SCAN
    out.emplace_back(i, KWS306L_IDX_RELAY_STATUS);
    if (!idle) out.emplace_back(i, KWS306L_IDX_ACTIVE_POWER_TOTAL);
#endif
    for (unsigned j = 0; j < KWS306L_PARAM_CNT; ++j) {
#ifdef KWS306L_SMART_SCAN
      if (j == KWS306L_IDX_ACTIVE_POWER_TOTAL || (idle && j >= 3 && j <= 21)) continue;
#endif
      if (KWS306L_data_params[j].param_type == KWS306L_TYPE_R && ((mask >> j) & 1))
        out.emplace_back(i, j);
    }
  }
  return out;
}
'''
CASES = r'''
int main() {
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1);
    check("first full logical cycle completes", finish_first_cycle(meter));
    check("first logical RW/R request order preserved", requests == expected(1));
    check("meter turns online following valid data", meter.is_online[0]);
    std::cout << "single-meter max_requests=" << max_requests << " simulated_ms=" << max_wait_ms << '\n';
    check("single-meter request limit", max_requests <= 1 && max_wait_ms <= 200);
  }
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1);
    check("logical cycle initial completion", finish_first_cycle(meter));
    // Counters keep their logical-pass semantics; repeated states are not new cycles.
    bool all_complete = true;
    for (unsigned i = 0; i < 99; ++i) all_complete &= run_logical(meter);
    check("normal 100 logical periods: no early R cycle", all_complete && meter.read_cycle_count == 1);
    const auto before = requests.size();
    check("normal R due at next logical pass", run_logical(meter) && meter.read_cycle_count == 2);
    auto next = std::vector<Request>(requests.begin() + before, requests.end());
    auto order = expected(1);
#ifndef KWS306L_SMART_SCAN
    // RW at every sixth logical pass; cycle 101 is not an RW due pass.
    order.erase(order.begin());
#endif
    order.erase(std::remove_if(order.begin(), order.end(), [](const Request &r) { return r.second <= 2; }), order.end());
    check("slow register mask respected in second R cycle", next == order);
    bool value_seen = false;
    for (const auto &event : publications)
      value_seen |= std::get<0>(event) == "mqtt" && std::get<1>(event) == "m/test.0.3";
    check("regular publication survives logical scheduler", value_seen);
    for (unsigned i = 0; i < 100; ++i) run_logical(meter);
    unsigned value_pubs = 0;
    for (const auto &event : publications)
      value_pubs += std::get<0>(event) == "mqtt" && std::get<1>(event) == "m/test.0.3";
    check("unchanged register not published again", meter.read_cycle_count == 3 && value_pubs == 1);
  }
  {
    reset();
    KWS306LModel meter;
    // Additional active RW and one write-only parameter must not be read.
    const uint64_t mask = 1199587327ULL | (1ULL << 31) | (1ULL << 41);
    setup(meter, 2, mask);
    check("two-meter full logical cycle completes", finish_first_cycle(meter));
    check("two-meter RW then R request order; write-only skipped", requests == expected(2, mask));
    check("both meters online", meter.is_online[0] && meter.is_online[1]);
    std::cout << "two-meter max_requests=" << max_requests << " simulated_ms=" << max_wait_ms << '\n';
    check("two-meter request limit", max_requests <= 1 && max_wait_ms <= 200);
  }
  {
    reset();
    KWS306LModel meter;
    setup(meter, 2);
    available_meter[0] = false;
    check("mixed silent and online cycle completes", finish_first_cycle(meter));
    check("silent meter stays offline and second becomes online", !meter.is_online[0] && meter.is_online[1]);
    check("mixed silent and online request limit", max_requests <= 1 && max_wait_ms <= 200);
    bool first = false, second = false;
    for (auto req : requests) { first |= req.first == 0; second |= req.first == 1; }
    check("both addresses polled despite silent meter", first && second);
  }
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1);
    // For non-smart this is a normal partial failure. For smart this is a
    // failure after mandatory relay and power reads: existing behavior differs.
    fail_param[0] = 2;
    check("damaged one-register response cycle completes", finish_first_cycle(meter));
#ifndef KWS306L_SMART_SCAN
    check("non-smart mixed success/failure preserves online", meter.is_online[0]);
#endif
    check("partial error still respects one-request budget", max_requests <= 1);
  }
#ifdef KWS306L_SMART_SCAN
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1);
    relay_on[0] = false;
    check("smart idle cycle completes", finish_first_cycle(meter));
    check("smart idle skips load and retains energy/voltage reads", requests == expected(1, 1199587327ULL, true));
    check("smart idle request limit", max_requests <= 1);
  }
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1);
    fail_param[0] = KWS306L_IDX_RELAY_STATUS;
    check("failed mandatory smart relay completes logical cycle", finish_first_cycle(meter));
    check("failed mandatory smart relay skips remaining meter data", requests == std::vector<Request>{{0, KWS306L_IDX_RELAY_STATUS}});
  }
#endif
#if defined(ENABLE_ADAPTIVE_METER_POLL) && defined(RS485_SHARED_BUS)
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1);
    rs485SharedBus.busy = true;
    const auto start = meter.read_cnt;
    const auto rw_start = meter.rw_read_cnt;
    for (int i = 0; i < 15; ++i) tick(meter);
    check("busy bus leaves requests and due counters unchanged", requests.empty() &&
          meter.read_cnt == start && meter.rw_read_cnt == rw_start);
    rs485SharedBus.busy = false;
    check("poll resumes after bus free", finish_first_cycle(meter) && requests == expected(1));
  }
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1);
    tick(meter);
    const auto count = requests.size();
    const auto read = meter.read_cnt;
    const auto rw = meter.rw_read_cnt;
    rs485SharedBus.busy = true;
    for (unsigned i = 0; i < 10; ++i) tick(meter);
    check("busy bus in pending poll preserves cursor/counters", requests.size() == count &&
          meter.read_cnt == read && meter.rw_read_cnt == rw);
    rs485SharedBus.busy = false;
    check("resume after busy bus has exact request sequence", finish_first_cycle(meter) && requests == expected(1));
  }
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1);
    available_meter[0] = false;
    meter.chech_offline_period = 5;
    meter.chech_offline_by_param = 0;
    check("silent startup cycle completes", finish_first_cycle(meter));
    available_meter[0] = true;
    now_ms += 60000;
    for (int i = 0; i < 120 && !meter.is_online[0]; ++i) tick(meter);
    check("offline retry restores communication", meter.is_online[0]);
    check("offline retry also respects budget", max_requests <= 1);
  }
#endif
#ifdef NEW_POLL_PHASE
  {
    reset();
    KWS306LModel meter;
    const uint64_t old_mask = 1199587327ULL | (1ULL << 31) | (1ULL << 32);
    setup(meter, 2, old_mask);
    tick(meter);
    check("RW phase remains pending after first request", meter.poll_phase == KWS306LModel::POLL_RW);
    const uint64_t new_mask = 1ULL | (1ULL << 31);
    // Simulate successful configuration replacement before the production reset.
    meter.addr_cnt = 1;
    memset(meter.params_settings, 0, sizeof(meter.params_settings));
    for (byte j = 0; j < KWS306L_PARAM_CNT; ++j)
      meter.params_settings[0][j] = KWS306L_default_param_setting((new_mask >> j) & 1, j);
    meter.reset_poll();
    requests.clear();
    check("reset interrupts incomplete RW phase", at_start(meter) && !meter.rw_init_read);
    check("logical scan restarts with new mask and address count", finish_first_cycle(meter) &&
          requests == expected(1, new_mask));
  }
  {
    reset();
    KWS306LModel meter;
    setup(meter, 1, (1ULL << 0) | (1ULL << 1) | (1ULL << 2));
    tick(meter);
    check("normal R phase remains pending", !at_start(meter));
    meter.params_settings[0][1] = meter.params_settings[0][2] = 0;
    meter.reset_poll();
    requests.clear();
    check("reset restarts pending R cycle and resets cursor", at_start(meter) && meter.read_cnt == 1);
    check("resumed R cycle does not read removed register", finish_first_cycle(meter) &&
          requests == expected(1, 1ULL));
    const auto cycle = meter.read_cycle_count;
    const auto count = meter.read_cnt;
    meter.reset_poll();
    check("reset at logical boundary preserves counters", at_start(meter) &&
          meter.read_cycle_count == cycle && meter.read_cnt == count);
  }
#endif
  std::cout << passed << " PASS / " << failed << " FAIL\n";
  return failed != 0;
}
'''

def body(source, name):
    pos = source.index("KWS306LModel::" + name + "(")
    start = source.rindex("\n", 0, pos) + 1
    end = source.index("\n}", pos) + 2
    return source[start:end]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT / "src/module/kws_306l.h")
    args = parser.parse_args()
    source = args.source.read_text()
    definitions = source[source.index("#define KWS306L_GET_INT"):source.index("class KWS306LModel")]
    start = source.index("class KWS306LModel")
    end = source.index("\n};", start) + 3
    # Expose private runtime fields only in the host harness for assertions.
    model = source[start:end].replace("private:", "public:")
    common = "\n".join(body(source, n) for n in (
        "reset_meter", "set_online", "process_value", "periodic_param_due"))
    smart = "\n".join(body(source, n) for n in (
        "mark_smart_energy_due", "should_read_smart_param", "set_smart_idle_values", "update_smart_scan_state"))
    loop = source[source.index("\n}", source.index("void KWS306LModel::loop()")) + 2:
                  source.index("String KWS306LModel::getLocalValue(")]
    combined = HOST + definitions + model + common + "\n#ifdef KWS306L_SMART_SCAN\n" + smart + "\n#endif\n" + loop + MOCK + CASES
    feature = ["NEW_POLL_PHASE"] if "enum PollPhase" in model else []
    result = 0
    with TemporaryDirectory() as folder:
        for label, macros in (
            ("non-smart adaptive shared", ["ENABLE_ADAPTIVE_METER_POLL", "RS485_SHARED_BUS"]),
            ("smart adaptive shared", ["ENABLE_ADAPTIVE_METER_POLL", "RS485_SHARED_BUS", "KWS306L_SMART_SCAN"]),
            ("non-adaptive non-smart", []),
            ("non-adaptive smart", ["KWS306L_SMART_SCAN"]),
        ):
            print("\n" + label, flush=True)
            binary = Path(folder) / "kws_budget"
            run(["g++", "-std=c++11", "-iquote" + str(ROOT / "src/module"),
                 *("-D" + macro for macro in macros + feature), "-x", "c++", "-", "-o", binary],
                text=True, input=combined, check=True)
            result |= run([binary], cwd=folder, timeout=10).returncode
    return result

if __name__ == "__main__":
    raise SystemExit(main())
