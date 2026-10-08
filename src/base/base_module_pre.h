class BaseModule;

void renderModel(BaseModule*);
void loopModel(BaseModule*);
void loopModelFast(BaseModule*);
void haDiscoveryModel(BaseModule*, bool);
void navModel(BaseModule*, JsonDocument&);
bool httpModel(BaseModule*, String);
bool jsonModel(BaseModule*, String);
void valModel(BaseModule*, JsonDocument&);
String valModelStr(BaseModule*, bool);
void sendValModelResponse(BaseModule*, bool, bool&);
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
void DataSetStart(String, String, String, byte);
void DataSet(BaseModule*, String, String, String, byte);

void loopInitAddrArhive(BaseModule*);
void startInitAddrArhive();
void addAddrArhive(String addr, bool onLoad = true, String value = "-");
String getAddrArhive(String addr);
float getAddrArhiveF(String addr);
void updateLocalStore(String, String);

BaseModule* _firstModel = nullptr;
BaseModule* _lastModel = nullptr;
BaseModule* _lastSensor = nullptr;
