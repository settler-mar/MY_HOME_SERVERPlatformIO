"""Локальная проверка SignalAddress и двоичного блока без сети."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

TEST = r'''
#include <cassert>
#include <string>
#include <vector>
#include <new>
#include <utility>
using String = std::string;
static bool fail;
void *operator new[](size_t n, const std::nothrow_t &) noexcept {
  return fail ? nullptr : ::operator new[](n);
}
#include "signal_address.h"

static void check(const String &s, bool numeric = false) {
  SignalAddress a(s);
  assert(a.length() == s.size() && a.text() == s && a.matches(s) && !a.matches(s + "x"));
  assert(a[s.size()] == 0 && a[SIZE_MAX] == 0);
  if (s.size() <= 256)
    for (size_t i = 0; i < s.size(); ++i) assert(a[i] == s[i]);
  SignalAddress b(a), c(std::move(b)), d;
  assert(!b.length() && c.matches(s));
  b = c;
  b = b;
  d = std::move(c);
  d = std::move(d);
  a.clear();
  assert(a.matches("") && !c.length() && b.matches(s) && d.matches(s));
  if (numeric) {
    assert(d.localId() == LocalAddress::parseLocal(s.c_str(), true) && d.localId());
    assert(!d.packedData() && !d.packedSize());
    return;
  }
  assert(!d.localId());
  assert(a.loadPacked(d.packedData(), d.packedSize()) && a.text() == s);
  assert(a.loadPacked(a.packedData(), a.packedSize()) && a.text() == s);
  if (s.empty() || s.size() > 256) return;
  std::vector<uint8_t> bytes(d.packedData(), d.packedData() + d.packedSize());
  for (size_t i = 0; i < bytes.size(); ++i) {
    if (i) assert(!a.loadPacked(bytes.data(), i));
    bytes[i] ^= 1;
    assert(!a.loadPacked(bytes.data(), bytes.size()));
    bytes[i] ^= 1;
    assert(a.matches(s));
  }
}

int main() {
  check("");
  const auto known = SignalAddress::local(36, 0, 0, 3, 81);
  assert(known.structured() && !known.oneWire());
  assert(known.module() == 36 && known.instance() == 0 && known.slot() == 0 &&
         known.channel() == 3 && known.kind() == 81 && known.matches(2415919953U));
  SignalAddress wired("lds_temp.1:2:3");
  assert(wired.oneWire() && !wired.structured() && !wired.module() && !wired.kind());
  assert(wired.localId() == 0xe0010203U && !wired.setKnownId(0xe3010203U));
  assert(wired.localId() == 0xe0010203U);
  SignalAddress raw;
  assert(raw.setRaw("lgpio.0") && !raw.localId() && raw.route() == SignalAddress::Route::Unknown);
  assert(raw.matches("lgpio.0") && raw != SignalAddress("lgpio.0"));
  assert(raw.matches(String("lgpio.0"), LocalAddress::parseLocal("lgpio.0", true)) && !raw.localId());
  SignalAddress rawCopy;
  assert(rawCopy.tryCopy(raw) && rawCopy == raw && rawCopy.route() == SignalAddress::Route::Unknown);
  SignalAddress rawUnicode;
  assert(rawUnicode.setRaw("Дом/Вода/+/#") && rawUnicode.text() == "Дом/Вода/+/#");
  check("lrewriter-15-11:id=255.valid", true);
  check("lrewriter-0-9:id=2.ch_0", true);
  check("lgpio.0", true);
  check("lgpio.00");
  check("lpanel.pressure");
  check("mДом/Вода/+/#");
  check("ntest.1");
  check("eabc-012");
  check(String("lgpio.0\0z", 9));
  String bytes;
  for (unsigned i = 0; i < 256; ++i) bytes += char(i);
  check(bytes);
  check(String(65535, char(255)));
  SignalAddress a(String("lmy_485.dev3.open"));
  assert(LocalAddress::busSlots.add(3) == 0);
  assert(LocalAddress::parseLocal(a.text().c_str()));
  check(a.text(), true);
  check("lanalog-34", true);
  check("lanalog-34.adc", true);
  check("lcounter-23.reacalc", true);
  check("lads1115-48.spike_mv", true);
  check("lads1115-48.spike_count", true);
  const char *motorNames[] = {".status", ".gcode", ".axel", ".speed", ".stop", ".brake", ".setpos",
                              ".pos", ".move_to", ".move", ".up", ".down"};
  const unsigned motorKinds[] = {108,109,110,111,53,112,113,114,115,116,117,118};
  for (unsigned slot = 0; slot < 256; ++slot) {
    char prefix[20];
    snprintf(prefix, sizeof(prefix), "lmotorstep%02x", slot);
    for (unsigned i = 0; i < sizeof(motorKinds)/sizeof(*motorKinds); ++i) {
      const String name = String(prefix) + motorNames[i];
      assert(LocalAddress::parseLocal(name.c_str(), true) == LocalAddress::makeAddress(46, 0, slot, 0, motorKinds[i]));
      check(name, true);
    }
  }
  const char *radioNames[] = {"lradio.f", "lradio.v", "lradio.i", "lradio.rds", "lradio.c"};
  for (unsigned i = 0; i < sizeof(radioNames)/sizeof(*radioNames); ++i) {
    assert(LocalAddress::parseLocal(radioNames[i], true) == LocalAddress::makeAddress(25, 0, 0, 0, i + 119));
    check(radioNames[i], true);
  }
  // Два разных вида порта и 16 каналов на каждом адресе платы.
  for (unsigned slot = 0; slot < 256; ++slot) {
    for (unsigned channel = 0; channel < 16; ++channel) {
      char name[32];
      snprintf(name, sizeof(name), "lpca9685-%02x.d.%u", slot, channel);
      assert(LocalAddress::parseLocal(name, true) == LocalAddress::makeAddress(32, 0, slot, channel, 7));
      check(name, true);
      snprintf(name, sizeof(name), "lpca9685-%02x.analog.%u", slot, channel);
      assert(LocalAddress::parseLocal(name, true) == LocalAddress::makeAddress(32, 0, slot, channel, 60));
      check(name, true);
    }
  }
  check("lpca9685-40.d.16");
  check("lpca9685-40.analog.00");
  check("lpca9685-4A.d.0");
  check("lpca9685-40.d");
  check("lpca9685-40.analog.1.extra");
  char invalid[32];
  assert(!LocalAddress::addressToLocal(LocalAddress::makeAddress(32, 0, 0x40, 16, 7), invalid, sizeof(invalid)));
  assert(!LocalAddress::addressToLocal(LocalAddress::makeAddress(32, 1, 0x40, 0, 60), invalid, sizeof(invalid)));
  assert(!LocalAddress::addressToLocal(LocalAddress::makeAddress(32, 0, 0x40, 0, 12), invalid, sizeof(invalid)));
  check("lmotorstep0.pos");
  check("lmotorstep0A.pos");
  check("lmotorstep00.unknown");
  check("lradio0.f");
  check("lradio.unknown");
  assert(LocalAddress::parseLocal("lgpio.0", true) == LocalAddress::makeAddress(29, 0, 0, 0, 7));
  assert(LocalAddress::parseLocal("lrewriter-0-3:id=0", true) == 2415919953U);
  // Читаем прежний двоичный блок с именем порта, который теперь имеет ID.
  SignalAddress oldMotor, oldRadio, decoded;
  assert(oldMotor.set("lmotorstep00.pos", false) && oldMotor.packedSize());
  assert(oldRadio.set("lradio.f", false) && oldRadio.packedSize());
  assert(decoded.loadPacked(oldMotor.packedData(), oldMotor.packedSize()) && decoded.matches("lmotorstep00.pos"));
  assert(decoded.loadPacked(oldRadio.packedData(), oldRadio.packedSize()) && decoded.matches("lradio.f"));
  SignalAddress oldPwm;
  assert(oldPwm.set("lpca9685-40.analog.15", false) && oldPwm.packedSize());
  assert(decoded.loadPacked(oldPwm.packedData(), oldPwm.packedSize()) && decoded.matches("lpca9685-40.analog.15"));
  // Stable Custom Modbus channels and direction, independent of device address.
  {
    const LocalAddress::BusSlots saved = LocalAddress::busSlots;
    LocalAddress::busSlots = {};
    const char *suffixes[] = {".param", ".cmd"};
    for (unsigned slot = 0; slot < 16; ++slot) {
      const unsigned name = 200 + slot;
      assert(LocalAddress::busSlots.add(name) == int(slot));
      for (unsigned direction = 0; direction < 2; ++direction) {
        for (unsigned channel = 1; channel <= 63; ++channel) {
          const String code = "lmy_485.dev" + std::to_string(name) +
                              suffixes[direction] + std::to_string(channel);
          const auto stored = LocalAddress::makeAddress(49, 1, name, channel, 161 + direction);
          const auto live = LocalAddress::makeAddress(49, 0, slot, channel, 161 + direction);
          assert(LocalAddress::parseLocal(code.c_str(), true) == stored);
          assert(LocalAddress::parseLocal(code.c_str()) == live);
          char text[64];
          assert(LocalAddress::addressToLocal(stored, text, sizeof(text)) && code == text);
          assert(LocalAddress::addressToLocal(live, text, sizeof(text)) && code == text);
        }
      }
    }
    assert(!LocalAddress::parseLocal("lmy_485.dev200.param0", true));
    assert(!LocalAddress::parseLocal("lmy_485.dev200.param64", true));
    assert(!LocalAddress::parseLocal("lmy_485.dev200.cmd01", true));
    assert(!LocalAddress::parseLocal("lmy_485.dev200.input9", true));
    assert(!LocalAddress::parseLocal("lmy_485.dev200.temperature8", true));
    LocalAddress::busSlots = saved;
  }
  check("lmy_485.dev254.input8", true);
  check("lmy_485.dev255.input8");
  LocalAddress::busSlots.names[0] = 4;
  assert(a.localId() && a.matches("lmy_485.dev3.open"));
  SignalAddress b(String("mabc"));
  assert(b.packedSize() == 6);
  assert(!a.set(String(65536, 'x')) && !a.loadPacked(nullptr, 5));
  fail = true;
  assert(!a.set("mother") && !a.loadPacked(b.packedData(), b.packedSize()));
  assert(!a.tryCopy(b));
  a = b;
  assert(a.matches("lmy_485.dev3.open"));
  assert(raw.setKnownId(known.localId()) && raw == known);
  assert(a.set("lgpio.2") && a.localId());
  assert(!a.set("mother") && a.matches("lgpio.2"));
  assert(a.loadPacked(nullptr, 0) && !a.length());
}
'''

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'packed'
        for flags in ([], ['-DLOCAL_ADDRESS_ID']):
            subprocess.run(['g++', '-std=c++11', '-Wall', '-Werror', *flags,
                            '-I', ROOT / 'src/base', '-x', 'c++', '-', '-o', exe],
                           input=TEST, text=True, check=True)
            subprocess.run([exe], check=True, timeout=15)
    print('SignalAddress OK')
