#ifdef ESP8266
#include <memory>
#include <new>
#endif

class BaseModule;
class SignalAddress;

void normalizeValueTree(JsonVariant);
bool valueTreeHasCode(JsonVariantConst, const String&);
struct ValueCodeBuffer;
bool valueTreeRemoveDuplicateCodes(JsonVariant, ValueCodeBuffer&);
bool valueCodeRegistered(BaseModule*, const String&);

void renderModel(BaseModule*);
void loopModel(BaseModule*);
void loopModelFast(BaseModule*);
void haDiscoveryModel(BaseModule*, bool);
void navModel(BaseModule*, JsonDocument&);
bool httpModel(BaseModule*, String);
bool jsonModel(BaseModule*, String);
void valModel(BaseModule*, JsonDocument&);
String valModelStr(BaseModule*, bool);
#ifdef ESP32
// Keep enough room for the complete typed floor-heating value tree.
constexpr size_t webValuesCapacity = 24576;
#else
constexpr size_t webValuesCapacity = 16384;
#endif
#ifndef WEB_VALUES_PAGE_CAPACITY
#ifdef ESP8266
// Stream one module page within the limited ESP8266 heap.
#define WEB_VALUES_PAGE_CAPACITY 4096
#else
#define WEB_VALUES_PAGE_CAPACITY webValuesCapacity
#endif
#endif
#ifdef WEB_VALUES_STATIC_BUFFER
// HTTP and the initial WebSocket snapshot run on the same server task.
StaticJsonDocument<WEB_VALUES_PAGE_CAPACITY> webValuesBuffer;
#endif
// Each entry stores the shared prefix length, suffix length and exact suffix.
struct ValueCodeBuffer {
#ifdef ESP8266
  static constexpr size_t capacity = 3072;
  std::unique_ptr<uint8_t[]> storage{new (std::nothrow) uint8_t[capacity]};
  uint8_t *data() { return storage.get(); }
#else
  static constexpr size_t capacity = 4096;
  uint8_t storage[capacity];
  uint8_t *data() { return storage; }
#endif
  uint16_t used = 0;
  bool full = false;

  bool add(const char *code) {
    if (!code || !*code || !data()) {
      full = true;
      return false;
    }
    size_t length = strlen(code);
    uint8_t *bytes = data();
    size_t matched = 0;
    for (size_t i = 0; i < used;) {
      size_t prefix = bytes[i++];
      size_t suffix = bytes[i++];
      // A mismatch inside the shared prefix also applies to this entry.
      if (matched >= prefix) {
        matched = prefix;
        while (matched < length && matched - prefix < suffix &&
               bytes[i + matched - prefix] == uint8_t(code[matched])) ++matched;
        if (matched == length && matched == prefix + suffix) return false;
      }
      i += suffix;
    }
    size_t suffix = length - matched;
    if (length > 255 || used + 2 + suffix > capacity) {
      full = true;
      return false;
    }
    bytes[used++] = matched;
    bytes[used++] = suffix;
    memcpy(bytes + used, code + matched, suffix);
    used += suffix;
    return true;
  }
};
bool sendValModelResponse(BaseModule*, bool, bool&, JsonDocument&, ValueCodeBuffer&);
void pub_value(String, String);
void pub_value(String, byte, String);
void pub_value(String, byte, String, uint32_t);
void pub_value(String addr, double val) {
  pub_value(std::move(addr), String(val));
};
void pub_value(String addr, float val) {
  pub_value(std::move(addr), String(val));
};
void pub_value(String addr, unsigned char val) {
  pub_value(std::move(addr), 255, String(val));
}
void pub_value(String addr, int val) {
  pub_value(std::move(addr), 255, String(val));
}
void pub_value_t(String addr, unsigned int val);
void pub_value_t(String addr, String val);
void pub_value_t(String addr, byte j, String val);
void pub_value_t(String addr, byte j, String val, uint32_t key);
void pub_signal_t(const SignalAddress &addr, String val);
void pub_value_t_send();
void DataSetStart(const String&, const String&, const String&, byte);
void DataSetStart(const String&, const String&, const String&, byte, uint32_t);
void DataSet(BaseModule*, const String&, const String&, const String&, byte);
void ModelSetLocalStart(String, String);
void ModelSetLocalStart(String, String, uint32_t);
void ModelSetLocalStart(uint32_t, String);
void ModelSetLocalStart(String, String, String, byte);
void ModelRefreshLocalStart(String, String);

void loopInitAddrArhive(BaseModule*);
void startInitAddrArhive();
void addAddrArhive(String addr, bool onLoad = true, String value = "-");
String getAddrArhive(String addr);
float getAddrArhiveF(String addr);
void updateLocalStore(String, String);
void updateLocalStore(const String&, const String&, uint32_t);

BaseModule* _firstModel = nullptr;
BaseModule* _lastModel = nullptr;
BaseModule* _lastSensor = nullptr;
