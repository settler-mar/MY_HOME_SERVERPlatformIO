#pragma once
#include <stdint.h>
#include <utility>
#include "signal_address.h"

#ifdef LOCAL_ADDRESS_ID
inline uint32_t localRouteId(const String &text, bool prefixed = true) {
  if (!text.length() || memchr(text.c_str(), 0, text.length())) return 0;
  return prefixed ? LocalAddress::parseLocal(text.c_str(), true) : LocalAddress::parseAddress(text.c_str(), true);
}
#else
inline uint32_t localRouteId(const String &, bool = true) { return 0; }
#endif

class LocalRoute {
  SignalAddress address;
public:
  uint32_t localId() const { return address.localId(); }

  bool set(const SignalAddress &value) {
    if (address.tryCopy(value)) return true;
    address.clear();
    return false;
  }

  bool matches(const SignalAddress &value) const {
    if (address.localId() == value.localId()) return address.matches(value);
    if (address.localId() && value.localId()) return false;
    return address.matches(value.text());
  }
  bool set(uint32_t key, const String &value, bool prefixed = true) {
#ifdef LOCAL_ADDRESS_ID
#ifdef COMPARE_LOCAL_ADDRESS
    const uint32_t actual = localRouteId(value, prefixed);
    if (key != actual) __atomic_add_fetch(&localAddressMismatches, 1U, __ATOMIC_RELAXED);
    key = actual;
#else
    (void)prefixed;
#endif
    if (key ? address.setKnownId(key) : address.setUnresolved(value)) return true;
#else
    (void)key;
    if (address.set(value, prefixed)) return true;
#endif
    address.clear();
    return false;
  }
  bool matches(uint32_t key, const String &value, bool prefixed = true) const {
#ifdef LOCAL_ADDRESS_ID
    if (address.localId()) {
#ifdef COMPARE_LOCAL_ADDRESS
      if (!prefixed) {
        const bool same = address.localId() == key;
        const bool previous = address.code() == value;
        if (same != previous) __atomic_add_fetch(&localAddressMismatches, 1U, __ATOMIC_RELAXED);
        return previous;
      }
      return address.matches(key, value);
#else
      return address.matches(key);
#endif
    }
#endif
    if (!prefixed && address.localId())
      return LocalAddress::parseAddress(value.c_str(), true) == address.localId();
    return address.matches(value);
  }
  String take() {
    String result = address.text();
    address.clear();
    return result;
  }
};
