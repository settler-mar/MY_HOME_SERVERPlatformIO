"""Test production OpenTherm statistics and request scheduling without a boiler."""
from pathlib import Path
from subprocess import PIPE, run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
module = root / "src/module"
source = (module / "opentherm.h").read_text()
profile = (root / "src/configs/hkl_ea8_master.h").read_text()
poll_ids = next(line for line in profile.splitlines() if line.startswith("#define OPENTHERM_POLL_IDS "))
json_src = root / ".pio/libdeps/hkl_ea8_master/ArduinoJson/src"

checks = r'''
#include <cassert>
#include <cstdint>
#include <initializer_list>
#include "opentherm_stats.h"

constexpr uint8_t OFF = 0, ON = 8, CH = ON | 2, DHW = ON | 4;

void duration(uint32_t ms) {
  OpenThermStats s{};
  s.status(0, OFF);
  s.status(1000, CH);
  for (uint32_t elapsed = 1000; elapsed < ms; elapsed += 1000)
    s.status(1000 + elapsed, CH);
  s.status(1000 + ms, OFF);
  assert(s.starts == 1 && s.cycles == 1 && s.ch_cycles == 1);
  assert(s.total_ms == ms && s.last_ms == ms && s.min_ms == ms && s.max_ms == ms);
  assert(s.short_cycles == (ms < 180000));
}

int main() {
  OpenThermStats s{};
  assert(!s.fresh(0));
  s.status(0, OFF);
  assert(s.fresh(0));
  s.status(1000, CH);
  s.status(2000, CH);
  assert(s.currentMs(2500) == 1500);
  s.status(3000, OFF);
  s.status(4000, OFF);
  assert(s.starts == 1 && s.cycles == 1 && !s.incomplete);
  assert(s.total_ms == 2000 && s.last_ms == 2000 && s.ch_cycles == 1);
  s.status(5000, DHW);
  s.status(5500, OFF);
  s.status(6000, CH);
  s.status(7000, DHW);
  s.status(9000, OFF);
  s.status(10000, ON);
  s.status(11000, OFF);
  assert(s.cycles == 4 && s.starts == 4 && !s.incomplete);
  assert(s.dhw_cycles == 1 && s.mixed_cycles == 1 && s.unknown_cycles == 1);
  assert(s.min_ms == 500 && s.max_ms == 3000 && s.last_ms == 1000 && s.total_ms == 6500);
  for (unsigned ms : {179999, 180000, 180001}) duration(ms);

  OpenThermStats broken{};
  broken.status(0, CH);
  broken.status(1000, OFF);
  assert(broken.incomplete == 1 && !broken.starts && !broken.cycles);
  broken.status(2000, ON);
  broken.gap();
  broken.gap();
  assert(!broken.fresh(2000) && broken.incomplete == 2);
  broken.status(3000, ON);
  broken.status(4000, OFF);
  assert(broken.incomplete == 3 && broken.starts == 1 && !broken.cycles && !broken.total_ms);

  for (uint32_t age : {9999, 10000, 10001}) {
    OpenThermStats boundary{};
    const uint32_t t = UINT32_MAX - 100;
    boundary.status(t - 1, OFF);
    boundary.status(t, CH);
    assert(boundary.fresh(t + age) == (age < 10000));
    boundary.status(t + age, OFF);
    assert(boundary.cycles == (age < 10000));
    assert(boundary.incomplete == (age >= 10000));
    assert(boundary.total_ms == (age < 10000 ? age : 0));
  }

  OpenThermStats mod{};
  mod.status(0, OFF);
  mod.modulation(1000);
  assert(mod.min_modulation == 0xffff && mod.max_modulation == 0xffff);
  mod.status(1, CH);
  mod.modulation(0xffff);
  mod.modulation(100 * 256 + 1);
  assert(mod.min_modulation == 0xffff);
  mod.modulation(50 * 256 + 128);
  assert(mod.max_modulation == 50 * 256 + 128);
  mod.modulation(0);
  mod.modulation(100 * 256);
  assert(!mod.min_modulation && mod.max_modulation == 100 * 256);

  OpenThermStats mixed{};
  mixed.status(0, OFF);
  mixed.status(1, CH);
  mixed.status(2, ON);
  mixed.status(3, OFF);
  mixed.status(4, CH | DHW);
  mixed.status(5, OFF);
  assert(mixed.unknown_cycles == 1 && mixed.mixed_cycles == 1 && !mixed.ch_cycles);

  // One sample per simulated second over 72 hours, including a clock rollover.
  OpenThermStats days{};
  for (uint32_t sec = 0; sec <= 72 * 3600; ++sec)
    days.status(0xffff0000u + sec * 1000, sec % 300 < 120 ? OFF : CH);
  assert(days.starts == 864 && days.cycles == 864 && !days.incomplete);
  assert(days.ch_cycles == 864 && !days.short_cycles && days.total_ms == 864ULL * 180000);

  // The sum of complete cycles must survive a 32-bit duration rollover.
  days.total_ms = UINT32_MAX - 1;
  days.status(1, OFF);
  days.status(2, CH);
  days.status(5, OFF);
  assert(days.total_ms == 4294967297ULL);
  days.cycles = days.starts = days.incomplete = UINT32_MAX;
  days.status(6, CH);
  days.status(7, OFF);
  days.status(8, CH);
  days.gap();
  assert(days.cycles == UINT32_MAX && days.starts == UINT32_MAX && days.incomplete == UINT32_MAX);
}
'''


