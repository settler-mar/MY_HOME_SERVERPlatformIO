"""Проверка всех числовых адресов ReSender на ПК без сети и плат."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

TEST = r'''
#include "local_address.h"
#include <cassert>
using namespace LocalAddress;

static void check(unsigned group, unsigned slot, unsigned type, const char *suffix,
                  unsigned role, unsigned kind) {
  char text[40], out[40];
  int n = snprintf(text, sizeof(text), "lrewriter-%u-%u:id=%u%s", group, type, slot, suffix);
  uint32_t expected = (uint32_t(36) << 26) | (group << 22) | (slot << 14) | (role << 8) | kind;
  assert(parseLocal(text) == expected);
  assert(parseAddress(text + 1) == expected);
  assert(addressToLocal(expected, out, n + 1) && !strcmp(out, text));
  assert(addressToCode(expected, out, n) && !strcmp(out, text + 1));
  assert(!addressToLocal(expected, out, n) && !out[0]);
}

int main() {
  const unsigned types[] = {9,9,10,10,10,11,11,11,12};
  const char *suffixes[] = {".st",".val",".left",".right",".val",".u",".r",".valid",".u"};
  for (unsigned group = 0; group < 16; ++group) {
    for (unsigned slot = 0; slot < 256; ++slot) {
      for (unsigned type = 1; type <= 16; ++type)
        check(group, slot, type, "", type, 81);
      for (unsigned i = 0; i < 9; ++i)
        check(group, slot, types[i], suffixes[i], 17 + i, 81);
      for (unsigned channel = 0; channel < 64; ++channel) {
        char suffix[8];
        snprintf(suffix, sizeof(suffix), ".ch_%u", channel);
        check(group, slot, 9, suffix, channel, 12);
      }
    }
  }
  const char *bad[] = {
    "16-9:id=0", "0-0:id=0", "0-17:id=0", "0-1:id=256", "00-1:id=0",
    "0-01:id=0", "0-1:id=00", "0-9:id=0.ch_01", "0-9:id=0.ch_64",
    "0-9:id=0.ch_", "0-9:id=0.ch_0x", "0-9:id=0.left", "0-10:id=0.ch_1",
    "0-11:id=0.val", "0-12:id=0.valid", "0-12:id=0.r", "0-1:id=0.",
    "0-1:id=", "0-1:id=-1", "0-1:ID=1", "0-1:id=1 "
  };
  char text[40];
  for (const auto *tail : bad) {
    snprintf(text, sizeof(text), "rewriter-%s", tail);
    assert(!parseAddress(text));
  }
  assert(!parseLocal("mrewriter-0-3:id=0"));
  for (unsigned role = 0; role < 64; ++role)
    if (!role || role > 25)
      assert(!addressToCode(makeAddress(36, 0, 0, role, 81), text, sizeof(text)) && !text[0]);
}
'''


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'rule_address'
        subprocess.run(['g++', '-std=c++11', '-Wall', '-Werror', '-I',
                        ROOT / 'src/base', '-x', 'c++', '-', '-o', exe],
                       input=TEST, text=True, check=True)
        subprocess.run([exe], check=True, timeout=15)
    print('ReSender: 364544 адреса проверены')
