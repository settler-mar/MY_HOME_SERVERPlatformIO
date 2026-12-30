#pragma once

// Проверить весь список до регистрации первого устройства.
inline bool loadBusSlots(JsonVariantConst root, LocalAddress::BusSlots &result) {
  LocalAddress::BusSlots next;
  const bool mapped = root.containsKey("slot_version");
  if (mapped != root.containsKey("slot_names")) return false;
  if (mapped) {
    if (!root["slot_version"].is<uint8_t>() || root["slot_version"] != 1 ||
        !root["slot_names"].is<JsonArrayConst>()) return false;
    for (JsonVariantConst name : root["slot_names"].as<JsonArrayConst>())
      if (!name.is<uint8_t>() || next.add(name.as<unsigned>()) < 0) return false;
  }
  if (root.containsKey("devices") && !root["devices"].is<JsonArrayConst>()) return false;
  uint16_t used = 0;
  uint8_t addresses[32] = {};
  for (JsonVariantConst row : root["devices"].as<JsonArrayConst>()) {
    if (!row["address"].is<uint8_t>() || !row["device_type"].is<uint8_t>() ||
        mapped != row.containsKey("slot")) return false;
    unsigned address = row["address"].as<unsigned>(), type = row["device_type"].as<unsigned>();
    if (!address || address > 254 || type > RS485_DEVICE_RELAY ||
        (type == RS485_DEVICE_RELAY && address > 247)) return false;
    uint8_t bit = 1U << (address % 8);
    if (addresses[address / 8] & bit) return false;
    addresses[address / 8] |= bit;
    if (!mapped) {
      if (next.add(address) < 0) return false;
      continue;
    }
    if (!row["slot"].is<uint8_t>()) return false;
    unsigned slot = row["slot"].as<unsigned>();
    if (slot >= sizeof(next.names) || !next.names[slot] || (used & (1U << slot))) return false;
    int owner = next.find(address);
    if (owner >= 0 && unsigned(owner) != slot) return false;
    used |= 1U << slot;
  }
  result = next;
  return true;
}

inline void saveBusSlots(JsonDocument &root, const LocalAddress::BusSlots &slots) {
  root["slot_version"] = 1;
  JsonArray names = root.createNestedArray("slot_names");
  for (uint8_t name : slots.names)
    if (name) names.add(name);
}