def method(signature):
    start = source.index("  " + signature)
    end = source.index("\n  }", start) + 4
    return source[start:end].replace(" override", "") + "\n"


def section(start, end):
    first = source.index(start)
    return source[first:source.index(end, first)]


# Use the actual scheduler, reply validation and retry state. Replace only peripherals
# and output formatting. Compare every request and local event, including its timestamp.
transport = r'''
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <ArduinoJson.h>
#ifdef ENABLE_OT_STATS
#include "opentherm_stats.h"
#endif
uint32_t clock_ms;
uint32_t millis() { return clock_ms; }
unsigned fail_reserve = 0, reserves = 0;
struct String : std::string {
  using std::string::string;
  String(const std::string& s) : std::string(s) {}
  bool reserve(size_t size) {
    if (++reserves == fail_reserve) return false;
    std::string::reserve(size);
    return true;
  }
  size_t write(uint8_t c) { push_back(c); return 1; }
  size_t write(const uint8_t* data, size_t n) { append((const char*)data, n); return n; }
};
struct {
  int status;
  std::string body;
  void send(int code, const char*, const String& text) { status = code; body = text; }
} server;
enum class OpenThermMessageType { READ_DATA, WRITE_DATA, READ_ACK, WRITE_ACK, UNKNOWN_DATA_ID, DATA_INVALID };
enum class OpenThermResponseStatus { SUCCESS, TIMEOUT };
using OpenThermMessageID = uint8_t;
struct OpenTherm {
  bool sent = false, reject = false;
  void process() {}
  bool isReady() const { return true; }
  uint32_t buildRequest(OpenThermMessageType type, uint8_t id, uint16_t value) {
    return (uint32_t(type) << 24) | (uint32_t(id) << 16) | value;
  }
  bool sendRequestAsync(uint32_t request) {
    std::cout << millis() << " send " << request << " " << reject << "\n";
    return sent = !reject;
  }
  uint8_t getDataID(uint32_t frame) { return frame >> 16; }
  OpenThermMessageType getMessageType(uint32_t frame) { return OpenThermMessageType(frame >> 24); }
  bool parity(uint32_t) { return false; }
};
struct RetainedState {
  void heating(uint8_t, uint8_t) {}
  void supply(uint16_t, uint16_t, bool) {}
};
int space = 10, sent = 0;
bool trySendSocket(const String&, const String&, bool force, uint8_t minMessages) {
  assert(!force && minMessages == 4);
  if (space < minMessages) return false;
  ++sent;
  return true;
}
void ModelSendSocket(const String&, const String&) { ++sent; }
'''
transport += poll_ids + "\n" + section("struct OTReading", "class OpenThermModel")
transport += r'''
struct Model {
  String url = "opentherm";
  String writeText(uint8_t, uint16_t, const char*) { return ""; }
  void emit(const String& key, float value) {
    std::cout << millis() << " emit " << key << " " << value << "\n";
  }
'''
transport += section("private:\n#if defined(ESP32) && defined(ENABLE_OT_STATS)", "#ifdef OPENTHERM_HA").replace(
    "private:", "public:").replace("String(value)", "std::to_string(value)")
