#pragma once

// Все номера ниже next уже выданы. Удалённый номер остаётся в резерве.
struct RuleSlots {
  using Channels = RSInterruptsModel::Channels;
  uint16_t next = 0;
  byte used[32] = {};
  bool full = false;

  bool start(const String &group, JsonArrayConst saved, size_t rows, uint16_t previous) {
    if (rows > 256 || group.length() < 10 || group.length() > 11 ||
        group[9] < '0' || group[9] > '9' ||
        group != "rewriter-" + String(atoi(group.c_str() + 9)) || atoi(group.c_str() + 9) > 15)
      return false;
    next = previous;
    if (saved.isNull()) return true;
    if (saved.size() != rows + 4 || !saved[0].is<byte>() || saved[0] != 1 ||
        saved[1] != group || !saved[2].is<uint16_t>() || saved[2] > 256 || !saved[3].is<bool>())
      return false;
    next = saved[2];
    return true;
  }

  static bool samePorts(ReSenderMod *a, ReSenderMod *b) {
    return a->samePorts(*b);
  }

  // Если копия стоит перед исходной строкой, сначала защитить исходное правило.
  bool findOwner(ReSenderMod *rule, ReSenderMod *old, ReSenderMod *&owner) const {
    bool ambiguous = false;
    for (; old; old = old->next()) {
      if (!samePorts(rule, old)) continue;
      const byte key = old->getIndex();
      if (used[key >> 3] & (1U << (key & 7))) continue;
      bool duplicate = false;
      for (auto *r = rule->next(); r && !duplicate; r = r->next()) duplicate = samePorts(r, rule);
      for (auto *r = old->next(); r && !duplicate; r = r->next()) duplicate = samePorts(r, rule);
      if (duplicate || owner || ambiguous) {
        const String params = old->getParams();
        const String edited = rule->getParams();
        if (!params.length() || !edited.length()) return false;
        if (params == edited) {
          owner = old;
          return true;
        }
        bool reserved = false;
        for (auto *r = rule->next(); r && !reserved; r = r->next()) {
          if (!samePorts(r, old)) continue;
          const String other = r->getParams();
          if (!other.length()) return false;
          reserved = params == other;
        }
        if (reserved) continue;
        ambiguous = true;
      }
      owner = old;
    }
    return !ambiguous;
  }

  bool assign(ReSenderMod *rule, ReSenderMod *old, JsonArrayConst entry, bool restore, const byte *requested = nullptr) {
    ReSenderMod *owner = nullptr;
    uint16_t slot = next;
    if (restore) {
      if (!entry[0].is<byte>() || entry[0] >= next ||
          (rule->getType() != 9 && entry.size() != 1))
        return false;
      slot = entry[0];
    } else if (requested) {
      slot = *requested;
      if (slot == next) {
        next++;
      } else {
        owner = old;
        while (owner && owner->getIndex() != slot) owner = owner->next();
        if (!owner || owner->getType() != rule->getType()) return false;
      }
    } else {
      if (!findOwner(rule, old, owner)) return false;
      if (owner) slot = owner->getIndex();
      if (!owner) {
        if (next >= 256) {
          full = true;
          return false;
        }
        ++next;
      }
    }
    const byte mask = 1U << (slot & 7);
    if (used[slot >> 3] & mask) return false;
    used[slot >> 3] |= mask;
    rule->setSlot(slot);
    if (rule->getType() != 9) return true;
    auto *interrupt = static_cast<RSInterruptsModel*>(rule);
    auto *previous = static_cast<RSInterruptsModel*>(owner);
    if (interrupt->prepareChannels(previous, entry)) {
      if (requested && previous) {
        const Channels &a = previous->channels;
        const Channels &b = interrupt->channels;
        if (a.count != b.count || memcmp(a.ids, b.ids, a.count)) return false;
      }
      return true;
    }
    full = !restore;
    return false;
  }

  static bool positional(ReSenderMod *rule, unsigned index) {
    if (rule->getIndex() != index) return false;
    if (rule->getType() != 9) return true;
    const Channels &channels = static_cast<RSInterruptsModel*>(rule)->channels;
    for (byte i = 0; i < channels.count; i++)
      if (channels.ids[i] != i) return false;
    return true;
  }

  // RS1 требует номера по порядку. Оба редактора получают тело без служебной карты.
  static bool editorView(String &raw, ReSenderMod *rules, bool stable = false) {
    unsigned i = 0;
    for (; rules; rules = rules->next(), i++)
      if (!stable && !positional(rules, i)) return false;
    if (strncmp(raw.c_str(), "{\"rs_slots\":[", 13)) return true;
    const char *p = raw.c_str() + 13;
    unsigned depth = 1;
    while (*p && depth) {
      if (*p == '[') ++depth;
      if (*p == ']') --depth;
      ++p;
    }
    if (depth || *p++ != ',') return false;
    const char *flag = strchr(raw.c_str() + 13, ',');
    for (byte n = 0; flag && n < 2; n++) flag = strchr(flag + 1, ',');
    if (!flag) return false;
    if (!strncmp(flag + 1, "true", 4)) {
      raw.remove(1, p - raw.c_str() - 1);
    } else {
      if (strncmp(p, "\"configs\":", 10)) return false;
      raw.remove(0, p - raw.c_str() + 10);
      if (!raw.length()) return false;
      raw.remove(raw.length() - 1);
    }
    return true;
  }

  // Сохраняем карту вместе с правилами. Старый загрузчик читает поле configs.
  static bool encode(String &out, const String &group, const String &raw, ReSenderMod *rules,
                     uint16_t next, ReSenderMod *selected = nullptr, const Channels *edit = nullptr) {
    const char *start = raw.c_str();
    while (*start && strchr(" \n\t\r", *start)) ++start;
    const bool wrapped = *start == '{';
    if (!wrapped && *start != '[') return false;
    size_t bytes = JSON_ARRAY_SIZE(4);
    for (auto *r = rules; r; r = r->next()) {
      bytes += JSON_ARRAY_SIZE(2);
      if (r->getType() == 9)
        bytes += JSON_ARRAY_SIZE(1 + (r == selected && edit ? edit->count :
            static_cast<RSInterruptsModel*>(r)->channels.count));
    }
    DynamicJsonDocument map(bytes);
    JsonArray data = map.to<JsonArray>();
    data.add(1);
    data.add(group.c_str());
    data.add(next);
    data.add(wrapped);
    for (auto *r = rules; r; r = r->next()) {
      JsonArray row = data.createNestedArray();
      row.add(r->getIndex());
      if (r->getType() == 9) {
        const Channels &c = r == selected && edit ? *edit : static_cast<RSInterruptsModel*>(r)->channels;
        row.add(c.next);
        for (byte i = 0; i < c.count; i++) row.add(c.ids[i]);
      }
    }
    if (map.overflowed() || data.isNull()) return false;
    out = "{\"rs_slots\":";
    const size_t expected = 12 + measureJson(map);
    serializeJson(map, out);
    if (out.length() != expected) return false;
    const char *key = wrapped ? "," : ",\"configs\":";
    out += key;
    const char *body = wrapped ? start + 1 : raw.c_str();
    out += body;
    if (!wrapped) out += "}";
    if (out.length() != expected + strlen(key) + strlen(body) + !wrapped) return false;
    DynamicJsonDocument check(10000);
    return !deserializeJson(check, out.c_str()) && check["rs_slots"] == data &&
           check["configs"].is<JsonArray>() && check["configs"].size() + 4 == data.size();
  }
};
