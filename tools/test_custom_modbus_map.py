"""Test compact Custom Modbus map descriptors without firmware or a device."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
source = r'''
#include <cstdio>
#include <cmath>
#include <limits>
#include <initializer_list>
#include "my_485/custom_map.h"

using namespace ModbusMap;
using namespace ModbusRtu;

unsigned passed = 0, failed = 0;
void check(bool ok, const char* label) {
  if (ok) ++passed;
  else { ++failed; std::printf("FAIL %s\n", label); }
}

ParameterDescriptor parameter(uint8_t channel, Access access = Access::R,
                              ValueType type = ValueType::U16) {
  return {1, 0, 0, channel, access, type, ByteOrder::ABCD, 0,
          uint8_t(access == Access::W ? 0 : 3)};
}

WriteDescriptor writable(uint8_t channel) {
  return {0, 65535, 0, 0, channel, 6, Confirmation::Protocol};
}

MapError map(const ParameterDescriptor* params, size_t count,
             const WriteDescriptor* writes = nullptr, size_t writeCount = 0,
             size_t bytes = 128, uint8_t version = 1) {
  return validateMap(params, count, writes, writeCount, bytes, version);
}

bool equalRequest(const Request& a, const Request& b) {
  return a.address == b.address && a.function == b.function && a.reg == b.reg &&
         a.count == b.count && a.value == b.value;
}

int main() {
  using P = ParameterDescriptor;
  using W = WriteDescriptor;
  const double inf = std::numeric_limits<double>::infinity();
  const double nan = std::numeric_limits<double>::quiet_NaN();

  for (unsigned mode = 0; mode <= 255; mode++)
    check(validPollMode(uint8_t(mode)) == (mode <= 5), "mode 0..5");

  P p = parameter(1);
  check(validParameter(p), "read register zero");
  for (unsigned channel : {1, 63}) {
    p.channel = channel;
    check(validParameter(p), "channel boundary");
  }
  for (unsigned channel : {0, 64, 255}) {
    p.channel = channel;
    check(!validParameter(p), "reject channel");
  }
  p = parameter(1);
  for (Access access : {Access(0), Access(4), Access(255)}) {
    p.access = access;
    check(!validParameter(p), "invalid access");
  }
  p = parameter(1);
  for (double scale : {0., -0., inf, -inf, nan}) {
    p.scale = scale;
    check(!validParameter(p), "invalid scale");
  }
  p.scale = -1;
  check(validParameter(p), "negative scale");
  for (double offset : {inf, -inf, nan}) {
    p.offset = offset;
    check(!validParameter(p), "invalid offset");
  }
  p = parameter(1);
  p.type = ValueType(255);
  check(!validParameter(p), "invalid type");
  p = parameter(1);
  p.order = ByteOrder(4);
  check(!validParameter(p), "invalid byte order");

  for (ValueType type : {ValueType::BOOL, ValueType::BIT, ValueType::U16, ValueType::S16,
                         ValueType::U32, ValueType::S32, ValueType::FLOAT32}) {
    for (unsigned fc : {0, 1, 2, 3, 4, 5, 6, 16, 255}) {
      p = parameter(1, Access::R, type);
      p.readFc = fc;
      bool accepted = fc == 3 || fc == 4 ||
                     ((fc == 1 || fc == 2) && type == ValueType::BOOL);
      check(validParameter(p) == accepted, "read FC/type");
    }
    p = parameter(1, Access::R, type);
    p.readReg = 65536UL - wordCount(type);
    check(validParameter(p), "last valid read register");
    p.readReg = 65535;
    check(validParameter(p) == (wordCount(type) == 1), "read boundary width");
  }
  p = parameter(1, Access::R, ValueType::BOOL);
  p.scale = 2;
  check(!validParameter(p), "BOOL scale");
  p.scale = 1;
  p.offset = 1;
  check(!validParameter(p), "BOOL offset");
  p = parameter(1, Access::R, ValueType::BIT);
  p.bit = 15;
  check(validParameter(p), "BIT 15");
  p.bit = 16;
  check(!validParameter(p), "BIT 16");
  for (Access access : {Access::RW, Access::W}) {
    p = parameter(1, access, ValueType::BIT);
    check(!validParameter(p), "BIT write prohibited");
  }

  p = parameter(1, Access::W);
  check(validParameter(p), "write-only neutral read fields");
  p.readFc = 3;
  check(!validParameter(p), "write-only nonneutral read FC");
  p.readFc = 0;
  p.readReg = 1;
  check(!validParameter(p), "write-only nonneutral read register");
  W w = writable(1);
  for (Access access : {Access::R, Access::RW, Access::W}) {
    for (ValueType type : {ValueType::BOOL, ValueType::BIT, ValueType::U16, ValueType::S16,
                         ValueType::U32, ValueType::S32, ValueType::FLOAT32}) {
      for (unsigned fc : {0, 1, 2, 3, 4, 5, 6, 15, 16, 22, 255}) {
        p = parameter(1, access, type);
        w = writable(1);
        w.writeFc = fc;
        bool accepted = access != Access::R && type != ValueType::BIT &&
                        (fc == 16 || (fc == 6 && wordCount(type) == 1) ||
                         (fc == 5 && type == ValueType::BOOL));
        check(validWrite(p, w) == accepted, "write FC/type/access");
      }
    }
  }

  p = parameter(1, Access::RW, ValueType::U32);
  w = writable(1);
  w.writeFc = 16;
  w.writeReg = 65534;
  w.max = 4294967295.;
  check(validWrite(p, w), "last valid two-word write register");
  w.writeReg = 65535;
  check(!validWrite(p, w), "reject two-word write at 65535");

  p = parameter(1, Access::RW);
  w = writable(1);
  w.writeReg = 65535;
  check(validWrite(p, w), "last valid one-word write register");
  w.channel = 2;
  check(!validWrite(p, w), "mismatched channel");
  w = writable(1);
  w.max = w.min;
  check(validWrite(p, w), "constant allowed range");
  w.min = 1;
  check(!validWrite(p, w), "min greater than max");
  w = writable(1);
  w.step = .1;
  check(validWrite(p, w), "positive step");
  w.step = -1;
  check(!validWrite(p, w), "negative step");
  for (double invalid : {inf, -inf, nan}) {
    w = writable(1);
    w.min = invalid;
    check(!validWrite(p, w), "invalid minimum");
    w = writable(1);
    w.max = invalid;
    check(!validWrite(p, w), "invalid maximum");
    w = writable(1);
    w.step = invalid;
    check(!validWrite(p, w), "invalid step");
  }
  w = writable(1);
  w.confirmation = Confirmation::Readback;
  check(validWrite(p, w), "readback RW");
  p = parameter(1, Access::W);
  check(!validWrite(p, w), "readback W");
  w.confirmation = Confirmation(2);
  check(!validWrite(p, w), "unknown confirmation");

  P params[] = {parameter(63, Access::RW), parameter(1), parameter(2, Access::W)};
  W writes[] = {writable(2), writable(63)};
  check(map(params, 3, writes, 2) == MapError::None, "sparse channels and reordered writes");
  check(findParameter(params, 3, 63) == &params[0] &&
        findParameter(params, 3, 3) == nullptr, "stable channel lookup");
  check(findWrite(writes, 2, 63) == &writes[1] &&
        findWrite(writes, 2, 1) == nullptr, "stable write lookup");
  check(map(params, 3, writes, 1) == MapError::MissingWrite, "missing write descriptor");
  writes[1].channel = 2;
  check(map(params, 3, writes, 2) == MapError::Write, "duplicate write descriptor");
  writes[1].channel = 1;
  check(map(params, 3, writes, 2) == MapError::Write, "orphan write descriptor for R");
  writes[1].channel = 64;
  check(map(params, 3, writes, 2) == MapError::Write, "invalid write channel");
  writes[1].channel = 3;
  check(map(params, 3, writes, 2) == MapError::Write, "orphan write channel");
  writes[1].channel = 63;
  params[1].channel = 63;
  check(map(params, 3, writes, 2) == MapError::DuplicateChannel, "duplicate parameter ID");
  params[1].channel = 0;
  check(map(params, 3, writes, 2) == MapError::Parameter, "invalid parameter channel");
  params[1].channel = 1;
  check(map(params, 3, writes, 2, MY_485_CUSTOM_MAX_MAP_BYTES) == MapError::None,
        "maximum JSON byte length");
  check(map(params, 3, writes, 2, size_t(MY_485_CUSTOM_MAX_MAP_BYTES) + 1) == MapError::JsonSize,
        "reject excessive JSON byte length");
  check(map(params, 3, writes, 2, 0) == MapError::JsonSize, "reject empty JSON");
  check(map(params, 3, writes, 2, 128, 0) == MapError::Version, "reject version zero");
  check(map(params, 3, writes, 2, 128, 2) == MapError::Version, "reject future version");
  check(map(nullptr, 0) == MapError::None, "empty parameter list allowed");
  check(map(nullptr, 1) == MapError::ParameterCount, "null parameters");
  check(map(params, 3, nullptr, 2) == MapError::ParameterCount, "null writes");
  P full[MY_485_CUSTOM_MAX_PARAMS];
  for (size_t i = 0; i < MY_485_CUSTOM_MAX_PARAMS; i++) full[i] = parameter(i + 1);
  check(map(full, MY_485_CUSTOM_MAX_PARAMS) == MapError::None, "maximum parameter count");
  check(map(full, size_t(MY_485_CUSTOM_MAX_PARAMS) + 1) == MapError::ParameterCount,
        "reject excessive count before reading array");

  p = parameter(1);
  Request request = {10, 4, 5, 1, 0};
  const Request initialRequest = request;
  check(!planRead(p, 0, request) && equalRequest(request, initialRequest), "reject read broadcast");
  check(!planRead(p, 248, request) && equalRequest(request, initialRequest), "reject read address 248");
  check(planRead(p, 1, request) && equalRequest(request, {1, 3, 0, 1, 0}), "read register zero plan");
  p = parameter(1, Access::R, ValueType::FLOAT32);
  p.readFc = 4;
  p.readReg = 65534;
  check(planRead(p, 247, request) && equalRequest(request, {247, 4, 65534, 2, 0}),
        "two-word read plan");
  p.readReg = 65535;
  check(!planRead(p, 1, request), "invalid two-word plan");
  p = parameter(1, Access::W);
  check(!planRead(p, 1, request), "no read plan for W");

  p = parameter(1, Access::R, ValueType::U32);
  p.order = ByteOrder::CDAB;
  uint16_t words[] = {0x5678, 0x1234};
  double value = -1;
  check(decodeValue(p, words, 2, value) && value == 305419896., "decode through codec");
  p.scale = -2;
  p.offset = 1;
  check(decodeValue(p, words, 2, value) && value == 1 - 2 * 305419896.,
        "decode engineering value");
  check(!decodeValue(p, words, 1, value) && value == 1 - 2 * 305419896.,
        "decode failure preserves value");
  p = parameter(1, Access::R, ValueType::BIT);
  p.bit = 15;
  words[0] = 0x8000;
  check(decodeValue(p, words, 1, value) && value == 1, "read bit 15");
  p = parameter(1, Access::R, ValueType::BOOL);
  p.readFc = 1;
  words[0] = 0;
  check(decodeValue(p, words, 1, value) && value == 0, "read coil zero");
  words[0] = 2;
  check(!decodeValue(p, words, 1, value) && value == 0, "reject invalid BOOL");
  p = parameter(1, Access::W);
  check(!decodeValue(p, words, 1, value), "no decode W");

  WritePlan plan = {{}, {0, 0}};
  p = parameter(1, Access::RW, ValueType::U32);
  p.order = ByteOrder::DCBA;
  w = writable(1);
  w.writeFc = 16;
  w.max = 4294967295.;
  check(planWrite(p, w, 247, 4294967295., plan) &&
        equalRequest(plan.request, {247, 16, 0, 2, 0}) &&
        plan.words[0] == 65535 && plan.words[1] == 65535, "U32 max exact plan");
  const WritePlan before = plan;
  for (double invalid : {4294967296., -1., nan, inf, .5})
    check(!planWrite(p, w, 1, invalid, plan) &&
          equalRequest(plan.request, before.request) &&
          plan.words[0] == before.words[0] && plan.words[1] == before.words[1],
          "reject write value without changing plan");
  check(!planWrite(p, w, 0, 1, plan), "write broadcast rejected");
  check(!planWrite(p, w, 248, 1, plan), "write address 248 rejected");

  p = parameter(1, Access::RW, ValueType::BOOL);
  w = writable(1);
  w.writeFc = 5;
  w.max = 1;
  check(planWrite(p, w, 1, 0, plan) && equalRequest(plan.request, {1, 5, 0, 1, 0}), "FC05 false");
  check(planWrite(p, w, 1, 1, plan) && equalRequest(plan.request, {1, 5, 0, 1, 1}), "FC05 true");
  check(!planWrite(p, w, 1, .5, plan), "FC05 nonbinary");
  uint8_t frame[256];
  check(buildWriteFrame(plan.request, nullptr, 0, frame, sizeof(frame)) == 8 &&
        frame[4] == 255 && frame[5] == 0, "FC05 wire plan");

  p = parameter(1, Access::W, ValueType::S16);
  p.scale = -.5;
  p.offset = 0;
  w = writable(1);
  w.min = -100;
  w.max = 100;
  w.step = .5;
  w.writeReg = 13;
  check(planWrite(p, w, 1, .5, plan) &&
        equalRequest(plan.request, {1, 6, 13, 1, 0xFFFF}), "FC06 negative scale and step");
  check(!planWrite(p, w, 1, .1, plan), "value not at step");
  p = parameter(1, Access::W, ValueType::FLOAT32);
  w = writable(1);
  w.writeFc = 16;
  w.max = 16777218.;
  w.step = 1;
  check(!planWrite(p, w, 1, 16777217., plan), "codec rejects FLOAT32 precision loss");

  std::printf("Map descriptors: parameter=%zu B, write=%zu B, plan=%zu B\n",
              sizeof(P), sizeof(W), sizeof(WritePlan));
  std::printf("%u PASS, %u FAIL\n", passed, failed);
  return failed ? 1 : 0;
}
'''

with TemporaryDirectory() as directory:
    path = Path(directory)
    main = path / "map.cpp"
    main.write_text(source)
    for name, flags in (
        ("default", []),
        ("overrides", ["-DMY_485_CUSTOM_MAX_PARAMS=3", "-DMY_485_CUSTOM_MAX_MAP_BYTES=512"]),
        ("max channels", ["-DMY_485_CUSTOM_MAX_PARAMS=63"]),
    ):
        print(name, flush=True)
        binary = path / "map"
        run(["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", "-pedantic",
             "-fsanitize=undefined", "-fno-sanitize-recover=all", "-DMY_485_CUSTOM_MODBUS",
             *flags, "-I", str(root / "src/module"), str(main), "-o", str(binary)], check=True)
        run([str(binary)], check=True)

    disabled = path / "disabled.cpp"
    # A namespace alias would fail to compile if the disabled header leaked ModbusMap.
    disabled.write_text('#include "my_485/custom_map.h"\n'
                        'static_assert(!MY_485_CUSTOM_MODBUS_ENABLED, "disabled");\n'
                        'int ModbusMap; int main() { return ModbusMap; }\n')
    for flags in ([], ["-DMY_485_CUSTOM_MODBUS", "-DDISABLE_MY_485_CUSTOM_MODBUS"]):
        run(["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", "-pedantic",
             *flags, "-I", str(root / "src/module"), str(disabled), "-o",
             str(path / "disabled")], check=True)
        run([str(path / "disabled")], check=True)
    print("Disabled builds: 2 PASS")
