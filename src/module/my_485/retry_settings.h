#ifndef MY_HOME_RETRY_SETTINGS_H
#define MY_HOME_RETRY_SETTINGS_H

#include "../meter_retry.h"

// Настройки всей шины хранит один модуль: MY_485, затем TAC или KWS.
static void loadRetrySettings(JsonDocument &root)
{
  retrySchedule.set(root["retry_first_s"] | 0, root["retry_next_s"] | 0, root["retry_max_s"] | 0);
}

static void saveRetrySettings(JsonDocument &root)
{
  root["retry_first_s"] = retrySchedule.first;
  root["retry_next_s"] = retrySchedule.next;
  root["retry_max_s"] = retrySchedule.limit;
}

static bool readRetrySettings()
{
  if (!server.hasArg("retry_first_s") && !server.hasArg("retry_next_s") && !server.hasArg("retry_max_s"))
    return true;
  auto seconds = [](const String &value) {
    if (value.length() > 4) return 0;
    int result = 0;
    for (size_t i = 0; i < value.length(); ++i) {
      if (value[i] < '0' || value[i] > '9') return 0;
      result = result * 10 + value[i] - '0';
    }
    return result;
  };
  if (retrySchedule.set(seconds(server.arg("retry_first_s")), seconds(server.arg("retry_next_s")),
                        seconds(server.arg("retry_max_s"))))
    return true;
  server.send(400, "application/json", "{\"err\":\"RS-485 retry intervals must increase from 1 to 3600 s\"}");
  return false;
}

#ifdef ENABLE_ADAPTIVE_METER_POLL
static void addMeterStats(JsonArray fields)
{
  const char *names[] = {"bus_requests", "bus_timeouts", "bus_wait_ms"};
  const char *titles[] = {"Read requests since boot", "Reads without response", "Total read wait (ms)"};
  for (byte i = 0; i < 3; ++i) {
    JsonObject field = fields.createNestedObject();
    field["type"] = "text";
    field["name"] = names[i];
    field["title"] = titles[i];
    field["readonly"] = true;
  }
}
#endif

#ifndef MY_485
static void addRetryFields(JsonArray fields)
{
  const char *names[] = {"retry_first_s", "retry_next_s", "retry_max_s"};
  const char *titles[] = {"RS-485 first retry (s)", "RS-485 second retry (s)", "RS-485 later retries (s)"};
  for (byte i = 0; i < 3; ++i) {
    JsonObject field = fields.createNestedObject();
    field["type"] = "input";
    field["name"] = names[i];
    field["title"] = titles[i];
    field["hint"] = "All meters. Use increasing values from 1 to 3600 s.";
  }
}

static void appendRetrySettings(String &out)
{
  out += "\"retry_first_s\":" + String(retrySchedule.first) + ",";
  out += "\"retry_next_s\":" + String(retrySchedule.next) + ",";
  out += "\"retry_max_s\":" + String(retrySchedule.limit) + ",";
}
#endif
#endif
