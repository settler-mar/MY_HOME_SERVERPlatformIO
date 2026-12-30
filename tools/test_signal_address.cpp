// Проверка на ПК. Сборку в трёх режимах запускает test_signal_address.py.
#include <ArduinoJson.h>
#include <cassert>
#include <string>

using String = std::string;
#include "local_route.h"
#include "signal_address.h"

static_assert(sizeof(SignalAddress) <= sizeof(String), "Лишняя память на адрес");

void roundTrip(const String &expected) {
  DynamicJsonDocument doc(4096);
  {
    String source = expected;
    SignalAddress value(source);
    source = "lchanged";
    assert(value.matches(expected));
    SignalAddress copy = value;
    doc["addr_out"] = value;
    JsonArray list = doc.createNestedArray("values_out");
    assert(list.add(value));
    value = "mchanged";
    assert(copy.matches(expected) && copy != value);
  }
  assert(!doc.overflowed());
  assert(doc["addr_out"] == expected && doc["values_out"][0] == expected);
  String json;
  assert(serializeJson(doc, json) == measureJson(doc));
  doc.clear();
  assert(!deserializeJson(doc, json));
  SignalAddress restored = "lprevious";
  restored.load(doc, "absent");
  assert(restored == "lprevious");
  restored.load(doc, "addr_out");
  assert(restored.copied(doc["addr_out"]));
  assert(restored.copied(doc["values_out"][0]));
  doc.clear();
  assert(restored == expected && restored[restored.length()] == 0);
}

int main() {
  using Route = SignalAddress::Route;
  const String pressure = "lpanel.pressure";
  for (const auto &text : {"lpanel.pressure", "lgpio.0", "mHome/Panel/T", "nroom", "eheater:go",
                           "", "0", "-1.25", "screen_1", "ds_temp.1:2:3", "off_btn", "host.example"})
    roundTrip(text);
  roundTrip("m" + String(1023, 'X'));

  assert(SignalAddress::route(pressure) == Route::Local);
  assert(SignalAddress::route("mA") == Route::Mqtt);
  assert(SignalAddress::route("nA") == Route::Narodmon);
  assert(SignalAddress::route("eA:cmd") == Route::Module);
  assert(SignalAddress::localCode(pressure, "panel.pressure"));
  assert(!SignalAddress::localCode(pressure, "Panel.pressure"));
  assert(!SignalAddress::localCode("mpanel.pressure", "panel.pressure"));
  assert(!SignalAddress::localCode("l", ""));
  SignalAddress topic = "mPanel";
  assert(topic.mqtt() && topic != "mpanel" && !topic.matches(nullptr));
  assert(topic + "/T" == "mPanel/T");
  assert(SignalAddress::valid(pressure, pressure.length()));
  assert(!SignalAddress::valid(pressure, pressure.length() - 1));
  for (const auto &bad : {"", "l", "m", "n", "e", "Lpanel", "xA", "lA\tB", "mA\n"})
    assert(!SignalAddress::valid(bad, 192));
  assert(!SignalAddress::valid(String("la\0b", 4), 192));
  StaticJsonDocument<128> config;
  config["addr_out"] = "mOther";
  assert(!topic.copied(config["addr_out"]));
  StaticJsonDocument<8> tiny;
  tiny["addr_out"] = topic;
  assert(tiny.overflowed());

  for (const auto &text : {pressure, String("lgpio.0"), String("mgpio.0"), String("lgpio.00")}) {
    const auto key = localRouteId(text);
    SignalSource input(text);
    LocalRoute queue;
    queue.set(key, text);
    assert(queue.matches(key, text) && input.matches(text));
    assert(!input.matches("lgpio.1"));
#ifdef LOCAL_ADDRESS_ID
    assert((key != 0) == (text == "lgpio.0"));
    assert(input.matches(text, key));
    assert(!input.matches("lgpio.1", localRouteId("lgpio.1")));
#endif
    assert(queue.take() == text);
  }
#ifdef LOCAL_ADDRESS_ID
  const String code = "lmy_485.dev7.temperature";
  SignalSource late(code);
  const auto stable = localRouteId(code);
  assert(stable);
  LocalRoute full, bare;
  full.set(stable, code);
  bare.set(stable, "my_485.dev7.temperature", false);
  assert(full.matches(stable, code) && bare.matches(stable, "my_485.dev7.temperature", false));
  assert(LocalAddress::busSlots.add(7) >= 0);
  const auto id = localRouteId(code);
  assert(id == stable && full.matches(id, code));
  assert(bare.matches(localRouteId("my_485.dev7.temperature", false), "my_485.dev7.temperature", false));
  assert(id && late.matches(code, id) && late.matches(code, id));
  assert(late.text() == code);
#endif
#ifdef COMPARE_LOCAL_ADDRESS
  assert(!localAddressMismatches);
#endif
}
