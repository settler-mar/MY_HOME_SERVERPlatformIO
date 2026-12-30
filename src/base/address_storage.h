#pragma once

#include <string.h>
#include "signal_address.h"
#include "ha_publication_address.h"

// Формат файла. [-701,ID] для постоянного порта, [-702,размер,слова...] для прочих.
// Метки действуют только в полях адресов. HTTP и MQTT получают исходный тип.
namespace SignalStore {
enum Field : uint8_t { Other, Address, Params, Operand, RawAddress };

inline bool ends(const char *name, const char *tail) {
  size_t n = strlen(name), k = strlen(tail);
  return k <= n && !strcmp(name + n - k, tail);
}

inline Field field(const char *key) {
  if (!strcmp(key, "param")) return Params;
  if (!strcmp(key, "mqtt_topic_on_connect")) return RawAddress;
  if (!strcmp(key, "if_v1") || !strcmp(key, "if_v2") || !strcmp(key, "values")) return Operand;
  if (!strcmp(key, "mqtt_prefix") || !strcmp(key, "mqtt_zone_prefix") ||
      !strcmp(key, "ha_mqtt_prefix") || !strcmp(key, "mqtt_server") ||
      !strcmp(key, "mqtt_pass") || !strcmp(key, "mqtt_password") || !strcmp(key, "mqtt_user")) return Other;
  if (!strcmp(key, "addr") || !strcmp(key, "addres") || !strncmp(key, "addr_", 5) || ends(key, "_addr") ||
      ends(key, "_addrs") || ends(key, "_adr") || !strcmp(key, "mqtt") ||
      (!strncmp(key, "mqtt_", 5) && strcmp(key, "mqtt_enabled") && strcmp(key, "mqtt_revision") &&
       strcmp(key, "mqtt_interval") && strcmp(key, "mqtt_backup") && strcmp(key, "mqtt_connected") &&
       strcmp(key, "mqtt_attempts")) || ends(key, "_mqtt") || ends(key, "_mqtt_z") ||
      !strcmp(key, "pid_temp_in_v") || !strcmp(key, "input2") || !strcmp(key, "feedback") ||
      !strcmp(key, "values_out") || !strcmp(key, "out_left") || !strcmp(key, "out_right") ||
      (!strncmp(key, "btn_", 4) && key[4] >= '0' && key[4] <= '9')) return Address;
  return Other;
}

#ifdef PANEL_SIGNAL_MIGRATION
// Проверяем владельцев до переноса ссылок в других файлах.
static bool panelAliases = true;
static bool panelChannel2 = true;

inline bool panelLayout(JsonVariantConst root) {
  JsonArrayConst rows = root.is<JsonArrayConst>() ? root.as<JsonArrayConst>() : root["configs"].as<JsonArrayConst>();
  if (rows.size() < 2 || rows.size() > 3) return false;
  JsonArrayConst slots = root["rs_slots"].as<JsonArrayConst>();
  if (root.containsKey("rs_slots") && (slots.size() != rows.size() + 4 ||
      slots[0] != 1 || slots[1] != "rewriter-0")) return false;
  static const char *const old[] = {"lpanel.pressure", "lpanel.geiger.radiation", "lpanel.pressure_ch2"};
  static const char *const current[] = {"lrewriter-0-3:id=0", "lrewriter-0-14:id=1", "lrewriter-0-3:id=2"};
  DynamicJsonDocument saved(1024);
  for (size_t i = 0; i < rows.size(); ++i) {
    if (slots.size() && slots[i + 4][0] != i) return false;
    if (rows[i]["type"] != (i == 1 ? 14 : 3)) return false;
    if (i == 1) {
      if (rows[i]["addr"] != "lpanel.geiger.rate_sample" && rows[i]["addr"] != "lcounter-39.rate") return false;
    } else if (rows[i]["addr"] != (i ? "lads1115-48.2" : "lads1115-48.3")) return false;
    JsonVariantConst param = rows[i]["param"];
    if (param.is<const char*>()) {
      if (deserializeJson(saved, param.as<const char*>())) return false;
      param = saved.as<JsonVariantConst>();
    }
    if (param["addr_out"] != old[i] && param["addr_out"] != current[i]) return false;
  }
  return true;
}
#endif

inline const char *canonical(const char *source, bool filterAliases = false) {
  source = LocalAddress::canonicalAlias(source);
#ifndef WATHER_FILTER_SIGNAL_MIGRATION
  (void)filterAliases;
#endif
#ifdef PANEL_SIGNAL_MIGRATION
  if (!panelAliases || (!panelChannel2 && !strcmp(source, "lpanel.pressure_ch2"))) return source;
  static const struct { const char *from; const char *to; } names[] = {
    {"lpanel.pressure", "lrewriter-0-3:id=0"},
    {"lpanel.geiger.radiation", "lrewriter-0-14:id=1"},
    {"lpanel.pressure_ch2", "lrewriter-0-3:id=2"},
    {"lpanel.water.in_ppm", "lcounter-35.rate_raw"},
    {"lpanel.water.hygienic_shower_ppm", "lcounter-36.rate_raw"},
    {"lpanel.geiger.rate_sample", "lcounter-39.rate"}
  };
  for (const auto &name : names)
    if (!strcmp(source, name.from)) return name.to;
#endif
#ifdef WATHER_FILTER_SIGNAL_MIGRATION
  if (filterAliases) {
    static const struct { const char *from; const char *to; } names[] = {
      {"ltds_in", "lrewriter-0-12:id=1"},
      {"ltds_in_filtered", "lrewriter-0-14:id=2"},
      {"ltds_out", "lrewriter-0-12:id=3"},
      {"ltds_out_filtered", "lrewriter-0-14:id=4"},
      {"lcounter", "lrewriter-0-10:id=5.val"},
      {"lcounter_k", "lrewriter-0-9:id=6.ch_0"},
      {"lcounter_in", "lrewriter-0-9:id=6.ch_1"},
      {"lcounter_out_dark", "lrewriter-0-9:id=6.ch_2"},
      {"lcounter_out_clean", "lrewriter-0-9:id=6.ch_3"},
      {"ltds__in", "lrewriter-0-9:id=6.ch_4"},
      {"ltds__out", "lrewriter-0-9:id=6.ch_5"},
      {"ltemp_in", "lrewriter-0-9:id=6.ch_6"},
      {"lcounter-23.reacalc_dif", "lrewriter-0-9:id=6.ch_7"},
      {"lcounter-18.reacalc_dif", "lrewriter-0-9:id=6.ch_8"}
    };
    for (const auto &name : names)
      if (!strcmp(source, name.from)) return name.to;
  }
#endif
  return source;
}

inline bool append(String &out, const char *p, size_t n) {
  if (!n) return true;
  size_t before = out.length();
#ifdef ARDUINO
  if (!out.concat(p, n)) return false;
#else
  for (size_t i = 0; i < n; ++i) out += p[i];
#endif
  return out.length() == before + n;
}

inline bool number(String &out, uint32_t value) {
  char buf[12];
  int n = snprintf(buf, sizeof(buf), "%lu", (unsigned long)value);
  return n > 0 && append(out, buf, n);
}

inline bool pack(String &out, const String &value, bool raw = false) {
  SignalAddress code;
  if (!(raw ? code.setRaw(value) : code.set(value))) return false;
  if (!code.packedSize())
    return append(out, "[-701,", 6) && number(out, code.localId()) && append(out, "]", 1);
  if (!append(out, "[-702,", 6) || !number(out, code.packedSize())) return false;
  const uint8_t *data = code.packedData();
  for (size_t i = 0; i < code.packedSize(); i += 4) {
    uint32_t word = 0;
    for (unsigned j = 0; j < 4 && i + j < code.packedSize(); ++j)
      word |= uint32_t(data[i + j]) << (8 * j);
    if (!append(out, ",", 1) || !number(out, word)) return false;
  }
  return append(out, "]", 1);
}

inline bool take(const char *&p, uint32_t &value) {
  if (*p < '0' || *p > '9') return false;
  value = 0;
  do {
    unsigned digit = *p++ - '0';
    if (value > (UINT32_MAX - digit) / 10) return false;
    value = value * 10 + digit;
  } while (*p >= '0' && *p <= '9');
  return true;
}

inline bool unpack(const char *&p, String &value) {
  bool local = p[4] == '1';
  p += 6;
  uint32_t n;
  if (!take(p, n)) return false;
  if (local) {
    char text[40];
    if (*p++ != ']' || !n || !LocalAddress::addressToLocal(n, text, sizeof(text)) ||
        LocalAddress::parseLocal(text, true) != n) return false;
    return append(value, text, strlen(text));
  }
  if (n < 4 || n > 114690 || n > strlen(p) * 2) return false;
  uint8_t *data = new (std::nothrow) uint8_t[n];
  if (!data) return false;
  bool ok = true;
  for (size_t i = 0; i < n && ok; i += 4) {
    uint32_t word;
    if (*p++ != ',' || !take(p, word)) { ok = false; break; }
    for (unsigned j = 0; j < 4 && i + j < n; ++j) {
      data[i + j] = uint8_t(word);
      word >>= 8;
    }
    if (word) ok = false;
  }
  SignalAddress address;
  ok = ok && *p++ == ']' && address.loadPacked(data, n);
  delete[] data;
  if (!ok) return false;
  value = address.text();
  return value.length() == address.length() && !memchr(value.c_str(), 0, value.length());
}

inline bool quoted(String &out, const String &value) {
  if (!append(out, "\"", 1)) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    char c = value[i];
    if ((unsigned char)c < 32) {
      char escape[7];
      if (snprintf(escape, sizeof(escape), "\\u%04x", unsigned((unsigned char)c)) != 6 ||
          !append(out, escape, 6)) return false;
      continue;
    }
    if ((c == '"' || c == '\\') && !append(out, "\\", 1)) return false;
    if (!append(out, &c, 1)) return false;
  }
  return append(out, "\"", 1);
}

