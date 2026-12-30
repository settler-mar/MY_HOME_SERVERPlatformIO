#pragma once
#include <string.h>
#include <utility>
#include "local_address.h"
#include "signal_address_codec.h"

#ifdef COMPARE_LOCAL_ADDRESS
static uint32_t localAddressMismatches;
#endif

// Один ID для постоянного порта. Блок нужен только для неизвестного или внешнего адреса.
class SignalAddress {
  uint8_t *block = nullptr;
  uint32_t idOrSize = 0;
  static constexpr uint32_t rawFlag = 0x80000000U;

  bool raw() const { return block && (idOrSize & rawFlag); }

  bool copyBlock(const uint8_t *data, size_t size, bool rawText = false) {
    uint8_t *copy = new (std::nothrow) uint8_t[size];
    if (!copy) return false;
    memcpy(copy, data, size);
    delete[] block;
    block = copy;
    idOrSize = uint32_t(size) | (rawText ? rawFlag : 0);
    return true;
  }

  bool setText(const char *source, size_t n, bool rawText) {
    if (!n) {
      clear();
      return true;
    }
    size_t size;
    uint8_t *data = SignalAddressCodec::encode(source, n, size);
    if (!data) return false;
    delete[] block;
    block = data;
    idOrSize = uint32_t(size) | (rawText ? rawFlag : 0);
    return true;
  }

  bool setAddress(const char *source, size_t n, bool prefixed) {
    if (n > 65535) return false;
    const uint32_t id = n && !memchr(source, 0, n) ?
      (prefixed ? LocalAddress::parseLocal(source, true) : LocalAddress::parseAddress(source, true)) : 0;
    return id ? setKnownId(id) : setText(source, n, false);
  }

  bool matchesText(const char *source, size_t n) const {
    if (!block) {
      if (!idOrSize) return !n;
      return n && !memchr(source, 0, n) && LocalAddress::parseLocal(source, true) == idOrSize;
    }
    if (n != length()) return false;
    size_t bit = 16;
    for (size_t i = 0; i < n; ++i)
      if (source[i] != SignalAddressCodec::next(block, bit)) return false;
    return true;
  }

public:
  enum class Route : char { Unknown = 0, Local = 'l', Mqtt = 'm', Narodmon = 'n', Module = 'e' };

  SignalAddress() = default;
  SignalAddress(const char *source) { set(source); }
  explicit SignalAddress(const String &source) { set(source); }
  ~SignalAddress() { delete[] block; }
  SignalAddress(const SignalAddress &other) { tryCopy(other); }
  SignalAddress &operator=(const SignalAddress &other) {
    tryCopy(other);
    return *this;
  }
  bool tryCopy(const SignalAddress &other) {
    if (this == &other) return true;
    if (other.block) return copyBlock(other.block, other.packedSize(), other.raw());
    clear();
    idOrSize = other.idOrSize;
    return true;
  }

  SignalAddress(SignalAddress &&other) noexcept { *this = std::move(other); }
  SignalAddress &operator=(SignalAddress &&other) noexcept {
    if (this != &other) {
      delete[] block;
      block = other.block;
      idOrSize = other.idOrSize;
      other.block = nullptr;
      other.idOrSize = 0;
    }
    return *this;
  }

  void clear() {
    delete[] block;
    block = nullptr;
    idOrSize = 0;
  }

  uint32_t localId() const { return block ? 0 : idOrSize; }
  bool oneWire() const { return LocalAddress::isOneWire(localId()); }
  bool structured() const { return localId() && !oneWire(); }
  uint8_t module() const { return structured() ? LocalAddress::moduleOf(localId()) : 0; }
  uint8_t instance() const { return structured() ? LocalAddress::instanceOf(localId()) : 0; }
  uint8_t slot() const { return structured() ? LocalAddress::slotOf(localId()) : 0; }
  uint8_t channel() const { return structured() ? LocalAddress::channelOf(localId()) : 0; }
  uint8_t kind() const { return structured() ? LocalAddress::kindOf(localId()) : 0; }

  // Использовать только ID, который уже проверил реестр адресов.
  bool setKnownId(uint32_t id) {
    if (!LocalAddress::validEncoding(id)) return false;
    clear();
    idOrSize = id;
    return true;
  }

  static SignalAddress local(unsigned module, unsigned instance, unsigned slot, unsigned channel, unsigned kind) {
    SignalAddress result;
    const uint32_t id = LocalAddress::makeAddress(module, instance, slot, channel, kind);
    char code[40];
    if (id && LocalAddress::addressToCode(id, code, sizeof(code)) && LocalAddress::parseAddress(code, true) == id)
      result.setKnownId(id);
    return result;
  }

  bool empty() const { return !localId() && !block; }
  bool set(const String &source, bool prefixed = true) { return setAddress(source.c_str(), source.length(), prefixed); }
  bool set(const char *source, bool prefixed = true) { return setAddress(source, source ? strlen(source) : 0, prefixed); }
  // Сырой MQTT-топик не является локальным адресом, даже если начинается с l.
  bool setRaw(const String &source) { return setText(source.c_str(), source.length(), true); }
  bool setRaw(const char *source) { return setText(source, source ? strlen(source) : 0, true); }
  // Вызывающий код уже проверил, что у текста нет локального ID.
  bool setUnresolved(const String &source) { return setText(source.c_str(), source.length(), false); }

