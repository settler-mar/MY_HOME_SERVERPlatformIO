class BaseModule;

void normalizeValueTree(JsonVariant);
bool valueTreeHasCode(JsonVariantConst, const String&);
void valueTreeRemoveDuplicateCodes(JsonVariant, String*, uint16_t&);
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
#define WEB_VALUES_PAGE_CAPACITY webValuesCapacity
#endif
#ifdef WEB_VALUES_STATIC_BUFFER
// HTTP and the initial WebSocket snapshot run on the same server task.
StaticJsonDocument<WEB_VALUES_PAGE_CAPACITY> webValuesBuffer;
#endif
bool sendValModelResponse(BaseModule*, bool, bool&, JsonDocument&);
void pub_value(String, String);
void pub_value(String, byte, String);
void pub_value(String addr, double val) {
  pub_value(addr, String(val));
};
void pub_value(String addr, float val) {
  pub_value(addr, String(val));
};
void pub_value(String addr, unsigned char val) {
  pub_value(addr, 255, String(val));
}
void pub_value(String addr, int val) {
  pub_value(addr, 255, String(val));
}
void pub_value_t(String addr, unsigned int val);
void pub_value_t(String addr, String val);
void pub_value_t(String addr, byte j, String val);
void pub_value_t_send();
void DataSetStart(const String&, const String&, const String&, byte);
void DataSet(BaseModule*, const String&, const String&, const String&, byte);
void ModelSetLocalStart(String, String);
void ModelSetLocalStart(String, String, String, byte);
void ModelRefreshLocalStart(String, String);

void loopInitAddrArhive(BaseModule*);
void startInitAddrArhive();
void addAddrArhive(String addr, bool onLoad = true, String value = "-");
String getAddrArhive(String addr);
float getAddrArhiveF(String addr);
void updateLocalStore(String, String);

BaseModule* _firstModel = nullptr;
BaseModule* _lastModel = nullptr;
BaseModule* _lastSensor = nullptr;