inline bool transform(const String &in, String &out, bool encode, bool nested = false, bool filterAliases = false) {
  if (&in == &out || !in.length() || memchr(in.c_str(), 0, in.length())) return false;
  out = "";
  out.reserve(in.length());
  Field stack[16] = {}, active = Other;
  unsigned depth = 0;
  const char *p = in.c_str(), *start = p;
  while (*p) {
    if (active == Address || active == Operand || active == RawAddress) {
      if (!strncmp(p, "[-701,", 6) || !strncmp(p, "[-702,", 6)) {
        if (!append(out, start, p - start)) return false;
        String value;
        if (!unpack(p, value)) return false;
        const char *name = active == RawAddress ? value.c_str() : canonical(value.c_str(), filterAliases);
        String resolved(name);
        if (resolved.length() != strlen(name) || (encode ? !pack(out, resolved, active == RawAddress) : !quoted(out, resolved))) return false;
        start = p;
        continue;
      }
    }
    if (*p == '[' || *p == '{') {
      if (depth == 16) return false;
      stack[depth++] = *p == '[' ? active : Other;
      active = stack[depth - 1];
    } else if (*p == ']' || *p == '}' || *p == ',') {
      if (*p != ',') {
        if (!depth) return false;
        --depth;
      }
      active = depth ? stack[depth - 1] : Other;
    } else if (*p == '"') {
      const char *begin = p++;
      while (*p && *p != '"') {
        if (*p == '\\' && *++p == 0) return false;
        ++p;
      }
      if (!*p) return false;
      const char *end = ++p, *q = p;
      while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') ++q;
      size_t n = end - begin - 2;
      if (*q == ':') {
        char key[48];
        active = Other;
        if (memchr(begin + 1, '\\', n)) {
          DynamicJsonDocument decoded(n + 32);
          if (deserializeJson(decoded, begin, n + 2)) return false;
          JsonString name = decoded.as<JsonString>();
          if (!name.c_str() || name.size() != strlen(name.c_str())) return false;
          active = field(name.c_str());
        } else if (n < sizeof(key)) {
          memcpy(key, begin + 1, n);
          key[n] = 0;
          active = field(key);
        }
      } else if (n && active != Other) {
        if (active == Params && nested) continue;
        String value;
        if (!memchr(begin + 1, '\\', n)) {
          if (!append(value, begin + 1, n)) return false;
        } else {
          DynamicJsonDocument unescaped(n + 32);
          if (deserializeJson(unescaped, begin, n + 2)) return false;
          JsonString s = unescaped.as<JsonString>();
          if (!s.c_str() || memchr(s.c_str(), 0, s.size()) || !append(value, s.c_str(), s.size())) return false;
        }
        if (active == Operand && (!value.length() || !strchr("lmne", value[0]))) continue;
        if (active == Params) {
          const char *first = value.c_str();
          while (*first && strchr(" \t\r\n", *first)) ++first;
          if (*first != '{') continue;
          String inner;
          if (!transform(value, inner, encode, true, filterAliases)) return false;
          if (inner == value) continue;
          if (!append(out, start, begin - start) || !quoted(out, inner)) return false;
        } else {
          const char *target = active == RawAddress ? value.c_str() : canonical(value.c_str(), filterAliases);
          if (!encode && target == value.c_str()) continue;
          if (!append(out, start, begin - start)) return false;
          String name(target);
          if (name.length() != strlen(target) || (encode ? !pack(out, name, active == RawAddress) : !quoted(out, name))) return false;
        }
        start = end;
      }
      continue;
    }
    ++p;
  }
  return !depth && append(out, start, p - start);
}