  size_t packedSize() const { return block ? idOrSize & ~rawFlag : 0; }
  const uint8_t *packedData() const { return block; }
  bool loadPacked(const uint8_t *data, size_t size) {
    if (!size) {
      clear();
      return true;
    }
    return SignalAddressCodec::valid(data, size) && copyBlock(data, size);
  }

  static Route route(const String &source) {
    if (source.length() < 2) return Route::Unknown;
    switch (source[0]) {
      case 'l': return Route::Local;
      case 'm': return Route::Mqtt;
      case 'n': return Route::Narodmon;
      case 'e': return Route::Module;
      default: return Route::Unknown;
    }
  }

  static bool valid(const String &source, size_t limit) {
    if (source.length() > limit || route(source) == Route::Unknown) return false;
    for (size_t i = 0; i < source.length(); i++)
      if ((unsigned char)source[i] < 32) return false;
    return true;
  }

  Route route() const {
    if (localId()) return Route::Local;
    if (raw() || length() < 2) return Route::Unknown;
    char c = (*this)[0];
    return c == 'l' || c == 'm' || c == 'n' || c == 'e' ? Route(c) : Route::Unknown;
  }
  bool mqtt() const { return route() == Route::Mqtt; }

  size_t length() const {
    if (block) return SignalAddressCodec::length(block);
    char out[40];
    return idOrSize && LocalAddress::addressToLocal(idOrSize, out, sizeof(out)) ? strlen(out) : 0;
  }

  char operator[](size_t i) const {
    if (!block) {
      char out[40];
      return idOrSize && LocalAddress::addressToLocal(idOrSize, out, sizeof(out)) && i < strlen(out) ? out[i] : 0;
    }
    if (i >= length()) return 0;
    size_t bit = 16;
    while (i--) SignalAddressCodec::next(block, bit);
    return SignalAddressCodec::next(block, bit);
  }

  String text() const {
    if (!block) {
      char out[40];
      if (idOrSize && LocalAddress::addressToLocal(idOrSize, out, sizeof(out))) return String(out);
      return String();
    }
    String result;
    size_t n = length(), bit = 16;
    result.reserve(n);
    for (size_t i = 0; i < n; ++i) result += SignalAddressCodec::next(block, bit);
    if (result.length() != n) return String();
    return result;
  }

  String code() const {
    char out[40];
    if (localId() && LocalAddress::addressToCode(localId(), out, sizeof(out))) return String(out);
    return String();
  }

  bool matches(const String &other) const { return matchesText(other.c_str(), other.length()); }
  bool matches(const char *other) const { return other && matchesText(other, strlen(other)); }
  bool matches(const SignalAddress &other) const {
    return localId() == other.localId() && idOrSize == other.idOrSize &&
           (!block || (other.block && !memcmp(block, other.block, packedSize())));
  }
  bool matches(uint32_t key) const { return key && localId() == key; }
  bool matches(uint32_t key, const String &source) const {
    if (!localId()) return matches(source);
    const bool same = localId() == key;
#ifdef COMPARE_LOCAL_ADDRESS
    const bool previous = text() == source;
    if (same != previous) __atomic_add_fetch(&localAddressMismatches, 1U, __ATOMIC_RELAXED);
    return previous;
#else
    return same;
#endif
  }
  bool matches(const String &source, uint32_t key) {
    const bool same = matches(key, source);
    // Ранее неизвестный адрес может получить ID после загрузки карты портов.
    if (same && !raw() && !localId() && key) setKnownId(key);
    return same;
  }

  operator String() const { return text(); }
  SignalAddress &operator=(const String &source) { set(source); return *this; }
  SignalAddress &operator=(const char *source) { set(source); return *this; }
  bool operator==(const String &s) const { return matches(s); }
  bool operator!=(const String &s) const { return !matches(s); }
  bool operator==(const char *s) const { return matches(s); }
  bool operator!=(const char *s) const { return !matches(s); }
  bool operator==(const SignalAddress &s) const { return matches(s); }
  bool operator!=(const SignalAddress &s) const { return !matches(s); }
  String operator+(const String &suffix) const {
    String result = text();
    result += suffix;
    return result;
  }
  String operator+(const char *suffix) const {
    String result = text();
    result += suffix;
    return result;
  }
  friend String operator+(const char *prefix, const SignalAddress &s) {
    String result(prefix);
    result += s.text();
    return result;
  }

  static bool localCode(const String &target, const String &code) {
    return code.length() && target.length() == code.length() + 1 && target[0] == 'l' &&
           !memcmp(target.c_str() + 1, code.c_str(), code.length());
  }

#ifdef ARDUINOJSON_VERSION
  void load(JsonDocument &doc, const char *key) {
    if (doc.containsKey(key)) set(doc[key].as<String>());
  }

  bool copied(JsonVariantConst source) const {
    JsonString original = source.as<JsonString>();
    return !original.c_str() || (original.size() == length() && matches(original.c_str()));
  }
#endif
};

#ifdef ARDUINOJSON_VERSION
inline void convertToJson(const SignalAddress &source, JsonVariant target) {
  target.set(source.text());
}
#endif

static_assert(sizeof(void *) > 4 || sizeof(SignalAddress) == 8, "SignalAddress size");

using SignalSource = SignalAddress;
