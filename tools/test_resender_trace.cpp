// Host test. Use ArduinoJson 6 from the project's PlatformIO dependencies.
// g++ -std=c++11 -I.pio/libdeps/industrial_panel_eth01/ArduinoJson/src tools/test_resender_trace.cpp -o /tmp/test_trace
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
using std::isfinite;
using byte = unsigned char;
struct String : std::string {
  using std::string::string;
  String(const std::string &s) : std::string(s) {}
  bool startsWith(const char *s) const { return find(s) == 0; }
  String substring(size_t n) const { return substr(n); }
  void toCharArray(char *s, size_t n) const { assert(size() < n); strcpy(s, c_str()); }
  bool reserve(size_t n) { std::string::reserve(n); return true; }
};
struct PublicationLock {};
uint32_t now;
uint32_t millis() { return now; }
struct Socket {
  std::string frame;
  bool sendTXT(byte, const char *msg, size_t length) {
    frame.assign(msg, length);
    return true;
  }
} webSocket;
#include "../src/module/reSender/trace.h"

int main() {
  String rule = "rewriter-0-1:id=0";
  now = UINT32_MAX - 1000;
  assert(!ruleTrace.begin(rule, "0"));
  traceRequest(1, "?rs start rewriter-0-1:id=0");
  assert(webSocket.frame == "!rs {\"state\":\"active\"}");
  assert(!strcmp(ruleTrace.start(2, rule), "busy"));
  assert(!ruleTrace.begin("rewriter-0-1:id=1", "0"));
  auto read = []() {
    traceRequest(1, "?rs read");
    DynamicJsonDocument doc(4096);
    assert(!deserializeJson(doc, webSocket.frame.substr(4)));
    return doc;
  };
  assert(!read().containsKey("id"));
  for (int value : {-1, 0, 1}) {
    auto token = ruleTrace.begin(rule, "0");
    assert(token);
    ruleTrace.check(token, value, ">", 0, value > 0);
    if (value > 0) {
      ruleTrace.output(rule, "lout", "0", 0);
      ruleTrace.output(rule, "m", "1", 0);
      ruleTrace.output("rewriter-0-1:id=1", "lout", "1", 0);
    }
    ruleTrace.finish(token, value > 0 ? nullptr : "blocked");
    auto doc = read();
    assert(doc["id"] == rule.c_str() && doc["input"] == "0");
    assert(doc["checks"][0][0] == value && doc["checks"][0][1] == ">");
    assert(doc["checks"][0][3] == (value > 0));
    assert(doc["result"] == (value > 0 ? "sent" : "blocked"));
    if (value > 0) assert(doc["address"] == "lout" && doc["value"] == "0");
  }
  auto token = ruleTrace.begin(rule, "1");
  String expected = "0";
  ruleTrace.finish(token, "input", &expected);
  assert(read()["expected"] == "0");
  token = ruleTrace.begin(rule, "0");
  ruleTrace.check(token, NAN, "=", 0, true);
  ruleTrace.finish(token);
  assert(read()["checks"][0][0].isNull() && read()["result"] == "unknown");
  token = ruleTrace.begin(rule, "0");
  ruleTrace.output(rule, "lout", "1", 25);
  ruleTrace.finish(token);
  now += 24;
  for (int age : {24, 25, 26}) {
    auto doc = read();
    assert(doc["result"] == "delay" && doc["delay"] == 25 && doc["age"] == age);
    now++;
  }
  traceRequest(2, "?rs read");
  assert(webSocket.frame == "!rs {\"state\":\"stopped\"}");
  ruleTrace.stop(2);
  now = (UINT32_MAX - 1000) + 29999U;
  assert(read()["state"] == "active");
  now++;
  assert(read()["state"] == "stopped");
  ruleTrace.start(1, rule);
  token = ruleTrace.begin(rule, "1");
  ruleTrace.stop(1);
  ruleTrace.finish(token);
  assert(read()["state"] == "stopped");
  std::cout << "Trace: conditions, missing data, queue, timer wrap, isolation and stop passed\n";
}
