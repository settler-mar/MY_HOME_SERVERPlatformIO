#pragma once

namespace ButtonSettings {
  constexpr byte maxButtons = 3;
  constexpr byte maxFields = 5;

  struct Field {
    const char* key;
    byte& value;
    byte max;
  };

  struct Rows {
    SignalAddress addr[maxButtons];
    String off[maxButtons];
    byte count = 0;
  };

  inline bool number(const String& text, byte max, byte& value) {
    if (!text.length() || text.length() > 3) return false;
    unsigned n = 0;
    for (size_t i = 0; i < text.length(); i++) {
      if (text[i] < '0' || text[i] > '9') return false;
      n = n * 10 + text[i] - '0';
    }
    if (n > max) return false;
    value = n;
    return true;
  }

  inline bool readAddress(JsonVariantConst value, SignalAddress& addr) {
    JsonString text = value.as<JsonString>();
    return !text.isNull() && strlen(text.c_str()) == text.size() && addr.set(text.c_str());
  }

  inline bool readText(JsonVariantConst value, String& out) {
    JsonString text = value.as<JsonString>();
    if (!text.isNull()) {
      if (strlen(text.c_str()) != text.size()) return false;
      out = text.c_str();
      return out.length() == text.size();
    }
    if (!value.is<float>() && !value.is<bool>()) return false;
    out = value.as<String>();
    return out.length() != 0;
  }

  inline void applyRows(Rows& next, SignalAddress* addr, String* off, byte& count) {
    for (byte i = 0; i < maxButtons; i++) {
      addr[i] = std::move(next.addr[i]);
      off[i] = std::move(next.off[i]);
    }
    count = next.count;
  }

  inline bool load(const String& path, SignalAddress& route, SignalAddress* addr,
                   String* off, byte& count, Field* fields, byte size, bool& recovered) {
    DynamicJsonDocument root(1024);
    if (!loadJsonFile(path, root, &recovered))
      return !FileFS.exists(path) && !FileFS.exists(path + ".bak");
    if (!root.is<JsonObject>() || root.overflowed()) return false;

    SignalAddress nextRoute;
    if (root.containsKey("addr_out")) {
      if (!readAddress(root["addr_out"], nextRoute)) return false;
    } else if (!nextRoute.tryCopy(route)) return false;

    byte values[maxFields];
    for (byte i = 0; i < size; i++) {
      values[i] = fields[i].value;
      if (!root.containsKey(fields[i].key)) continue;
      String text;
      if (!readText(root[fields[i].key], text) ||
          !number(text, fields[i].max, values[i])) return false;
    }

    Rows next;
    if (root.containsKey("buttons")) {
      JsonArrayConst rows = root["buttons"].as<JsonArrayConst>();
      if (rows.isNull() || rows.size() > maxButtons) return false;
      for (JsonVariantConst row : rows) {
        if (!row.is<JsonObjectConst>()) return false;
        byte i = next.count++;
        if (row.containsKey("addr") && !readAddress(row["addr"], next.addr[i])) return false;
        if (row.containsKey("off") && !readText(row["off"], next.off[i])) return false;
      }
    }

    route = std::move(nextRoute);
    for (byte i = 0; i < size; i++) fields[i].value = values[i];
    applyRows(next, addr, off, count);
    return true;
  }

  inline bool page(const String& baseJson, const String& url, const String& name) {
    DynamicJsonDocument root(3042);
    if (!loadJsonFile(baseJson, root) || !root.is<JsonObject>()) return false;
    root["title"] = name;
    root["url"] = "/" + url;
    return saveJsonFileAtomic("/pages/" + url + ".json", root, StoragePages);
  }

