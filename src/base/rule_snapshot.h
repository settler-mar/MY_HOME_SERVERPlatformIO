#pragma once

// Страницы одного правила идут подряд. Храним номера правил и поля текущего правила.
struct RuleSnapshot {
  uint8_t rules[32] = {};
  uint8_t fields[9] = {};
  unsigned current = 256;
  unsigned type = 0;

  bool add(const char *code) {
    if (!code || strncmp(code, "rewriter-0-", 11)) return false;
    const char *p = code + 11;
    unsigned kind, slot, field;
    if (!LocalAddress::number(p, kind) || !kind || kind > 16 || strncmp(p, ":id=", 4)) return false;
    p += 4;
    if (!LocalAddress::number(p, slot)) return false;
    if (slot != current) {
      const uint8_t mask = 1U << (slot & 7);
      if (rules[slot >> 3] & mask) return false;
      rules[slot >> 3] |= mask;
      current = slot;
      type = kind;
      memset(fields, 0, sizeof(fields));
    }
    if (type != kind) return false;
    if (!strncmp(p, ".ch_", 4)) {
      p += 4;
      if (kind != 9 || !LocalAddress::number(p, field) || field > 63 || *p) return false;
    } else {
      static const char *const names[] = {"", ".st", ".val", ".left", ".right", ".valid", ".u", ".r"};
      field = 64;
      while (field < 72 && strcmp(p, names[field - 64])) field++;
      if (field == 72) return false;
    }
    const uint8_t mask = 1U << (field & 7);
    if (fields[field >> 3] & mask) return false;
    fields[field >> 3] |= mask;
    return true;
  }

  bool check(JsonVariantConst value) {
    if (value.is<JsonObjectConst>()) {
      JsonObjectConst object = value.as<JsonObjectConst>();
      if (object.containsKey("code") && !add(object["code"].as<const char*>())) return false;
      for (JsonPairConst item : object)
        if (!check(item.value())) return false;
    } else if (value.is<JsonArrayConst>()) {
      for (JsonVariantConst item : value.as<JsonArrayConst>())
        if (!check(item)) return false;
    }
    return true;
  }
};
