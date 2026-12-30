"""Host regression for ReSender. Run with python3 tools/test_resender_dispatch.py [src]."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]


def part(path, start, stop):
    text = path.read_text()
    begin = text.index(start)
    return text[begin:text.index(stop, begin)] + "\n"


def program(src):
    base = src / "module/reSender/base.h"
    defines = src / "base/define.h"
    helpers = src / "base/helpers.h"
    convert = src / "base/convert.h"
    local = src / "base/local_tasks.h"
    mqtt_end = "void subscribe_value(" if "void subscribe_value(" in (src / "base/base_module.h").read_text() else "#ifdef MQTT_CLIENT\nvoid mqttRefreshTopics("
    return "".join([
        "#define CHECK_OVERFLOW 1\n" if "bool ReSenderMod::setParams" in base.read_text() else "",
        HOST.replace("void delaySendCancel(", f'#include "{src.resolve()}/base/local_route.h"\nvoid delaySendCancel('),
        (src / "base/storage_stats.h").read_text().replace("#pragma once", ""),
        part(defines, "#ifndef loadStr", "#ifndef loadIntMin"),
        part(convert, "word StringToWord", "//const char* StringToChar"),
        part(convert, "float StringToFloat", "/*"),
        part(helpers, "boolean comparison", "  }return true;\n}") + "  }return true;\n}\n",
        f'#include "{src.resolve()}/base/signal_address.h"\n#include "{src.resolve()}/base/address_storage.h"\n'
        'std::vector<uint32_t> signalIds;\n'
        'void pub_signal_t(const SignalAddress &addr, String val) { signalIds.push_back(addr.localId()); pub_value_t(addr.text(), val); }\n',
        """
bool readStored(JsonDocument &doc) {
  File input{&stored, 0};
  return SignalStore::read(doc, input);
}
String decodedRules(const String &raw) {
  String text;
  assert(SignalStore::decode(raw, text));
  return text;
}
""",
        (base.parent / "control.h").read_text(),
        part(base, "class ReSenderMod", "// Rule implementations"),
        part(base, "ReSenderMod::ReSenderMod", "bool ReSenderMod::isArrParam"),
        part(base, "void ReSenderMod::appendVal", "void ReSenderMod::dataIn"),
        part(base, "void ReSenderMod::dataIn", "void ReSenderLoop"),
        part(base, "void ReSenderDataIn", "void ReSenderVal"),
        "#define CaseReSenderModule res = new ReSenderMod(addr, i, param[\"type\"])\n",
        "struct ReSender { ReSenderMod *model; bool ruleCycle; bool cycleBlocked; void dataIn(const String&, const String&); void dataInSignal(const String&, const String&, uint32_t); "
        "bool init(JsonArray&, const String* = nullptr); bool canReplaceGroup(bool& wrapped); bool save(ReSenderMod* = nullptr, const char* = nullptr); bool saveRules(const String&, bool* = nullptr); static String url; }; String ReSender::url = \"rewriter-0\";\n",
        part(src / "module/resender.h", "bool ReSender::init(", "void ReSender::loop("),
        part(src / "module/resender.h", "bool ReSender::save(", "bool ReSender::json("),
        part(src / "module/resender.h", "static String ruleRevision(", "bool ReSender::config_http(String"),
        part(src / "module/resender.h", "void ReSender::dataIn", "void ReSender::val"),
        "namespace publication { struct PublicationLock {}; void wdtFeed() {}\n",
        'void pub_value(String addr, byte i, String val, uint32_t key = 0) { if (key) assert(key == localRouteId(addr)); calls.push_back(addr + std::to_string(i) + "=" + val); }\n',
        'void ModelSetLocalStart(uint32_t key, String val) { SignalAddress addr; assert(addr.setKnownId(key)); pub_value(addr.text(), 255, val, key); }\n',
        part(src / "base/base_module.h", "#define PUB_VALUE_T_MAX", mqtt_end),
        part(local, "struct local_h {", "int local_history_cnt = -1;") + "int local_history_cnt = -1;\n",
        part(local, "void local_pub_reset() {", "#define SOCKET_VALUE_CACHE_MAX"),
        part(local, "bool rememberLocalPublication(", "void ModelSetLocalStart(String adress, String val) {"),
        "}\n",
        CASES,
    ])


HOST = r"""
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>
using byte = unsigned char;
using word = uint16_t;
using boolean = bool;
using std::abs;
using std::min;
#define maxLineCount 30
#define elif else if
#define varToDict(var, key, doc) doc[key] = var
#define isDigit isdigit
#define ArrAddAddrArhiveIfStr(a) ((void)0)

struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  String(const std::string &s) : std::string(s) {}
  explicit String(int i) : std::string(std::to_string(i)) {}
  bool reserve(size_t n) { std::string::reserve(n); return true; }
  bool concat(const char *p, size_t n) { append(p,n); return true; }
  int toInt() const { return atoi(c_str()); }
  char charAt(size_t i) const { return i < size() ? at(i) : 0; }
  void toCharArray(char *s, size_t n) const { assert(n > size()); strcpy(s, c_str()); }
};
void convertFromJson(JsonVariantConst value, String &out) {
  out = value.as<std::string>();
}
void addAddrArhive(String) {}
void subscribe_value(String) {}
void mqttRequestTopics() {}
void ModelSetLocalStart(String, String) {}
void ModelSetLocalStart(String code, String val, uint32_t) { ModelSetLocalStart(code, val); }
void to_debug(int, const char*) {}
String stored, temporary;
const String primary = "/config/rewriter-0.json";
enum Fault { OK, OPEN, SHORT_WRITE, TRUNCATE, CORRUPT, READ, RENAME } fault;
unsigned writes = 0;
struct File {
  String *data;
  size_t pos;
  operator bool() const { return data != nullptr; }
  void close() {}
  int read() { return pos < data->size() ? int((*data)[pos++]) : -1; }
  size_t size() { return data->size(); }
  size_t readBytes(char *buf, size_t n) {
    if (data == &temporary && fault == READ) return 0;
    size_t count = data->copy(buf, n, pos);
    pos += count;
    return count;
  }
  size_t write(uint8_t b) { return write(&b, 1); }
  size_t write(const uint8_t *p, size_t n) {
    if (fault == SHORT_WRITE) return 0;
    data->append(reinterpret_cast<const char*>(p), n);
    if (fault == TRUNCATE) data->pop_back();
    if (fault == CORRUPT) data->back() = '!';
    return n;
  }
};
struct MemoryFS {
  bool exists(String path) { return path == primary && !stored.empty(); }
  File open(String path, String mode) {
    assert(path == primary || path == primary + ".tmp");
    String *data = path == primary ? &stored : &temporary;
    if (mode == "w") {
      if (fault == OPEN) return {nullptr, 0};
      writes++;
      data->clear();
    } else assert(mode == "r");
    return {data, 0};
  }
  void remove(String path) {
    assert(path == primary + ".tmp");
    temporary.clear();
  }
  bool rename(String from, String to) {
    assert(from == primary + ".tmp" && to == primary);
    if (fault == RENAME) return false;
    stored = temporary;
    temporary.clear();
    return true;
  }
} FileFS;
std::vector<String> calls, reads;
float leftValue, rightValue;
float getAddrArhiveF(String key) {
  reads.push_back(key);
  assert(key == "lleft" || key == "lright");
  return key == "lleft" ? leftValue : rightValue;
}
void pub_value_t(String addr, String val) { calls.push_back(addr + "=" + val); }
struct RuleLock {};
uint32_t testNow = 0;
uint32_t millis() { return testNow; }
void delaySendCancel(const void*) {}
void delaySendAdd(int ms, String addr, String val, const void*, bool) {
  calls.push_back(std::to_string(ms) + ":" + addr + "=" + val);
}
"""

CASES = r"""
void expect(std::vector<String> expected) {
  assert(calls == expected);
  std::cout << calls.size();
  for (auto &call : calls) std::cout << " " << call;
  std::cout << "\n";
  calls.clear();
}
int main() {
  {
    ReSenderMod rule("la",0,1);
    assert(rule.setParams(R"({"disabled":1,"addr_out":"lb"})"));
    rule.dataIn("la","1");
    expect({});
    assert(rule.getParams().find("disabled")!=String::npos);
    testNow=UINT32_MAX-10;
    assert(rule.setParams(R"({"addr_out":"lb","min_on_ms":10,"max_on_ms":20,"min_off_ms":5,"starts_hour":2})"));
    rule.dataIn("la","1");
    expect({});
    testNow+=5;
    rule.dataIn("la","1");
    rule.dataIn("la","0");
    testNow+=9;
    rule.run();
    expect({"lb=1"});
    testNow++;
    rule.run();
    expect({"lb=0"});
    testNow+=5;
    rule.dataIn("la","1");
    testNow+=20;
    rule.run();
    expect({"lb=1","lb=0"});
    testNow+=5;
    rule.dataIn("la","1");
    expect({});
    rule.dataIn("la","0");
    rule.dataIn("la","1");
    expect({"lb=0"});
    testNow+=3600000;
    rule.run();
    rule.dataIn("la","1");
    expect({"lb=1"});
    ReSenderMod step("la",0,1);
    assert(!step.setParams(R"({"addr_out":"lb","feedback":"la","expected":"1","next_addr":"lc","next_value":"1","timeout_ms":10})"));
    assert(!step.setParams(R"({"addr_out":"lb","feedback":"lb","expected":"1","next_addr":"lc","next_value":"1","timeout_ms":10})"));
    assert(!step.setParams(R"({"addr_out":"lb","feedback":"lf","expected":"1","next_addr":"lrewriter-0-3:id=0","next_value":"1","timeout_ms":10,"wait_ms":5,"error_addr":"le"})"));
    assert(!step.setParams(R"({"addr_out":"lb","feedback":"lf","expected":"1","next_addr":"lc","next_value":"1","timeout_ms":10,"wait_ms":5,"error_addr":"lrewriter-0-9:id=6.ch_2"})"));
    assert(step.setParams(R"({"addr_out":"lb","feedback":"lf","expected":"1","next_addr":"lc","next_value":"1","timeout_ms":10,"wait_ms":5,"error_addr":"le"})"));
    step.dataIn("la","1");
    step.dataIn("lf","0");
    testNow+=9;
    step.dataIn("lf","1");
    testNow+=4;
    step.run();
    expect({"lb=1"});
    testNow++;
    step.run();
    expect({"lc=1"});
    step.dataIn("la","1");
    testNow+=10;
    step.dataIn("lf","1");
    step.run();
    expect({"lb=1","le=255"});
    step.dataIn("la","1");
    step.dataIn("la","0");
    step.dataIn("la","0");
    step.dataIn("lf","1");
    testNow+=20;
    step.run();
    expect({"lb=1"});
    step.dataIn("la","1");
    step.pause(1);
    testNow+=1000;
    step.run();
    expect({"lb=1"});
    testNow=0;

    // Известные порты next/error проходят через числовой API.
    assert(step.setParams(R"({"addr_out":"lb","feedback":"lf","expected":"1","next_addr":"lgpio.5","next_value":"1","timeout_ms":10,"wait_ms":5,"error_addr":"lgpio.6"})"));
    step.dataIn("la","1");
    expect({"lb=1"});
    signalIds.clear();
    testNow+=9;
    step.dataIn("lf","1");
    testNow+=4;
    step.run();
    assert(signalIds.empty());
    expect({});
    testNow++;
    step.run();
    assert(signalIds == std::vector<uint32_t>{SignalAddress("lgpio.5").localId()});
    assert(signalIds.front());
    expect({"lgpio.5=1"});
    step.run();
    expect({});
    step.dataIn("la","1");
    expect({"lb=1"});
    signalIds.clear();
    testNow+=9;
    step.run();
    assert(signalIds.empty());
    expect({});
    testNow++;
    step.run();
    assert(signalIds == std::vector<uint32_t>{SignalAddress("lgpio.6").localId()});
    assert(signalIds.front());
    expect({"lgpio.6=255"});
    step.run();
    expect({});
    testNow=0;
  }
  assert(!comparison(0.1f,"=",0) && comparison(0.1f,"!=",0));
  assert(!comparison(0.1f,"<=",0) && !comparison(-0.1f,">=",0));
  assert(StringToWord("-2") == 0 && StringToWord("2.9") == 2);
  DynamicJsonDocument config(4096);
  assert(!deserializeJson(config, R"([
    {"addr":"lx","type":1,"param":{"addr_out":"ly","delay":25}},
    {"addr":"lx","type":1,"param":"{\"addr_out\":\"nz\"}"}
  ])"));
  JsonArray rules = config.as<JsonArray>();
  ReSender legacy{nullptr};
  legacy.init(rules);
  legacy.dataIn("lx", "0");
  expect({"25:ly=0","nz=0"});
  assert(legacy.save());
  assert(stored.find("lx")==String::npos && stored.find("ly")==String::npos && stored.find("nz")==String::npos);
  const auto beforeSave = writes;
  assert(legacy.save() && writes==beforeSave);
  assert(readStored(config));
  rules = config.as<JsonArray>();
  assert(rules.size() == 2 && rules[0]["param"].is<const char*>());
  legacy.init(rules);
  legacy.dataIn("lx", "0");
  expect({"25:ly=0","nz=0"});
  delete legacy.model;
  assert(comparison(0.099f,"=",0) && !comparison(0.101f,"=",0));
  assert(!comparison(0.099f,"!=",0) && comparison(0.101f,"<>",0));
  assert(comparison(-0.09f,">=",0) && !comparison(-0.11f,">=",0));
  assert(comparison(0.09f,"<=",0) && !comparison(0.11f,"<=",0));
  assert(comparison(1,">",0) && comparison(0,"<",1));
  assert(!comparison(1,"?",1));
  ReSenderMod limit("lin", 0, 1);
  ReSender atLimit{&limit};
  auto conditions = [](int count, const char *output) {
    DynamicJsonDocument doc(4096);
    doc["addr_out"] = output;
    for (int i=0; i<count; i++) {
      doc["if_v1"].add("lleft");
      doc["if_v2"].add(0);
      doc["if_mode"].add(">");
    }
    assert(!doc.overflowed());
    std::string params;
    serializeJson(doc, params);
    return params;
  };
  leftValue = 1;
  limit.setParams(conditions(10, "lok"));
  atLimit.dataIn("lin", "5");
  expect({"lok=5"});
  assert(reads.size() == 10);
#ifdef CHECK_OVERFLOW
  auto over = conditions(11, "lbad");
  assert(!limit.setParams(over));
  ReSenderMod invalid("lin", 0, 1);
  invalid.loadParams(over);
  assert(!invalid.enabled() && invalid.getParams() == over);
  auto previous = stored;
  ReSender oversized{&invalid};
  invalid.loadParams(String(6000, '!'));
  assert(!oversized.save() && stored == previous);
  invalid.dataIn("lin", "5");
  assert(calls.empty());
  assert(invalid.setParams("{}") && invalid.enabled());
  for (int type : {7,9}) {
    DynamicJsonDocument doc(5060), parsed(5060);
    int limit = type == 7 ? 20 : maxLineCount;
    for (int i=1; i<=limit+1; i++) {
      doc[type == 7 ? "case" : "values"].add(i);
      doc[type == 7 ? "case_out" : "values_out"].add("lx");
      std::string json;
      serializeJson(doc, json);
      assert(ReSenderMod::parseParams(json, parsed, type) == (i <= limit));
    }
  }
#endif
  reads.clear();
  atLimit.dataIn("lin", "6");
  expect({"lok=6"});
  assert(reads.size() == 10);
  for (int mode : {0, 1}) {
    ReSenderMod rule("lin", 0, 1);
    ReSender dispatch{&rule};
    String params = R"({"addr_out":"lout","if_v1":["lleft","lright"],"if_v2":[0,0],"if_mode":[">",">"])";
    if (mode) params += R"(,"is_or":1)";
    rule.setParams(params + "}");
    for (int a : {0,1}) for (int b : {0,1}) {
      reads.clear();
      leftValue = a;
      rightValue = b;
      dispatch.dataIn("lin", "0");
      // Existing is_or=1 passes only when no comparison matches.
      if (mode ? !(a || b) : (a && b)) expect({"lout=0"});
      else expect({});
      assert(reads.size() == (a == mode ? 1u : 2u));
      assert(reads[0] == "lleft");
      if (reads.size() == 2) assert(reads[1] == "lright");
    }
  }
  ReSenderMod first("lin", 0, 1);
  auto second = new ReSenderMod("lin", 1, 1);
  auto third = new ReSenderMod("lin", 2, 1);
  first.next(second);
  second->next(third);
  first.setParams(R"({"addr_out":"la"})");
  second->setParams(R"({"addr_out":"mb","delay":25,"check":"0","val":"on"})");
  third->setParams(R"({"addr_out":"ec","val":"1"})");
  ReSender dispatch{&first};
  dispatch.dataIn("other", "0");
  expect({});
  for (auto v : {"0", "0", "1"}) dispatch.dataIn("lin", v);
  expect({"la=0","25:mb=on","ec=1","la=0","25:mb=on","ec=1","la=1","ec=1"});

  publication::pub_value_t("la", 1, "1");
  publication::pub_value_t("lb", 2, "2");
  publication::pub_value_t("la", 1, "3");
  publication::pub_value_t("la", 2, "4");
  publication::pub_value_t_send();
  expect({"la1=3","lb2=2","la2=4"});
  assert(publication::rememberLocalPublication("A", "7"));
  assert(publication::rememberLocalPublication("B", "7"));
  assert(!publication::rememberLocalPublication("A", "7"));
  assert(publication::rememberLocalPublication("A", "8"));
  for (auto key : {"B","C","D","E","F","G"})
    assert(publication::rememberLocalPublication(key, "8"));
  assert(publication::rememberLocalPublication("A", "8"));
  publication::local_pub_reset();
  assert(publication::rememberLocalPublication("A", "8"));

  // Feed back one captured output per step. Never run an unbounded loop.
  ReSenderMod forward("la", 0, 1);
  forward.next(new ReSenderMod("lb", 1, 1));
  forward.setParams(R"({"addr_out":"lb"})");
  forward.next()->setParams(R"({"addr_out":"la"})");
  ReSender cycle{&forward};
  publication::local_pub_reset();
  assert(publication::rememberLocalPublication("la", "7"));
  cycle.dataIn("la", "7");
  expect({"lb=7"});
  assert(publication::rememberLocalPublication("lb", "7"));
  cycle.dataIn("lb", "7");
  expect({"la=7"});
  assert(!publication::rememberLocalPublication("la", "7"));
  String key = "la";
  for (int i=0; i<8; i++) {
    cycle.dataIn(key, "7");
    assert(calls.size() == 1);
    key = calls.front().substr(0, 2);
    expect({i % 2 ? "la=7" : "lb=7"});
  }
}
"""


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", nargs="?", type=Path, default=ROOT / "src")
    parser.add_argument("--include", type=Path,
                        default=ROOT / ".pio/libdeps/industrial_panel_eth01/ArduinoJson/src")
    args = parser.parse_args()
    with TemporaryDirectory() as temp:
        binary = Path(temp) / "dispatch"
        subprocess.run(["g++", "-std=c++11", "-I", args.include, "-x", "c++", "-",
                        "-o", binary], input=program(args.src), text=True, check=True)
        subprocess.run([binary], check=True, timeout=10)
