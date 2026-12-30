"""Проверка постоянных портов и обратного преобразования ID без платы."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TEST = r"""
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
#define ADS1115_ADDR {0x48}
#define ADS1115_MODE {1}
using String = std::string;
#include "signal_address.h"
using namespace LocalAddress;
static std::set<uint32_t> ids;

static void check(const String &code, unsigned owner, unsigned kind) {
  const String name = "l" + code;
  const SignalAddress a(name);
  const uint32_t id = a.localId();
  if (!id || (id >> 26) != owner || (id & 255) != kind)
    fprintf(stderr, "Invalid port: %s, ID %lu\n", name.c_str(), (unsigned long)id);
  assert(id && (id >> 26) == owner && (id & 255) == kind);
  assert(a.matches(name) && a.text() == name && !a.packedSize());
  assert(ids.insert(id).second);
  char shortName[4];
  assert(!addressToLocal(id, shortName, sizeof(shortName)));
}

int main() {
  char code[64];
  for (const auto &family : families) {
    for (unsigned slot = 0; slot < (family.index == Fixed ? 1 : 256); ++slot) {
      for (unsigned i = 0; i < family.count; ++i) {
        auto field = family.fields[i];
        String index;
        if (family.index == HexByte) {
          snprintf(code, sizeof(code), "%02x", slot);
          index = code;
        } else if (family.index == Decimal) index = std::to_string(slot);
        check(family.prefix + index + field.name, family.owner, field.kind);
      }
    }
  }
  for (unsigned bank = 0x20; bank <= 0x27; ++bank) {
    for (unsigned pin = 0; pin < 16; ++pin) {
      snprintf(code, sizeof(code), "gpio-%02x.%u", bank, pin);
      check(code, 29, 7);
    }
  }
  for (unsigned address = 64; address <= 67; ++address)
    for (unsigned channel = 0; channel < 3; ++channel)
      for (const auto &field : inaChannels) {
        snprintf(code, sizeof(code), "ina3221.ch%u.%u%s", address, channel, field.name);
        check(code, 30, field.kind);
      }
  for (unsigned row = 0; row < 256; ++row)
    for (const auto &field : inaOutputs) {
      snprintf(code, sizeof(code), "ina3221.out.%u%s", row, field.name);
      check(code, 30, field.kind);
    }
  for (unsigned group = 0; group < 256; ++group)
    for (unsigned row = 0; row < 256; ++row) {
      snprintf(code, sizeof(code), "modes-%u.val.%u", group, row);
      check(code, 34, 12);
      assert(parseAddress(code) == makeAddress(34, 1 + (row >> 6), group, row & 63, 12));
    }
  assert(!parseAddress("ina3221.ch0.0.current"));
  assert(!parseAddress("ina3221.ch64.3.voltage"));
  assert(!parseAddress("ina3221.ch68.0.shunt"));
  assert(!parseAddress("ina3221.out.256.balance"));
  assert(!parseAddress("modes-0.val.256"));
  assert(!addressToCode(makeAddress(34,5,0,0,12),code,sizeof(code)));
  assert(!addressToCode(makeAddress(30,1,0,1,2),code,sizeof(code)));
  for (unsigned n = 0; n < 16; ++n) {
    const String name = "watchdog-" + std::to_string(n);
    check(name + ".out", 6, 7);
    check(name + ".cnt", 6, 45);
    for (unsigned j = 0; j < 30; ++j) check(name + ".st_" + std::to_string(j), 6, 7);
  }
  for (unsigned owner = 56; owner <= 59; ++owner) assert(!makeAddress(owner,0,0,0,1));
  check("tac11xx.send", 47, 143);
  check("kws306l.send", 48, 143);
  assert(!addressToCode(0xe3000000U, code, sizeof(code)));
  for (unsigned role = 0; role < 16; ++role) {
    if (role == 3) continue;
    for (unsigned value : {0U,0x010203U,0xffffffU}) {
      uint32_t id = 0xe0000000U | (role << 24) | value;
      assert(addressToCode(id, code, sizeof(code)));
      assert(parseAddress(code) == id);
      check(code, id >> 26, value & 255);
    }
  }
  assert(parseAddress("ds_temp.1:2:3") == 0xe0010203U);
  assert(parseAddress("ds_d.1:2:3.7") == 0xeb010203U);
  assert(parseAddress("ds_analog.1:2:3.3") == 0xef010203U);
  check("gpio.0",29,7);
  for (unsigned i = 0; i < 4; ++i) {
    check("ads1115-48." + std::to_string(i),26,2);
    check("ads1115-48.adc." + std::to_string(i),26,83);
  }
  check("ads1115-48.u.0",26,2);
  check("ads1115-48.r.0",26,107);
  check("analog-34",7,2);
  check("counter-23.reacalc",9,82);
  for (const char *name : {"gpio-20.16","gpio-20.01","gpio-020.1","gpio-28.0","clock.time.", "clock",
                           "PID-01.temp_sr","PID-256.relay","PID-1.unknown","bh1750-5C","bh1750-0",
                           "ads1115-48.adc.4","ads1115-48.u.03","ds_temp.0:0:0.0","ds_d.1:2:3.8",
                           "ds_analog.1:2:3.4","ds_d.01:2:3","ds_temp.1:2","ds_temp.256:2:3",
                           "ds_temp.1:2:3x","ds_d.1:2:3.00","watchdog-16.st_0","watchdog-1.st_30",
                           "watchdog-01.st_1","watchdog-0.st_0.x","floor_heating.z0.online"})
    assert(!parseAddress(name));
  printf("Проверено уникальных ID: %zu\n", ids.size());
}
"""

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'ports'
        subprocess.run(['g++', '-std=c++11', '-Wall', '-Wextra', '-Werror', '-I', ROOT / 'src/base',
                        '-x', 'c++', '-', '-o', exe], input=TEST, text=True, check=True)
        subprocess.run([exe], check=True)
