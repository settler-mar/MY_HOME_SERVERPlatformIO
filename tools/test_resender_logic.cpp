// g++ -std=c++11 -I.pio/libdeps/kc868_a2_curtain_master/ArduinoJson/src tools/test_resender_logic.cpp -o /tmp/logic
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <vector>

using byte = uint8_t;
using String = std::string;
using std::isfinite;
using Sample = std::pair<uint32_t, int>;
static std::vector<Sample> sent;

static uint32_t clock_ms;

uint32_t millis() { return clock_ms; }


#include "../src/base/signal_address.h"
#define MQTT_CLIENT
struct MqttTopicSet {
  std::vector<String> sources;
  void add(const SignalAddress &source) {
    if(!source.mqtt()) return;
    String text=source.text();
    for(auto &old:sources) if(old==text) return;
    sources.push_back(text);
  }
};
class ReSenderMod
{
public:
  ReSenderMod(String source, byte, byte) : addr(source) {}
  virtual ~ReSenderMod() {}
  virtual bool secondTrigger(String &) const = 0;
  virtual void collectSecondMqtt(MqttTopicSet &) {}
  void collectMqtt(MqttTopicSet &out) { out.add(addr); collectSecondMqtt(out); }
  virtual bool _acceptInput(const String &, const String &, bool) = 0;
  virtual void _applyInput(const String &, const String &) = 0;
  virtual void _loadParams(const String &, JsonDocument &) = 0;
  virtual String _getParams() = 0;
  virtual bool _isIntParam(String) = 0;
  void dataIn(const String &source, const String &value)
  {
    if (_acceptInput(source, value, addr.matches(source)))
      _applyInput(source, value);
  }
  void send(String address, String value)
  {
    assert(address == "lout");
    assert(value == "0" || value == "255");
    sent.emplace_back(clock_ms, std::stoi(value));
  }
  SignalSource addr;
  String name, addr_out = "lout";
};

#define varToDict(var, key, doc) doc[key] = var
#include "../src/module/reSender/logic.h"

int main()
{
  std::ifstream input("tools/resender_logic.json");
  DynamicJsonDocument cases(32768);
  assert(!deserializeJson(cases, input));
  assert(cases.size() >= 8);
  RSLogicModel rule("la", 0, 16);
  DynamicJsonDocument params(512);
  for (JsonObject test : cases.as<JsonArray>())
  {
    sent.clear();
    params["operation"] = test["operation"];
    params["input2"] = "lb";
    rule._loadParams("", params);
    DynamicJsonDocument saved(512);
    assert(!deserializeJson(saved, rule._getParams()));
    assert(params.as<JsonVariantConst>() == saved.as<JsonVariantConst>());
    for (JsonArray event : test["events"].as<JsonArray>())
    {
      clock_ms = event[0].as<uint32_t>();
      if (event[1] == "reset")
        rule._loadParams("", saved);
      else
        rule.dataIn("l" + event[1].as<String>(), event[2].as<String>());
    }
    std::vector<Sample> expected;
    for (JsonArray sample : test["expected"].as<JsonArray>())
      expected.emplace_back(sample[0].as<uint32_t>(), sample[1].as<int>());
    std::cout << test["name"].as<String>() << std::endl;
    assert(sent == expected);
  }

  MqttTopicSet local; rule.collectMqtt(local); assert(local.sources.empty());
  sent.clear();
  params["operation"] = 0;
  params["input2"] = "mroom/b";
  rule._loadParams("", params);
  rule._loadParams("", params);
  MqttTopicSet subscriptions; rule.collectMqtt(subscriptions); rule.collectMqtt(subscriptions);
  assert(subscriptions.sources == std::vector<String>{"mroom/b"});
  assert(rule._getParams() == R"({"operation":0,"input2":"mroom/b"})");
  clock_ms = 0;
  rule.dataIn("la", "1");
  rule.dataIn("lb", "1");
  rule.dataIn("mroom/b", "nan");
  assert(sent.empty());
  rule.dataIn("mroom/b", "1");
  rule.dataIn("mroom/b", "0x");
  assert((sent == std::vector<Sample>{{0,255}}));

  // One signal updates both inputs before evaluation.
  sent.clear();
  RSLogicModel shared("mroom/b", 1, 16);
  shared._loadParams("", params);
  shared.collectMqtt(subscriptions); assert(subscriptions.sources.size() == 1);
  shared.dataIn("mroom/b", "1");
  assert((sent == std::vector<Sample>{{0,255}}));
  params["operation"] = 2;
  shared._loadParams("", params);
  sent.clear();
  shared.dataIn("mroom/b", "1");
  shared.dataIn("mroom/b", "0");
  assert(sent.empty());

  sent.clear();
  params["fresh_ms"] = 20;
  params["operation"] = 0;
  clock_ms = UINT32_MAX - 10;
  rule._loadParams("", params);
  DynamicJsonDocument roundtrip(1024);
  assert(!deserializeJson(roundtrip, rule._getParams()));
  assert(roundtrip["fresh_ms"] == 20 && roundtrip["input2"] == "mroom/b");
  rule.dataIn("la", "1");
  rule.dataIn("mroom/b", "1");
  clock_ms += 19;
  rule.loop();
  assert(sent.size()==1);
  clock_ms++;
  rule.loop();
  assert(sent.size()==2 && sent.back().second==0);
  rule.dataIn("la", "1");
  assert(sent.size()==2);
  rule.dataIn("mroom/b", "1");
  assert(sent.size()==3);
  std::ifstream form("data/pages_base/rw/logic.json");
  DynamicJsonDocument schema(4096);
  assert(!deserializeJson(schema, form));
  assert(schema["data"][0]["name"] == "input2");
  assert(schema["data"][1]["name"] == "operation");
  assert(schema["data"][1]["variant"].size() == 8);
}
