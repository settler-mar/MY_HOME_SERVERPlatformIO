#pragma once

#include <stdint.h>
#include <string.h>
#include <new>

// Старый формат внешнего адреса. Байты файла и Link7 не меняются.
namespace SignalAddressCodec {
inline const char *alphabet() {
  static const char symbols[] = "abcdefghijklmnopqrstuvwxyz0123456789_./-:ABCDEFGHIJKLMNOPQRSTUV";
  static_assert(sizeof(symbols) == 64, "Signal address alphabet");
  return symbols;
}

inline unsigned symbol(char c) {
  const char *p = c ? strchr(alphabet(), c) : nullptr;
  return p ? unsigned(p - alphabet()) : 63;
}

// Длина текста uint16 LE, коды по 6 бит, CRC-8/ATM. После кода 63 идёт исходный байт.
inline uint8_t checksum(const uint8_t *data, size_t size) {
  uint8_t crc = 0;
  while (size--) {
    crc ^= *data++;
    for (unsigned i = 0; i < 8; ++i)
      crc = (crc << 1) ^ ((crc & 128) ? 7 : 0);
  }
  return crc;
}

inline void put(uint8_t *data, size_t &bit, unsigned value, unsigned width) {
  unsigned shift = bit % 8;
  data[bit / 8] |= value << shift;
  if (shift + width > 8) data[bit / 8 + 1] |= value >> (8 - shift);
  bit += width;
}

inline unsigned get(const uint8_t *data, size_t &bit, unsigned width) {
  unsigned shift = bit % 8;
  unsigned value = data[bit / 8] >> shift;
  if (shift + width > 8) value |= unsigned(data[bit / 8 + 1]) << (8 - shift);
  bit += width;
  return value & ((1U << width) - 1);
}

inline char next(const uint8_t *block, size_t &bit) {
  unsigned code = get(block, bit, 6);
  return code == 63 ? char(get(block, bit, 8)) : alphabet()[code];
}

inline size_t length(const uint8_t *data) {
  return data[0] | (unsigned(data[1]) << 8);
}

inline uint8_t *encode(const char *source, size_t n, size_t &size) {
  if (!n || n > 65535) return nullptr;
  size = 3 + (6 * n + 7) / 8;
  for (size_t i = 0; i < n; ++i)
    if (symbol(source[i]) == 63) ++size;
  uint8_t *data = new (std::nothrow) uint8_t[size]();
  if (!data) return nullptr;
  data[0] = n;
  data[1] = n >> 8;
  size_t bit = 16;
  for (size_t i = 0; i < n; ++i) {
    unsigned code = symbol(source[i]);
    put(data, bit, code, 6);
    if (code == 63) put(data, bit, uint8_t(source[i]), 8);
  }
  data[size - 1] = checksum(data, size - 1);
  return data;
}

inline bool valid(const uint8_t *data, size_t size) {
  if (!data || size < 4) return false;
  size_t n = data[0] | (unsigned(data[1]) << 8);
  size_t minimum = 3 + (6 * n + 7) / 8;
  if (!n || size < minimum || size > minimum + n || checksum(data, size - 1) != data[size - 1])
    return false;
  size_t bit = 16, end = (size - 1) * 8;
  for (size_t i = 0; i < n; ++i) {
    if (bit + 6 > end) return false;
    if (get(data, bit, 6) == 63 && (bit + 8 > end || symbol(char(get(data, bit, 8))) != 63))
      return false;
  }
  if (end - bit >= 8 || (bit < end && (data[bit / 8] >> (bit % 8)))) return false;
  return true;
}
}