inline bool encode(const String &json, String &out) { return transform(json, out, true); }
inline bool decode(const String &stored, String &out) { return transform(stored, out, false); }

inline bool haConfigPath(const String &path) {
  return path == "/config/ha_discovery.json" || path == "/config/ha_discovery.json.bak";
}

inline bool readRaw(JsonDocument &doc, const String &input) {
  struct Reader {
    const char *p;
    int read() { return *p ? (unsigned char)*p++ : -1; }
  } reader{input.c_str()};
  if (deserializeJson(doc, reader)) return false;
  while (*reader.p && strchr(" \n\r\t", *reader.p)) ++reader.p;
  return reader.p == input.c_str() + input.length();
}

// Legacy offline conversion could pack the external fallback. Recover those
// bytes without applying local migration aliases or packing the topic again.
inline bool decodeHAMqtt(JsonDocument &doc) {
  for (JsonVariant rule : doc["publications"].as<JsonArray>()) {
    JsonVariant mqtt = rule["mqtt"];
    if (!mqtt.is<JsonArray>()) continue;
    String packed, decoded;
    if (serializeJson(mqtt, packed) != measureJson(mqtt) ||
        (strncmp(packed.c_str(), "[-701,", 6) && strncmp(packed.c_str(), "[-702,", 6))) return false;
    const char *p = packed.c_str();
    if (!unpack(p, decoded) || *p || !mqtt.set(decoded)) return false;
  }
  return !doc.overflowed();
}

