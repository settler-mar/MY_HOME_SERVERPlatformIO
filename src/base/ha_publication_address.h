#pragma once

#include "local_address.h"

// HA exposes unprefixed codes. Device selectors and external topic/object IDs
// are not signal addresses. A relative path keeps its original scope.
namespace HA_PublicationAddress {
inline uint32_t id(const String &code) {
  uint32_t key = LocalAddress::parseAddress(code.c_str(), true);
  char canonical[40];
  return key && LocalAddress::addressToCode(key, canonical, sizeof(canonical)) &&
         code == canonical ? key : 0;
}

inline String text(JsonVariantConst value, const String &owner = "") {
  if (value.is<const char*>()) return value.as<String>();
  bool relative = value.is<JsonArrayConst>();
  JsonVariantConst port = relative ? value[0] : value;
  if ((relative && value.size() != 1) || !port.is<uint32_t>()) return String();
  uint32_t key = port.as<uint32_t>();
  char code[40];
  if (!key || !LocalAddress::addressToCode(key, code, sizeof(code)) ||
      LocalAddress::parseAddress(code, true) != key) return String();
  if (!relative) return String(code);
  size_t n = owner.length();
  return n && !strncmp(code, owner.c_str(), n) && code[n] == '.' ? String(code + n + 1) : String();
}

inline bool normalize(JsonVariant value, const String &owner, bool stored) {
  if (value.isNull()) return true;
  if (!value.is<const char*>()) return stored && text(value, owner).length();
  String code = value.as<String>();
  JsonString original = value.as<JsonString>();
  if (code.length() != original.size() || memchr(code.c_str(), 0, code.length())) return false;
  uint32_t key = id(code);
  if (key) return value.set(key);
  if (!owner.length() || !code.length()) return true;
  key = id(owner + "." + code);
  if (!key) return true;
  return value.to<JsonArray>().add(key);
}

inline bool normalize(JsonVariant rules, bool stored) {
  if (!rules.is<JsonArray>()) return false;
  for (JsonVariant item : rules.as<JsonArray>()) {
    if (!item.is<JsonObject>()) return false;
    String target = item["target"].as<String>();
    JsonVariant code = item["code"];
    if (!target.length() || target == "path") {
      if (!normalize(code, "", stored) || code.is<JsonArray>()) return false;
    } else if (!code.isNull() && !code.is<const char*>()) return false;
    if (target == "device_paths" && item.containsKey("paths")) {
      if (!item["paths"].is<JsonArray>()) {
        // Previous firmware did not select any paths for this legacy format.
        if (stored) continue;
        return false;
      }
      String owner = code.as<String>();
      for (JsonVariant path : item["paths"].as<JsonArray>()) {
        if (!path.is<JsonObject>() || !normalize(path["path"], owner, stored)) return false;
      }
    }
  }
  return true;
}

inline bool toText(JsonVariant rule) {
  JsonVariant code = rule["code"];
  if (!code.isNull() && !code.is<const char*>()) {
    String decoded = text(code);
    if (!decoded.length() || !code.set(decoded)) return false;
  }
  String owner = code.as<String>();
  if (rule["target"] != "device_paths") return true;
  for (JsonVariant item : rule["paths"].as<JsonArray>()) {
    JsonVariant path = item["path"];
    if (!path.isNull() && !path.is<const char*>()) {
      String decoded = text(path, owner);
      if (!decoded.length() || !path.set(decoded)) return false;
    }
  }
  return true;
}

inline bool normalizeConfig(JsonDocument &doc, bool stored = true) {
  return doc.is<JsonObject>() && (doc["publications"].isNull() ||
         (normalize(doc["publications"], stored) && !doc.overflowed()));
}

inline bool toTextConfig(JsonDocument &doc) {
  for (JsonVariant rule : doc["publications"].as<JsonArray>())
    if (!toText(rule)) return false;
  return !doc.overflowed();
}
}