transport += "  bool snapshot(JsonDocument& reply) {\n"
transport += section('    reply["tx_pin"] = OPENTHERM_OUT_PIN;', "  void val(").split("\n", 1)[1]
transport += section("  uint32_t exchange_stamp", "  float onlineFlag")
transport += section("  OpenTherm bus;", "  int16_t currentFaultCode")
transport += method("static bool pollEnabled")
transport += section("  uint8_t cursor =", "  String writeText(")
transport += method("float decode(")
transport += method("void publishErrors(")
transport += method("void loop()")
transport += method("void receive(").replace("String(r.stamp)", "std::to_string(r.stamp)")
transport += r'''
  void reply(uint16_t value, bool timeout = false) {
    auto type = pending_write ? OpenThermMessageType::WRITE_ACK : OpenThermMessageType::READ_ACK;
    receive(bus.buildRequest(type, pending_id, value),
      timeout ? OpenThermResponseStatus::TIMEOUT : OpenThermResponseStatus::SUCCESS);
  }
};

int main() {
  Model m;
  m.ch_enable = m.dhw_set = m.modulation_set = true;
  m.enable_stamp = m.supply_stamp = 1000;
  for (clock_ms = 1000; clock_ms <= 125000; clock_ms += 50) {
    m.bus.sent = false;
    m.bus.reject = clock_ms == 7000;
    m.loop();
    if (!m.bus.sent) continue;
    if (m.pending_write) {
      assert(m.pending_id == 1 || m.pending_id == 14 || m.pending_id == 56);
      m.reply(m.pending_write_value, clock_ms < 1800);
    } else if (m.pending_id == 0) {
      assert(m.status_request == (clock_ms < 121000 ? 3 : 2));
      bool flame = (clock_ms >= 2000 && clock_ms < 5000) ||
                   (clock_ms >= 6000 && clock_ms < 9000) ||
                   (clock_ms >= 10000 && clock_ms < 13000);
      m.reply(flame ? 10 : 0, clock_ms == 11000);
    } else {
      assert(m.pending_id != 116 && m.pending_id != 120);
      m.reply(20 * 256);
    }
  }
  assert(m.errors > 0 && m.timeouts > 0);
#ifdef ENABLE_OT_STATS
  assert(m.stats.starts == 3 && m.stats.cycles == 1 && m.stats.last_ms == 3000);
  assert(m.stats.incomplete == 4);
#endif
  // A valid response to another ID must not restore observation of the flame.
  m.pending_write = false;
  m.pending_id = 0;
  m.reply(10);
  ++clock_ms;
  m.reply(0, true);
#ifdef ENABLE_OT_STATS
  assert(!m.stats.fresh(clock_ms));
#endif
  m.pending_id = 25;
  m.reply(50 * 256);
#ifdef ENABLE_OT_STATS
  assert(!m.stats.fresh(clock_ms));
#endif
  m.pending_id = 0;
  m.reply(10);
#ifdef ENABLE_OT_STATS
  assert(m.stats.starts == 4 && m.stats.cycles == 1);
#endif
  m.pending_id = 17;
  m.reply(10 * 256);
#ifdef ENABLE_OT_STATS
  assert(m.stats.min_modulation == 10 * 256);
#endif
  clock_ms += 10000;
  m.reply(1 * 256);
#ifdef ENABLE_OT_STATS
  assert(m.stats.min_modulation == 10 * 256);
#endif
  m.loop();
#ifdef ENABLE_OT_STATS
  assert(!m.stats.seen && m.stats.incomplete == 6);
#endif
  Model ui;
  StaticJsonDocument<JSON_OBJECT_SIZE(18)> empty;
  ui.snapshot(empty);
  assert(!empty.overflowed());
#ifdef ENABLE_OT_STATS
  assert(empty["burner_stats"]["observed_cycles"] == 0);
  assert(!empty["burner_stats"].containsKey("last_s"));
  assert(!empty["burner_stats"].containsKey("min_modulation"));
  ui.stats.status(clock_ms - 6000, 0);
  ui.stats.status(clock_ms - 5000, 10);
  ui.stats.modulation(25 * 256 + 128);
  ui.stats.status(clock_ms - 2000, 0);
  ui.stats.status(clock_ms - 1000, 10);
  for (int spare : {17, 18}) for (unsigned failure : {0, 1, 2}) {
    DynamicJsonDocument reply(JSON_OBJECT_SIZE(5 + spare));
    reply["connected"] = "Есть связь";
    reply["scan_ids"] = "1, 2, 3";
    reply["previous_boot"]["uptime_s"] = 3600;
    reply["tx_pin"] = 16;
    assert(reply.capacity() - reply.memoryUsage() == JSON_OBJECT_SIZE(spare));
    std::string original;
    serializeJson(reply, original);
    fail_reserve = failure;
    reserves = 0;
    assert(ui.snapshot(reply));
    assert(!reply.overflowed());
    if (failure == 1) {
      assert(reserves == 1 && server.status == 503 && server.body == R"({"error":"low_memory"})");
      assert(!reply.containsKey("burner_stats"));
      continue;
    }
    assert(server.status == 200 && reserves == (spare == 18 ? 2 : 1));
    if (spare == 17 || failure == 2) {
      assert(!reply.containsKey("burner_stats") && server.body == original);
      continue;
    }
    DynamicJsonDocument decoded(4096);
    assert(!deserializeJson(decoded, server.body));
    auto out = decoded["burner_stats"];
    assert(out.size() == 17);
    assert(out["avg_s"] == 3 && out["current_s"] == 1 && out["min_modulation"] == 25.5);
    assert(out["observed_starts"] == 2 && out["ch_cycles"] == 1 && out["observed_s"] == 3);
    decoded.remove("burner_stats");
    std::string restored;
    serializeJson(decoded, restored);
    assert(restored == original);
  }
  sent = 0;
  space = 3;
  ui.publishStats();
  assert(!sent);
  space = 4;
  for (int i = 1; i <= 5; ++i) {
    ui.publishStats();
    assert(sent == i);
  }
  for (int i = 0; i < 100; ++i) ui.publishStats();
  assert(sent == 5);
#else
  assert(!empty.containsKey("burner_stats"));
#endif
}
'''

with TemporaryDirectory() as tmp:
    exe = Path(tmp) / "test"
    build = ["g++", "-std=c++17", "-DESP32", "-DTWO_CORE", "-iquote", module,
             "-I", json_src, "-x", "c++", "-", "-o", exe]
    enabled = ["-DENABLE_OT_STATS"]
    run(build + enabled, input=checks, text=True, check=True)
    run([exe], check=True)
    print("OpenTherm statistics, gaps, boundaries, rollover and 72 simulated hours passed")
    traces = []
    for flags in ([], enabled):
        run(build + flags, input=transport, text=True, check=True)
        traces.append(run([exe], stdout=PIPE, check=True).stdout)
    assert traces[0] and traces[0] == traces[1]
    print("OpenTherm requests and local emissions match with and without statistics")
    print("OpenTherm JSON capacity fallback and WebSocket queue checks passed")
