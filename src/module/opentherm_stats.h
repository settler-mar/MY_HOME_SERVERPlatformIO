#ifndef MY_HOME_OPENTHERM_STATS_H
#define MY_HOME_OPENTHERM_STATS_H

#include <stdint.h>

struct OpenThermStats {
  uint64_t total_ms = 0, last_ms = 0, min_ms = 0, max_ms = 0;
  uint32_t starts = 0, cycles = 0, incomplete = 0, short_cycles = 0;
  uint32_t ch_cycles = 0, dhw_cycles = 0, mixed_cycles = 0, unknown_cycles = 0;
  uint16_t min_modulation = 0xffff, max_modulation = 0xffff;
  bool seen = false, burning = false, complete = false;

  bool fresh(uint32_t now) const {
    return seen && now - sample_ms < 10000;
  }

  uint64_t currentMs(uint32_t now) const {
    return burning && fresh(now) ? elapsed_ms + (now - sample_ms) : 0;
  }

  void gap() {
    if (burning) increment(incomplete);
    seen = burning = complete = false;
  }

  void status(uint32_t now, uint8_t flags) {
    if (seen && !fresh(now)) gap();
    const bool on = flags & 8;
    // Accumulate short intervals even when a burn spans a millis() rollover.
    if (burning) elapsed_ms += now - sample_ms;
    if (on && !burning) {
      complete = seen;
      if (complete) increment(starts);
      elapsed_ms = 0;
      modes = 0;
    }
    if (on) {
      const uint8_t mode = flags & 6;
      modes |= mode ? mode : 1;
    } else if (burning) {
      if (complete) finish();
      else increment(incomplete);
      complete = false;
    }
    seen = true;
    burning = on;
    sample_ms = now;
  }

  // The caller checks the age of ID 0 before passing a valid ID 17.
  void modulation(uint16_t raw) {
    if (!burning || raw > 100 * 256) return;
    if (raw < min_modulation) min_modulation = raw;
    if (max_modulation == 0xffff || raw > max_modulation) max_modulation = raw;
  }

private:
  uint64_t elapsed_ms = 0;
  uint32_t sample_ms = 0;
  uint8_t modes = 0;

  static void increment(uint32_t& count) {
    if (count != UINT32_MAX) ++count;
  }

  void finish() {
    if (cycles == UINT32_MAX || UINT64_MAX - total_ms < elapsed_ms) return;
    last_ms = elapsed_ms;
    total_ms += last_ms;
    if (!cycles || last_ms < min_ms) min_ms = last_ms;
    if (last_ms > max_ms) max_ms = last_ms;
    ++cycles;
    if (last_ms < 180000) ++short_cycles;
    if (modes == 2) ++ch_cycles;
    else if (modes == 4) ++dhw_cycles;
    else if ((modes & 6) == 6) ++mixed_cycles;
    else ++unknown_cycles;
  }
};

static_assert(sizeof(OpenThermStats) <= 96, "OpenTherm statistics exceed the RAM budget");

#endif
