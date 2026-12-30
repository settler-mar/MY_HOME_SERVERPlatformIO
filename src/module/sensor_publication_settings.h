#pragma once

#include <errno.h>

// Settings of sensor publications. Legacy routes are loaded but are not edited by forms.
namespace SensorPublicationSettings {
struct Route {
  const char *key;
  SignalAddress &address;
};

inline bool exists(const String& path) {
  return FileFS.exists(path) || FileFS.exists(path + ".bak");
}

inline bool parsePeriod(const char *text, size_t size, int& result) {
  if (!text || !size || strlen(text) != size)
    return false;
  const char *digits = text + (*text == '-' ? 1 : 0);
  if (!*digits || strspn(digits, "0123456789") != strlen(digits))
    return false;
  errno = 0;
  long value = strtol(text, nullptr, 10);
  if (errno == ERANGE || value < INT32_MIN || value > INT32_MAX / T_PERIOD)
    return false;
  result = (int)value;
  return true;
}

inline bool generatePage(const String& base, const String& url, const String& name) {
  DynamicJsonDocument JSON(1536);
  if (!loadJsonFile(base, JSON) || !JSON.is<JsonObject>())
    return false;
  return JSON["title"].set(name) && JSON["url"].set("/" + url) &&
         saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages);
}

template<size_t N>
bool load(const String& path, const Route (&routes)[N], bool& recovered, bool& invalid,
          int *interval = nullptr, int minPeriod = 0, const char *fallback = nullptr) {
  DynamicJsonDocument root(1024);
  recovered = false;
  bool loaded = loadJsonFile(path, root, &recovered);
  invalid = !loaded && exists(path);
  if (!loaded && !invalid && fallback) {
    loaded = loadJsonFile(fallback, root);
    invalid = !loaded && exists(fallback);
  }
  if (!loaded)
    return false;

  SignalAddress next[N];
  bool valid = root.is<JsonObject>();
  int period = interval ? *interval : 0;
  if (valid && interval && root.containsKey("interval")) {
    JsonVariantConst value = root["interval"];
    if (value.is<int>()) {
      period = value.as<int>();
      valid = period <= INT32_MAX / T_PERIOD;
    } else {
      JsonString text = value.as<JsonString>();
      valid = parsePeriod(text.c_str(), text.size(), period);
    }
    if (valid && period < minPeriod) {
      // Preserve the previous minimum fallback for the environmental sensors.
      if (minPeriod > 0) period = 3;
      else valid = false;
    }
  }
  for (size_t i = 0; valid && i < N; i++) {
    if (!root.containsKey(routes[i].key))
      continue;
    JsonVariantConst value = root[routes[i].key];
    JsonString text = value.as<JsonString>();
    valid = !text.isNull() && text.size() == strlen(text.c_str()) && next[i].set(text.c_str());
  }
  if (!valid) {
    invalid = true;
    return false;
  }

  for (size_t i = 0; i < N; i++)
    routes[i].address = std::move(next[i]);
  if (interval) *interval = period;
  return true;
}

inline bool ready(bool invalid) {
  if (!invalid)
    return true;
  server.send(409, "application/json", "{\"err\":\"Invalid stored sensor settings\"}");
  return false;
}

template<size_t N>
bool writeRoutes(JsonDocument& root, const Route (&routes)[N]) {
  for (size_t i = 0; i < N; i++) {
    String text = routes[i].address.text();
    if (text.length() != routes[i].address.length() || !root[routes[i].key].set(text)) {
      server.send(500, "application/json", "{\"err\":\"Data read failed\"}");
      return false;
    }
  }
  return true;
}

inline bool serializeResponse(JsonDocument& root, String& out) {
  if (!root.overflowed()) {
    const size_t size = measureJson(root);
    if (serializeJson(root, out) == size && out.length() == size)
      return true;
  }
  server.send(500, "application/json", "{\"err\":\"Data read failed\"}");
  return false;
}

inline void sendResponse(JsonDocument& root) {
  String out;
  if (serializeResponse(root, out))
    server.send(200, "text/html", out);
}

// Serialize the complete response before saving the smaller settings document.
template<size_t N>
void updatePeriod(const String& path, JsonDocument& root, const Route (&routes)[N],
                  int& interval, int minPeriod, bool& recovered, bool *active = nullptr) {
  const bool update = server.method() == HTTP_POST && server.hasArg("interval");
  int next = interval;
  if (update) {
    int count = 0;
    for (int i = 0; i < server.args(); i++)
      if (server.argName(i) == "interval") count++;
    String value = server.arg("interval");
    if (count != 1 || !parsePeriod(value.c_str(), value.length(), next) || next < minPeriod) {
      server.send(400, "application/json", "{\"err\":\"Invalid interval\"}");
      return;
    }
  }
  root["interval"] = next;
  if (update) root["msg"] = "Data updated.";
  String out;
  if (!serializeResponse(root, out))
    return;
  if (update && (next != interval || (active && !*active))) {
    DynamicJsonDocument saved(1024);
    bool valid = true;
    for (size_t i = 0; valid && i < N; i++) {
      JsonVariantConst value = root[routes[i].key];
      valid = saved[routes[i].key].set(value);
    }
    if (!valid || !saved["interval"].set(next) || saved.overflowed() ||
        !saveJsonFileAtomic(path, saved, StorageOther, recovered)) {
      server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
      return;
    }
    recovered = false;
    interval = next;
    if (active) *active = true;
  }
  server.send(200, "text/html", out);
}
}