  inline bool response(const SignalAddress& route, const SignalAddress* addr, const String* off,
                       byte count, Field* fields, byte size, const byte* values, bool changed,
                       String& out) {
    DynamicJsonDocument root(1536);
    String text = route.text();
    if (text.length() != route.length() || !root["addr_out"].set(text)) return false;
    for (byte i = 0; i < size; i++) root[fields[i].key] = values[i];
    JsonArray inputs = root.createNestedArray("input");
    JsonArray offs = root.createNestedArray("input_off_st");
    for (byte i = 0; i < count; i++) {
      text = addr[i].text();
      if (text.length() != addr[i].length() || !inputs.add(text) || !offs.add(off[i])) return false;
    }
    if (changed) root["msg"] = "Data updated.";
    size_t expected = root.overflowed() ? 0 : measureJson(root);
    return expected && serializeJson(root, out) == expected && out.length() == expected;
  }

  inline bool save(const String& path, const SignalAddress& route, const SignalAddress* addr,
                   const String* off, byte count, Field* fields, byte size, const byte* values,
                   bool recovered) {
    DynamicJsonDocument root(1024);
    String text = route.text();
    if (text.length() != route.length() || !root["addr_out"].set(text)) return false;
    for (byte i = 0; i < size; i++) root[fields[i].key] = values[i];
    JsonArray rows = root.createNestedArray("buttons");
    for (byte i = 0; i < count; i++) {
      JsonObject row = rows.createNestedObject();
      text = addr[i].text();
      if (text.length() != addr[i].length() || !row["addr"].set(text) || !row["off"].set(off[i])) return false;
    }
    // The stored JSON must fit the same budget after a restart.
    // Static keys in the writer do not consume space in the JSON pool.
    String packed;
    if (!SignalStore::prepare(root, packed)) return false;
    root.clear();
    if (!SignalStore::read(root, packed)) return false;
    return saveJsonFileAtomic(path, root, StorageOther, recovered);
  }

  inline int request(const String& path, const SignalAddress& route, SignalAddress* addr,
                     String* off, byte& count, Field* fields, byte size, bool& recovered,
                     bool invalid, String& out, bool& changed) {
    if (invalid) return 409;
    byte values[maxFields];
    for (byte i = 0; i < size; i++) values[i] = fields[i].value;

    Rows next;
    byte offCount = 0;
    bool seen[maxFields] = {};
    bool seenRoute = false;
    if (server.method() == HTTP_POST) {
      if (server.args() > 255) return 400;
      for (int i = 0; i < server.args(); i++) {
        String key = server.argName(i);
        String text = server.arg(i);
        if (key.length() != strlen(key.c_str()) || text.length() != strlen(text.c_str())) return 400;
        if (key == "addr_out") {
          if (seenRoute || !route.matches(text)) return 400;
          seenRoute = true;
        } else if (key == "input" || key == "input[]") {
          if (next.count == maxButtons) return 400;
          if (!next.addr[next.count++].set(text)) return 500;
        } else if (key == "input_off_st" || key == "input_off_st[]") {
          if (offCount == maxButtons) return 400;
          next.off[offCount] = text;
          if (next.off[offCount++].length() != text.length()) return 500;
        } else {
          for (byte j = 0; j < size; j++) {
            if (key != fields[j].key) continue;
            if (seen[j] || !number(text, fields[j].max, values[j])) return 400;
            seen[j] = true;
            changed |= values[j] != fields[j].value;
            break;
          }
        }
      }
    }
    if (next.count != offCount) return 400;
    bool replaceRows = next.count != 0;
    if (replaceRows && next.count == 1 && next.addr[0].empty() && !next.off[0].length())
      next.count = 0;
    if (replaceRows) {
      changed |= count != next.count;
      for (byte i = 0; i < next.count; i++)
        changed |= next.addr[i] != addr[i] || next.off[i] != off[i];
    }

    const SignalAddress* responseAddr = replaceRows ? next.addr : addr;
    const String* responseOff = replaceRows ? next.off : off;
    byte responseCount = replaceRows ? next.count : count;
    if (!response(route, responseAddr, responseOff, responseCount, fields, size, values, changed, out))
      return 500;
    if (changed) {
      if (!save(path, route, responseAddr, responseOff, responseCount, fields, size, values, recovered)) return 500;
      recovered = false;
      for (byte i = 0; i < size; i++) fields[i].value = values[i];
      if (replaceRows) applyRows(next, addr, off, count);
    }
    return 200;
  }
}
