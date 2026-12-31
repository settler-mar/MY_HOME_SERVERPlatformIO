#ifndef MY_485_RTU_CODEC_H
#define MY_485_RTU_CODEC_H

#include <stdint.h>
#include <stddef.h>
#include <float.h>
#include <cmath>
#include <string.h>

// Standard Modbus RTU frames only. UART access and transaction timing belong to MY_485.
namespace ModbusRtu {

struct Request {
  uint8_t address;
  uint8_t function;
  uint16_t reg;
  uint16_t count;
  uint16_t value;
};

enum class Response : uint8_t { Invalid, Normal, Exception };
enum class ValueType : uint8_t { BOOL, BIT, U16, S16, U32, S32, FLOAT32 };
enum class ByteOrder : uint8_t { ABCD, BADC, CDAB, DCBA };

static inline uint16_t crc16(const uint8_t* data, size_t length) {
  if (!data && length) return 0;
  uint16_t crc = 0xFFFF;
  for (size_t pos = 0; pos < length; pos++) {
    crc ^= data[pos];
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  return crc;
}

static inline uint16_t getWord(const uint8_t* data) {
  return (uint16_t(data[0]) << 8) | data[1];
}

static inline void putWord(uint8_t* data, uint16_t word) {
  data[0] = word >> 8;
  data[1] = word & 0xFF;
}

static inline bool validRequest(const Request& request) {
  if (request.address < 1 || request.address > 247 || !request.count ||
      uint32_t(request.reg) + request.count > 65536UL)
    return false;

  switch (request.function) {
    case 1:
    case 2: return request.count <= 2000;
    case 3:
    case 4: return request.count <= 125;
    case 5: return request.count == 1 && request.value <= 1;
    case 6: return request.count == 1;
    case 16: return request.count <= 123;
    default: return false;
  }
}

static inline void putCrc(uint8_t* frame, size_t length) {
  const uint16_t crc = crc16(frame, length - 2);
  frame[length - 2] = crc & 0xFF;
  frame[length - 1] = crc >> 8;
}

static inline void putHeader(const Request& request, uint8_t* frame, uint16_t data) {
  frame[0] = request.address;
  frame[1] = request.function;
  putWord(frame + 2, request.reg);
  putWord(frame + 4, data);
}

// Return zero without changing the destination if the request is invalid.
static inline size_t buildReadFrame(const Request& request, uint8_t* out, size_t capacity) {
  if (!validRequest(request) || request.function > 4 || !out || capacity < 8)
    return 0;
  putHeader(request, out, request.count);
  putCrc(out, 8);
  return 8;
}

// FC05 and FC06 use request.value, with words == nullptr and wordCount == 0.
// FC16 uses count words from a separate input buffer.
static inline size_t buildWriteFrame(const Request& request, const uint16_t* words,
                                     size_t wordCount, uint8_t* out, size_t capacity) {
  if (!validRequest(request) || request.function < 5 || !out)
    return 0;
  if (request.function == 16) {
    const size_t length = 9 + size_t(request.count) * 2;
    if (!words || wordCount != request.count || capacity < length)
      return 0;
    putHeader(request, out, request.count);
    out[6] = request.count * 2;
    for (uint16_t i = 0; i < request.count; i++)
      putWord(out + 7 + size_t(i) * 2, words[i]);
    putCrc(out, length);
    return length;
  }

  if (words || wordCount || capacity < 8)
    return 0;
  const uint16_t value = request.function == 5 && request.value ? 0xFF00 : request.value;
  putHeader(request, out, value);
  putCrc(out, 8);
  return 8;
}

static inline Response parseResponse(const Request& request, const uint8_t* frame,
                                     size_t length, uint8_t& exceptionCode) {
  exceptionCode = 0;
  if (!validRequest(request) || !frame || length < 5 || length > 256 ||
      frame[0] != request.address)
    return Response::Invalid;

  const uint16_t received = frame[length - 2] | (uint16_t(frame[length - 1]) << 8);
  if (crc16(frame, length - 2) != received)
    return Response::Invalid;
  if (frame[1] == (request.function | 0x80)) {
    if (length != 5 || !frame[2]) return Response::Invalid;
    exceptionCode = frame[2];
    return Response::Exception;
  }
  if (frame[1] != request.function) return Response::Invalid;

  if (request.function <= 4) {
    const uint16_t bytes = request.function <= 2 ? (request.count + 7) / 8 : request.count * 2;
    if (frame[2] != bytes || length != size_t(bytes) + 5)
      return Response::Invalid;
    // Unused high bits in the last coil/discrete-input byte are zero.
    const uint8_t remaining = request.count & 7;
    if (request.function <= 2 && remaining && (frame[length - 3] >> remaining))
      return Response::Invalid;
  } else {
    uint16_t expected = request.function == 16 ? request.count : request.value;
    if (request.function == 5 && expected) expected = 0xFF00;
    if (length != 8 || getWord(frame + 2) != request.reg || getWord(frame + 4) != expected)
      return Response::Invalid;
  }
  return Response::Normal;
}

// Checked helpers for a single value. For a batch, parseResponse once,
// then use getWord(frame + 3 + 2 * index) or the corresponding bit in the payload.
static inline bool readWord(const Request& request, const uint8_t* frame, size_t length,
                            uint16_t index, uint16_t& value) {
  uint8_t exceptionCode;
  if ((request.function != 3 && request.function != 4) || index >= request.count ||
      parseResponse(request, frame, length, exceptionCode) != Response::Normal)
    return false;
  value = getWord(frame + 3 + size_t(index) * 2);
  return true;
}

static inline bool readBit(const Request& request, const uint8_t* frame, size_t length,
                           uint16_t index, bool& value) {
  uint8_t exceptionCode;
  if ((request.function != 1 && request.function != 2) || index >= request.count ||
      parseResponse(request, frame, length, exceptionCode) != Response::Normal)
    return false;
  value = (frame[3 + index / 8] >> (index & 7)) & 1;
  return true;
}

static inline uint8_t wordCount(ValueType type) {
  switch (type) {
    case ValueType::BOOL:
    case ValueType::BIT:
    case ValueType::U16:
    case ValueType::S16: return 1;
    case ValueType::U32:
    case ValueType::S32:
    case ValueType::FLOAT32: return 2;
    default: return 0;
  }
}

static inline bool validOrder(ByteOrder order) {
  return uint8_t(order) <= uint8_t(ByteOrder::DCBA);
}

// The four byte permutations are their own inverses.
static inline uint32_t reorder(uint32_t bits, ByteOrder order) {
  if (order == ByteOrder::BADC || order == ByteOrder::DCBA)
    bits = ((bits & 0xFF00FF00UL) >> 8) | ((bits & 0x00FF00FFUL) << 8);
  if (order == ByteOrder::CDAB || order == ByteOrder::DCBA)
    bits = (bits >> 16) | (bits << 16);
  return bits;
}

static_assert(sizeof(float) == sizeof(uint32_t) && FLT_RADIX == 2 &&
              FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128, "IEEE-754 float32 required");

static inline bool decodeWords(const uint16_t* words, size_t count, ValueType type,
                               ByteOrder order, uint8_t bit, double scale,
                               double offset, double& value) {
  const uint8_t required = wordCount(type);
  if (!words || !required || count != required || !validOrder(order) ||
      !std::isfinite(scale) || !std::isfinite(offset))
    return false;

  double raw = words[0];
  switch (type) {
    case ValueType::BOOL:
      if (words[0] > 1) return false;
      break;
    case ValueType::BIT:
      if (bit > 15) return false;
      raw = (words[0] >> bit) & 1;
      break;
    case ValueType::U16:
      break;
    case ValueType::S16:
      if (words[0] >= 0x8000) raw -= 65536.0;
      break;
    default: {
      const uint32_t bits = reorder((uint32_t(words[0]) << 16) | words[1], order);
      if (type == ValueType::FLOAT32) {
        float f;
        memcpy(&f, &bits, sizeof(f));
        raw = f;
      } else {
        raw = bits;
        if (type == ValueType::S32 && bits >= 0x80000000UL) raw -= 4294967296.0;
      }
      break;
    }
  }
  const double decoded = raw * scale + offset;
  if (!std::isfinite(raw) || !std::isfinite(decoded)) return false;
  value = decoded;
  return true;
}

static inline bool encodeWords(double value, ValueType type, ByteOrder order,
                               double scale, double offset, double min, double max,
                               double step, uint16_t* words, size_t capacity) {
  const uint8_t count = wordCount(type);
  if (!words || !count || count > capacity || type == ValueType::BIT ||
      !validOrder(order) || !std::isfinite(value) || !std::isfinite(scale) ||
      scale == 0 || !std::isfinite(offset) || !std::isfinite(min) ||
      !std::isfinite(max) || !std::isfinite(step) || step < 0 ||
      min > max || value < min || value > max)
    return false;
  if (step > 0) {
    const double steps = (value - min) / step;
    if (!std::isfinite(steps) || std::fabs(steps - std::round(steps)) > 1e-6)
      return false;
  }

  double raw = (value - offset) / scale;
  if (!std::isfinite(raw) || (value != offset && raw == 0)) return false;
  uint32_t bits;
  if (type == ValueType::FLOAT32) {
    if (raw < -FLT_MAX || raw > FLT_MAX) return false;
    const float f = static_cast<float>(raw);
    if (!std::isfinite(f) || (raw != 0 && f == 0) ||
        std::fabs(double(f) - raw) > std::fabs(raw) * 1e-7) return false;
    memcpy(&bits, &f, sizeof(bits));
  } else {
    if (type == ValueType::BOOL && raw != 0 && raw != 1)
      return false;
    const double rounded = std::round(raw);
    if (std::fabs(raw - rounded) > 1e-6) return false;
    raw = rounded;
    switch (type) {
      case ValueType::BOOL:
      case ValueType::U16:
        if (raw < 0 || raw > 65535.0) return false;
        bits = static_cast<uint16_t>(raw);
        break;
      case ValueType::S16:
        if (raw < -32768.0 || raw > 32767.0) return false;
        bits = static_cast<uint16_t>(static_cast<int16_t>(raw));
        break;
      case ValueType::U32:
        if (raw < 0 || raw > 4294967295.0) return false;
        bits = static_cast<uint32_t>(raw);
        break;
      case ValueType::S32:
        if (raw < -2147483648.0 || raw > 2147483647.0) return false;
        bits = static_cast<uint32_t>(static_cast<int32_t>(raw));
        break;
      default:
        return false;
    }
  }

  uint16_t encoded[2];
  if (count == 1) {
    encoded[0] = bits;
  } else {
    bits = reorder(bits, order);
    encoded[0] = bits >> 16;
    encoded[1] = bits & 0xFFFF;
  }
  // Check reconstructed engineering value before sending a write.
  double decoded;
  if (!decodeWords(encoded, count, type, order, 0, scale, offset, decoded) ||
      decoded < min || decoded > max)
    return false;
  const double error = std::fabs(decoded - value);
  const double tolerance = std::fabs(value) * 1e-7;
  if (!std::isfinite(error) || error > (tolerance > 1e-7 ? tolerance : 1e-7))
    return false;
  if (step > 0) {
    const double stepError = error / step;
    if (!std::isfinite(stepError) || stepError > 1e-6) return false;
  }

  words[0] = encoded[0];
  if (count == 2) words[1] = encoded[1];
  return true;
}

} // namespace ModbusRtu

#endif
