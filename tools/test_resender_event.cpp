// g++ -std=c++11 -I.pio/libdeps/kc868_a2_curtain_master/ArduinoJson/src tools/test_resender_event.cpp -o /tmp/events
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <vector>

using byte = uint8_t;
using String = std::string;
using std::isfinite;
using Sample = std::pair<uint64_t, int>;
static std::vector<Sample> sent;
static uint64_t clock_ms;
static String last_value;
static bool rate_limit = false;

uint32_t millis() { return static_cast<uint32_t>(clock_ms); }

class ReSenderMod
{
public:
  ReSenderMod(String, byte, byte) {}
  virtual ~ReSenderMod() {}
  virtual void loop() = 0;
  virtual void _dataIn(String) = 0;
  virtual void _loadParams(const String &, JsonDocument &) = 0;
  virtual String _getParams() = 0;
  virtual bool _isIntParam(String) = 0;
  virtual bool _isFloatParam(String) = 0;
  void send(String address, String value)
  {
    assert(address == "lout");
    last_value = value;
    if (!rate_limit)
      assert(value == "0" || value == "255");
    sent.emplace_back(clock_ms, std::stoi(value));
  }
  String name, addr_out = "lout";
};

#define varToDict(var, key, doc) doc[key] = var
#include "../src/module/reSender/event.h"

static void checkForm()
{
  // Keep zero-copy buffers alive until both arrays have been merged.
  auto read = [](const char *path) {
    std::ifstream input(path);
    return String(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
  };
  String index = read("data/pages_base/rewriter.json");
  String common = read("data/pages_base/rw/data.json");
  String extra = read("data/pages_base/rw/event.json");
  // The host uses 32-byte slots. The target uses 16-byte slots.
  DynamicJsonDocument group(4096), fields(4096), event(8000);
  assert(!deserializeJson(group, &index[0], index.size()));
  assert(group["types"]["mode"][0]["variant"]["15"] == "event");
  assert(!deserializeJson(fields, &common[0], common.size()));
  assert(!deserializeJson(event, &extra[0], extra.size()));
  for (JsonObject item : event["data"].as<JsonArray>())
    assert(fields.add(item));
  assert(fields.size() == 15);
  assert(fields[11]["name"] == "operation");
  assert(fields[11]["variant"].size() == 9);
  assert(fields[12]["name"] == "interval_ms");
  assert(fields[13]["name"] == "low");
  assert(fields[14]["name"] == "high");
}

int main()
{
  checkForm();
  std::ifstream input("tools/resender_events.json");
  DynamicJsonDocument cases(65536);
  assert(!deserializeJson(cases, input));
  assert(cases.size() > 0);
  RSEventModel rule("lin", 0, 15);
  DynamicJsonDocument params(512);
  rule._loadParams("", params);
  assert(rule._getParams() == R"({"operation":0,"interval_ms":1000,"low":0,"high":1})");
  for (JsonObject test : cases.as<JsonArray>())
  {
    sent.clear();
    rate_limit = test["operation"] == 8;
    params.clear();
    for (const char *key : {"operation", "interval_ms", "low", "high"})
      params[key] = test[key];
    rule._loadParams("", params);
    String saved = rule._getParams();
    DynamicJsonDocument roundtrip(512);
    assert(!deserializeJson(roundtrip, saved));
    assert(params.as<JsonVariantConst>() == roundtrip.as<JsonVariantConst>());
    for (JsonArray event : test["events"].as<JsonArray>())
    {
      clock_ms = event[0].as<uint64_t>();
      if (event[1] == "reset")
        rule._loadParams("", roundtrip);
      else if (event[1].isNull())
        rule.loop();
      else
        rule._dataIn(event[1].as<String>());
    }
    std::vector<Sample> expected;
    for (JsonArray sample : test["expected"].as<JsonArray>())
      expected.emplace_back(sample[0].as<uint64_t>(), sample[1].as<int>());
    std::cout << test["name"].as<String>() << std::endl;
    assert(sent == expected);
  }

  // The rate limiter keeps the original representation.
  params["operation"] = 8;
  params["interval_ms"] = 10;
  rate_limit = true;
  rule._loadParams("", params);
  clock_ms = 0;
  rule._dataIn("bad");
  rule._dataIn("-3.140");
  rule._dataIn("7");
  assert(last_value == "-3.140");
  rate_limit = false;

  // Malformed values do not feed the watchdog.
  sent.clear();
  params["operation"] = 6;
  params["interval_ms"] = 10;
  rule._loadParams("", params);
  clock_ms = 0;
  rule._dataIn("3");
  clock_ms = 5;
  for (const char *value : {"", "bad", "1x", "nan", "inf", "1e999"})
    rule._dataIn(value);
  clock_ms = 10;
  rule.loop();
  assert((sent == std::vector<Sample>{{10, 255}}));

  // Two independent timers. Equal deadlines retain caller order.
  sent.clear();
  RSEventModel other("lin", 1, 15);
  params["operation"] = 1;
  rule._loadParams("", params);
  params["operation"] = 2;
  other._loadParams("", params);
  clock_ms = 20;
  other._dataIn("1");
  rule._dataIn("1");
  other._dataIn("0");
  clock_ms = 30;
  rule.loop();
  other.loop();
  assert((sent == std::vector<Sample>{{20, 255}, {30, 255}, {30, 0}}));
  std::cout << "Host size delta = " << sizeof(rule) - sizeof(ReSenderMod) << " bytes\n";
}
