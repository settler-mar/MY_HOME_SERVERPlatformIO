#pragma once

// Only the socket owner can read the last completed evaluation.
struct ReSenderEvent {
  struct Check {
    float left, right;
    char op[3];
    bool matched;
  } checks[10];
  uint32_t time, delay;
  char input[32], expected[32], address[64], value[32];
  const char *result;
  byte count;
  bool missing;

  template<size_t N>
  void copy(char (&field)[N], const String &text) {
    if (text.length() >= N) {
      missing = true;
      field[0] = 0;
    } else text.toCharArray(field, N);
  }
};

class ReSenderTrace {
  byte owner = 255;
  char id[40] = {};
  uint32_t started = 0, generation = 0;
  ReSenderEvent event = {};
  bool ready = false;
#if defined(ESP32) && defined(TWO_CORE)
  TaskHandle_t evaluating = nullptr;
#endif

  void clear() {
    owner = 255;
    id[0] = 0;
    event = {};
    ready = false;
    generation++;
  }

public:
  void stop(byte client) {
    PublicationLock lock;
    if (owner == client) clear();
  }

  void expire() {
    PublicationLock lock;
    if (owner != 255 && uint32_t(millis() - started) >= 30000) clear();
  }

  const char *start(byte client, const String &rule) {
    PublicationLock lock;
    if (owner != 255) return "busy";
    if (!rule.startsWith("rewriter-") || rule.length() >= sizeof(id)) return "unsupported";
    clear();
    owner = client;
    started = millis();
    rule.toCharArray(id, sizeof(id));
    return "active";
  }

  uint32_t begin(const String &rule, const String &input) {
    PublicationLock lock;
    if (owner == 255 || rule != id) return 0;
    if (!++generation) generation++;
    ready = false;
    event = {};
#if defined(ESP32) && defined(TWO_CORE)
    evaluating = xTaskGetCurrentTaskHandle();
#endif
    event.time = millis();
    event.copy(event.input, input);
    event.result = "passed";
    return generation;
  }

  void check(uint32_t token, float left, const String &op, float right, bool matched) {
    PublicationLock lock;
    if (token != generation || event.count >= 10) return;
    auto &item = event.checks[event.count++];
    item.left = left;
    item.right = right;
    event.copy(item.op, op);
    item.matched = matched;
    if (!isfinite(left) || !isfinite(right)) event.missing = true;
  }

  void output(const String &rule, const String &address, const String &value, int delay) {
    PublicationLock lock;
    if (owner == 255 || ready || !event.result || rule != id || address.length() < 2) return;
#if defined(ESP32) && defined(TWO_CORE)
    if (evaluating != xTaskGetCurrentTaskHandle()) return;
#endif
    event.copy(event.address, address);
    event.copy(event.value, value);
    event.delay = delay > 0 ? uint32_t(delay) + uint32_t(millis() - event.time) : 0;
    event.result = delay > 0 ? "delay" : "sent";
  }

  void finish(uint32_t token, const char *result = nullptr, const String *expected = nullptr) {
    PublicationLock lock;
    if (token != generation) return;
    if (expected) event.copy(event.expected, *expected);
    if (result) event.result = result;
    if (event.missing) event.result = "unknown";
    ready = true;
  }

  void read(byte client, JsonDocument &doc) {
    ReSenderEvent last;
    {
      PublicationLock lock;
      if (owner != client) {
        doc["state"] = "stopped";
        return;
      }
      doc["state"] = "active";
      if (!ready) return;
      last = event;
      doc["id"] = id;
    }
    doc["age"] = uint32_t(millis() - last.time);
    doc["input"] = last.input;
    doc["expected"] = last.expected;
    doc["address"] = last.address;
    doc["value"] = last.value;
    doc["delay"] = last.delay;
    doc["result"] = last.result;
    JsonArray checks = doc.createNestedArray("checks");
    for (byte i = 0; i < last.count; i++) {
      auto &item = last.checks[i];
      JsonArray row = checks.createNestedArray();
      row.add(item.left);
      row.add(item.op);
      row.add(item.right);
      row.add(item.matched);
    }
  }
};

ReSenderTrace ruleTrace;

// These frames have no '#' separator. Older firmware ignores them.
void traceRequest(byte client, const String &request) {
  ruleTrace.expire();
  if (request == "?rs stop") {
    ruleTrace.stop(client);
    return;
  }
#if defined(ESP32) && defined(TWO_CORE)
  if (!webSocket.broadcastReady()) {
    ruleTrace.stop(client);
    return;
  }
#endif
  DynamicJsonDocument doc(1536);
  if (request == "?rs read") ruleTrace.read(client, doc);
  else if (request.startsWith("?rs start ")) doc["state"] = ruleTrace.start(client, request.substring(10));
  else return;
  String message = "!rs ";
  if (doc.overflowed() || !message.reserve(measureJson(doc) + 4)) {
    ruleTrace.stop(client);
    return;
  }
  serializeJson(doc, message);
  if (!webSocket.sendTXT(client, message.c_str(), message.length())) ruleTrace.stop(client);
}