inline bool normalizeHA(JsonDocument &doc) {
  return HA_PublicationAddress::normalizeConfig(doc) && decodeHAMqtt(doc);
}

inline bool readHA(JsonDocument &doc, const String &stored) {
  return readRaw(doc, stored) && normalizeHA(doc);
}

inline bool read(JsonDocument &doc, const String &stored, bool filterAliases = false) {
  String json;
  const String *input = &stored;
  if (strstr(stored.c_str(), "[-70") || strstr(stored.c_str(), "lBOILER_TRANSPORT.") ||
      strstr(stored.c_str(), "lrfh.") || strstr(stored.c_str(), "llog_send") ||
      strstr(stored.c_str(), "ltac_send") || strstr(stored.c_str(), "lkws306l_send")
#ifdef PANEL_SIGNAL_MIGRATION
      || strstr(stored.c_str(), "lpanel.") || strchr(stored.c_str(), '\\')
#endif
#ifdef WATHER_FILTER_SIGNAL_MIGRATION
      || filterAliases
#endif
  ) {
    if (!transform(stored, json, false, false, filterAliases)) return false;
    input = &json;
  }
  return readRaw(doc, *input);
}
inline bool read(JsonDocument &doc, String &stored, bool filterAliases = false) {
  return read(doc, static_cast<const String &>(stored), filterAliases);
}

template<class Input> bool read(JsonDocument &doc, Input &file, bool ha = false) {
  String stored;
  char buffer[128];
  size_t remaining = file.size();
  stored.reserve(remaining);
  while (remaining) {
    size_t count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
    if (file.readBytes(buffer, count) != count || !append(stored, buffer, count)) return false;
    remaining -= count;
  }
  return ha ? readHA(doc, stored) : read(doc, stored);
}

inline bool prepare(JsonDocument &doc, String &out, bool ha = false) {
  if (ha) {
    out = "";
    return normalizeHA(doc) && serializeJson(doc, out) == measureJson(doc) && out.length() == measureJson(doc);
  }
  String json;
  return !doc.overflowed() && serializeJson(doc, json) == measureJson(doc) &&
         json.length() == measureJson(doc) && encode(json, out);
}

template<class Output> size_t write(JsonDocument &doc, Output &file) {
  String out;
  if (!prepare(doc, out)) return 0;
  return file.write((const uint8_t *)out.c_str(), out.length()) == out.length() ? out.length() : 0;
}
}
