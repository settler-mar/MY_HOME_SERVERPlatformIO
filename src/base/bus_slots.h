#pragma once
#include <stdint.h>

namespace LocalAddress {
// Номер devN остаётся прежним при смене физического адреса.
struct BusSlots {
  uint8_t names[16] = {};

  int find(unsigned name) const {
    if (name && name < 255)
      for (unsigned i = 0; i < sizeof(names); ++i)
        if (__atomic_load_n(names + i, __ATOMIC_RELAXED) == name) return i;
    return -1;
  }

  bool allows(unsigned address, int slot) const {
    const int owner = find(address);
    return owner < 0 || owner == slot;
  }

  int add(unsigned name) {
    if (!name || name >= 255 || find(name) >= 0) return -1;
    for (unsigned i = 0; i < sizeof(names); ++i)
      if (!names[i]) {
        __atomic_store_n(names + i, uint8_t(name), __ATOMIC_RELAXED);
        return i;
      }
    return -1;
  }

  unsigned available() const {
    unsigned count = 0;
    for (uint8_t name : names)
      if (!name) ++count;
    return count;
  }
};

static BusSlots busSlots;
}
