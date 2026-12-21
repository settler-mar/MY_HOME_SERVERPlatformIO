#pragma once

#ifdef ESP32
#include <esp_attr.h>
#include <esp_system.h>
#endif

struct CounterSnapshot
{
  uint32_t format;
  uint16_t pin;
  uint16_t channel;
  uint32_t pulsesHigh;
  uint32_t generation;
  float division;
  // Split the double into two words to retain the 36-byte RTC slot on both ESPs.
  uint32_t primary[2];
  uint32_t pulses;
  uint32_t checksum;

  uint32_t crc() const
  {
    const uint8_t *data = reinterpret_cast<const uint8_t *>(this);
    uint32_t value = 0xffffffff;
    for (size_t i = 0; i < offsetof(CounterSnapshot, checksum); i++)
    {
      value ^= data[i];
      for (byte bit = 0; bit < 8; bit++)
        value = (value >> 1) ^ ((value & 1) ? 0xedb88320UL : 0);
    }
    return ~value;
  }
};
static_assert(sizeof(CounterSnapshot) == 36 && sizeof(double) == 8, "Counter RTC layout changed");

static const uint8_t counterRtcPins[] = COUNTER_PINS;
#ifdef ESP32
RTC_NOINIT_ATTR static CounterSnapshot counterRtc[sizeof(counterRtcPins)];
#endif
static bool counterArchiveChanged[sizeof(counterRtcPins)] = {};

static bool counterSnapshotIO(byte channel, CounterSnapshot &snapshot, bool write)
{
  if (channel >= sizeof(counterRtcPins))
    return false;
#ifdef ESP32
  if (write)
    counterRtc[channel] = snapshot;
  else
    snapshot = counterRtc[channel];
  return true;
#elif defined(ESP8266)
  // eboot reserves the first 128 bytes of the 512-byte RTC user area.
  const size_t offset = 128 + channel * sizeof(snapshot);
  if (offset + sizeof(snapshot) > 512)
    return false;
  uint32_t *data = reinterpret_cast<uint32_t *>(&snapshot);
  return write ? ESP.rtcUserMemoryWrite(offset / 4, data, sizeof(snapshot))
               : ESP.rtcUserMemoryRead(offset / 4, data, sizeof(snapshot));
#else
  return false;
#endif
}

static bool counterWarmStart()
{
#ifdef ESP32
  return esp_reset_reason() == ESP_RST_SW;
#elif defined(ESP8266)
  return ESP.getResetInfoPtr()->reason == REASON_SOFT_RESTART;
#else
  return false;
#endif
}

static void counterInvalidateArchive(const String &path)
{
  // An archive can contain the same numeric total. Ignore the pending RTC snapshot.
  const char *number;
  if (path.startsWith("/values/counter-") || path.startsWith("/config/counter-"))
    number = path.c_str() + 16;
  else
    return;
  char *end;
  long pin = strtol(number, &end, 10);
  if (number == end || (strcmp(end, ".txt") && strcmp(end, ".json") && strcmp(end, ".bak") && strcmp(end, ".json.bak")))
    return;
  for (size_t i = 0; i < sizeof(counterRtcPins); i++)
  {
    if (pin != counterRtcPins[i])
      continue;
    counterArchiveChanged[i] = true;
    CounterSnapshot empty = {};
    counterSnapshotIO(i, empty, true);
  }
}
