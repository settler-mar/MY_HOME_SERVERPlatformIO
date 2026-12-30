// Optional state for a binary output or one confirmed step of a sequence.
struct RSControl {
  uint32_t minOn, minOff, maxOn, changed = 0;
  uint32_t wait, timeout;
  byte limit, count = 0;
  bool on = false, stop = false, tripped = false, waiting = false, confirmed = false;
  std::unique_ptr<uint32_t[]> starts;
  SignalAddress feedback, next, error;
  String expected, nextValue;

  static bool valid(JsonDocument &r, byte type) {
    for (const char *key : {"disabled", "fresh_ms", "min_on_ms", "min_off_ms", "max_on_ms",
                            "starts_hour", "wait_ms", "timeout_ms"})
      if (r.containsKey(key) && (!r[key].is<int>() || r[key].as<int>() < 0))
        return false;
    if ((r["disabled"] | 0) > 1 || (r["starts_hour"] | 0) > 16 ||
        ((r["fresh_ms"] | 0) && (type != 16 || (r["delay"] | 0))))
      return false;
    const bool guard = (r["min_on_ms"] | 0) || (r["min_off_ms"] | 0) ||
                       (r["max_on_ms"] | 0) || (r["starts_hour"] | 0);
    const bool step = (r["wait_ms"] | 0) || (r["timeout_ms"] | 0) ||
                      r["feedback"].as<JsonString>().size() || r["next_addr"].as<JsonString>().size() ||
                      r["error_addr"].as<JsonString>().size();
    if (!guard && !step)
      return true;
    if (type != 1 || (guard && step) || (r["delay"] | 0) || !r["addr_out"].as<JsonString>().size())
      return false;
    if (guard)
      return !(r["max_on_ms"] | 0) || (r["max_on_ms"] | 0) >= (r["min_on_ms"] | 0);
    for (const char *key : {"feedback", "next_addr", "error_addr"}) {
      JsonString s = r[key].as<JsonString>();
      if (!s.size() && strcmp(key, "next_addr"))
        continue;
      if (s.size() < 2 || !strchr(!strcmp(key, "feedback") ? "lm" : "lmne", s.c_str()[0]))
        return false;
      if (strcmp(key, "feedback") && !strncmp(s.c_str(), "lrewriter-", 10))
        return false;
      for (size_t i = 0; i < s.size(); ++i)
        if ((unsigned char)s.c_str()[i] <= ' ')
          return false;
    }
    bool ack = r["feedback"].as<JsonString>().size();
    if (ack && r["feedback"] == r["addr_out"]) return false;
    return r["next_value"].as<JsonString>().size() &&
           (ack ? (r["timeout_ms"] | 0) && r["expected"].as<JsonString>().size() :
                  (r["wait_ms"] | 0) && !(r["timeout_ms"] | 0));
  }

  static bool prepare(JsonDocument &r, std::unique_ptr<RSControl> &dest) {
    if (!(r["min_on_ms"] | 0) && !(r["min_off_ms"] | 0) && !(r["max_on_ms"] | 0) &&
        !(r["starts_hour"] | 0) && !(r["wait_ms"] | 0) && !(r["timeout_ms"] | 0))
      return true;
    dest.reset(new (std::nothrow) RSControl);
    if (!dest)
      return false;
    RSControl &c = *dest;
    c.changed = millis();
    c.minOn = r["min_on_ms"] | 0;
    c.minOff = r["min_off_ms"] | 0;
    c.maxOn = r["max_on_ms"] | 0;
    c.limit = r["starts_hour"] | 0;
    if (c.limit) {
      c.starts.reset(new (std::nothrow) uint32_t[c.limit]);
      if (!c.starts)
        return false;
    }
    c.wait = r["wait_ms"] | 0;
    c.timeout = r["timeout_ms"] | 0;
    c.feedback.set(r["feedback"] | "");
    c.expected = r["expected"] | "";
    c.next.set(r["next_addr"] | "");
    c.nextValue = r["next_value"] | "";
    c.error.set(r["error_addr"] | "");
    return c.feedback.matches(r["feedback"] | "") && c.expected == (r["expected"] | "") &&
           c.next.matches(r["next_addr"] | "") && c.nextValue == (r["next_value"] | "") &&
           c.error.matches(r["error_addr"] | "");
  }

  void save(JsonDocument &r) {
    if (minOn) r["min_on_ms"] = minOn;
    if (minOff) r["min_off_ms"] = minOff;
    if (maxOn) r["max_on_ms"] = maxOn;
    if (limit) r["starts_hour"] = limit;
    if (wait) r["wait_ms"] = wait;
    if (timeout) r["timeout_ms"] = timeout;
    if (!feedback.empty()) r["feedback"] = feedback.text();
    if (expected.length()) r["expected"] = expected;
    if (!next.empty()) r["next_addr"] = next.text();
    if (nextValue.length()) r["next_value"] = nextValue;
    if (!error.empty()) r["error_addr"] = error.text();
  }

  bool tick(uint32_t now) {
    if (waiting) {
      if (!confirmed && now - changed >= timeout) {
        waiting = false;
        if (!error.empty()) pub_signal_t(error, "255");
      } else if (confirmed && now - changed >= wait) {
        waiting = false;
        pub_signal_t(next, nextValue);
      }
    }
    while (count && now - starts[0] >= 3600000UL) {
      --count;
      memmove(starts.get(), starts.get() + 1, count * sizeof(uint32_t));
    }
    if (!on) return false;
    const bool forced = maxOn && now - changed >= maxOn;
    if (forced || (stop && now - changed >= minOn)) {
      tripped = forced && !stop;
      on = stop = false;
      changed = now;
      return true;
    }
    return false;
  }

  bool accept(const String &value, uint32_t now) {
    if (!next.empty()) {
      if (waiting) return false;
      waiting = true;
      confirmed = !timeout;
      changed = now;
      return true;
    }
    char *end;
    const float number = strtof(value.c_str(), &end);
    if (end == value.c_str() || *end || !std::isfinite(number)) return false;
    if (!number) {
      tripped = false;
      if (!on) return true;
      if (now - changed < minOn) {
        stop = true;
        return false;
      }
      on = stop = false;
    } else {
      stop = false;
      if (on || tripped || now - changed < minOff || (limit && count >= limit))
        return false;
      if (limit) starts[count++] = now;
      on = true;
    }
    changed = now;
    return true;
  }
};
