#ifndef MY_HOME_RETAINED_STATE_H
#define MY_HOME_RETAINED_STATE_H

#ifdef ESP32
#include <esp_attr.h>
#include <esp_system.h>

struct RetainedHeatingState {
  uint32_t format;
  uint32_t flags;
  uint32_t supply_request;
  uint32_t supply_reply;
  uint32_t uptime_s;
  uint32_t crc;
};

class RetainedState {
public:
  void begin();
  void heating(uint8_t request, uint8_t status);
  void supply(uint16_t request, uint16_t reply, bool acknowledged);
  const RetainedHeatingState& previous() const { return previous_boot; }

private:
  static uint32_t checksum(const RetainedHeatingState& state);
  void store();
  RetainedHeatingState previous_boot = {};
  RetainedHeatingState current = {};
};

RTC_NOINIT_ATTR static RetainedHeatingState retained_heating;

uint32_t RetainedState::checksum(const RetainedHeatingState& state) {
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&state);
  uint32_t crc = 0xffffffff;
  for (size_t i = 0; i < offsetof(RetainedHeatingState, crc); i++) {
    crc ^= bytes[i];
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320UL : 0);
  }
  return ~crc;
}

void RetainedState::begin() {
  const auto reason = esp_reset_reason();
  if (reason != ESP_RST_POWERON && reason != ESP_RST_BROWNOUT &&
      retained_heating.format == 0x4f540001 &&
      retained_heating.crc == checksum(retained_heating))
    previous_boot = retained_heating;
  retained_heating.format = 0;
}

void RetainedState::store() {
  current.format = 0x4f540001;
  current.uptime_s = millis() / 1000UL;
  current.crc = checksum(current);
  retained_heating = current;
}

void RetainedState::heating(uint8_t request, uint8_t status) {
  const uint32_t flags = 0x10000UL | (uint32_t(request) << 8) | status;
  if ((current.flags & 0x1ffffUL) == flags) return;
  current.flags = (current.flags & ~0x1ffffUL) | flags;
  store();
}

void RetainedState::supply(uint16_t request, uint16_t reply, bool acknowledged) {
  const uint32_t flags = acknowledged ? 0x60000UL : 0x20000UL;
  if ((current.flags & 0x60000UL) == flags &&
      current.supply_request == request && current.supply_reply == reply) return;
  current.flags = (current.flags & ~0x60000UL) | flags;
  current.supply_request = request;
  current.supply_reply = reply;
  store();
}
#endif

#endif
