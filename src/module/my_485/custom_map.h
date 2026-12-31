#ifndef MY_485_CUSTOM_MAP_H
#define MY_485_CUSTOM_MAP_H

#include "custom_limits.h"

#if MY_485_CUSTOM_MODBUS_ENABLED
#include "rtu_codec.h"

namespace ModbusMap {

enum class Access : uint8_t { R = 1, W = 2, RW = 3 };
enum class Confirmation : uint8_t { Protocol, Readback };
enum class PollMode : uint8_t { Off, EveryCycle, LocalOnly, OnCommand, Every20Cycles, Every60Cycles };
enum class MapError : uint8_t {
  None, Version, JsonSize, ParameterCount, Parameter, DuplicateChannel, Write, MissingWrite
};

static const uint8_t MAP_VERSION = 1;

// Keep precision as in the RTU codec, including the full uint32 range.
static_assert(DBL_MANT_DIG >= 53, "Custom Modbus map requires double precision");

// Shared by all devices using a map. Names and units stay in the JSON file.
struct ParameterDescriptor {
  double scale;
  double offset;
  uint16_t readReg;
  uint8_t channel;
  Access access;
  ModbusRtu::ValueType type;
  ModbusRtu::ByteOrder order;
  uint8_t bit;
  uint8_t readFc;
};

// Allocate only for RW/W parameters.
struct WriteDescriptor {
  double min;
  double max;
  double step;
  uint16_t writeReg;
  uint8_t channel;
  uint8_t writeFc;
  Confirmation confirmation;
};

struct WritePlan {
  ModbusRtu::Request request;
  uint16_t words[2]; // FC16 payload. FC05/06 use request.value instead.
};

static inline bool canRead(Access access) {
  return access == Access::R || access == Access::RW;
}

static inline bool canWrite(Access access) {
  return access == Access::W || access == Access::RW;
}

static inline bool validPollMode(uint8_t mode) {
  return mode <= uint8_t(PollMode::Every60Cycles);
}

static inline bool validParameter(const ParameterDescriptor& param) {
  using namespace ModbusRtu;
  const uint8_t width = wordCount(param.type);
  if (param.channel < 1 || param.channel > 63 || !width || !validOrder(param.order) ||
      (!canRead(param.access) && !canWrite(param.access)) ||
      !std::isfinite(param.scale) || !param.scale || !std::isfinite(param.offset))
    return false;

  if (param.type == ValueType::BOOL && (param.scale != 1 || param.offset != 0))
    return false;
  if (param.type == ValueType::BIT && (param.access != Access::R || param.bit > 15 ||
      (param.readFc != 3 && param.readFc != 4)))
    return false;

  if (!canRead(param.access)) return !param.readFc && !param.readReg;
  if (param.readFc < 1 || param.readFc > 4 ||
      (param.readFc <= 2 && param.type != ValueType::BOOL))
    return false;

  return validRequest({1, param.readFc, param.readReg, width, 0});
}

static inline bool validWrite(const ParameterDescriptor& param, const WriteDescriptor& write) {
  using namespace ModbusRtu;
  if (!validParameter(param) || !canWrite(param.access) || write.channel != param.channel ||
      !std::isfinite(write.min) || !std::isfinite(write.max) ||
      !std::isfinite(write.step) || write.min > write.max || write.step < 0)
    return false;

  if (write.confirmation != Confirmation::Protocol &&
      (write.confirmation != Confirmation::Readback || !canRead(param.access)))
    return false;
  if (write.writeFc != 5 && write.writeFc != 6 && write.writeFc != 16)
    return false;
  if (write.writeFc == 5 && param.type != ValueType::BOOL)
    return false;

  return validRequest({1, write.writeFc, write.writeReg, wordCount(param.type), 0});
}

static inline const ParameterDescriptor* findParameter(const ParameterDescriptor* params,
                                                       size_t count, uint8_t channel) {
  if (!params) return nullptr;
  for (size_t i = 0; i < count; i++)
    if (params[i].channel == channel) return params + i;
  return nullptr;
}

static inline const WriteDescriptor* findWrite(const WriteDescriptor* writes,
                                               size_t count, uint8_t channel) {
  if (!writes) return nullptr;
  for (size_t i = 0; i < count; i++)
    if (writes[i].channel == channel) return writes + i;
  return nullptr;
}

// Validate the complete candidate before replacing an active map. Check JSON size
// before parsing too; this check uses the actual byte length, not character count.
static inline MapError validateMap(const ParameterDescriptor* params, size_t count,
                                  const WriteDescriptor* writes, size_t writeCount,
                                  size_t jsonBytes, uint8_t version) {
  if (version != MAP_VERSION) return MapError::Version;
  if (!jsonBytes || jsonBytes > MY_485_CUSTOM_MAX_MAP_BYTES) return MapError::JsonSize;
  if (count > MY_485_CUSTOM_MAX_PARAMS || writeCount > count ||
      (count && !params) || (writeCount && !writes))
    return MapError::ParameterCount;

  uint64_t channels = 0, expectedWrites = 0;
  for (size_t i = 0; i < count; i++) {
    const ParameterDescriptor& param = params[i];
    if (!validParameter(param)) return MapError::Parameter;
    const uint64_t mask = uint64_t(1) << param.channel;
    if (channels & mask) return MapError::DuplicateChannel;
    channels |= mask;
    if (canWrite(param.access)) expectedWrites |= mask;
  }
  for (size_t i = 0; i < writeCount; i++) {
    const WriteDescriptor& write = writes[i];
    if (write.channel < 1 || write.channel > 63) return MapError::Write;
    const uint64_t mask = uint64_t(1) << write.channel;
    if (!(expectedWrites & mask)) return MapError::Write;
    const ParameterDescriptor* param = findParameter(params, count, write.channel);
    if (!param || !validWrite(*param, write)) return MapError::Write;
    expectedWrites &= ~mask;
  }
  return expectedWrites ? MapError::MissingWrite : MapError::None;
}

static inline bool planRead(const ParameterDescriptor& param, uint8_t address,
                            ModbusRtu::Request& request) {
  if (!validParameter(param) || !canRead(param.access)) return false;
  const ModbusRtu::Request next = {address, param.readFc, param.readReg,
                                   ModbusRtu::wordCount(param.type), 0};
  if (!ModbusRtu::validRequest(next)) return false;
  request = next;
  return true;
}

// The caller extracts words from a checked response, or one coil as 0/1.
static inline bool decodeValue(const ParameterDescriptor& param, const uint16_t* words,
                               size_t count, double& value) {
  if (!validParameter(param) || !canRead(param.access)) return false;
  return ModbusRtu::decodeWords(words, count, param.type, param.order, param.bit,
                                param.scale, param.offset, value);
}

// Prepare and validate a write only. The caller still checks all write permissions,
// command provenance and configuration revision before dispatch.
static inline bool planWrite(const ParameterDescriptor& param, const WriteDescriptor& write,
                             uint8_t address, double value, WritePlan& plan) {
  if (!validWrite(param, write)) return false;
  WritePlan next = {{address, write.writeFc, write.writeReg, ModbusRtu::wordCount(param.type), 0}, {0, 0}};
  if (!ModbusRtu::validRequest(next.request) ||
      !ModbusRtu::encodeWords(value, param.type, param.order, param.scale, param.offset,
                             write.min, write.max, write.step, next.words, 2))
    return false;
  if (write.writeFc != 16) next.request.value = next.words[0];
  plan = next;
  return true;
}

} // namespace ModbusMap
#endif

#endif
