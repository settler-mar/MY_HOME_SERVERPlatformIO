#include <limits.h>

// Strict decimal values for the stored and HTTP settings.
inline bool owNumber(const char* text, size_t size, uint32_t maximum, uint32_t& value) {
  if (!text || !size) return false;
  value = 0;
  for (size_t i = 0; i < size; i++) {
    char c = text[i];
    if (c < '0' || c > '9' || uint32_t(c - '0') > maximum ||
        value > (maximum - uint32_t(c - '0')) / 10) return false;
    value = value * 10 + c - '0';
  }
  return true;
}

inline bool owNumber(JsonVariantConst field, uint32_t maximum, uint32_t& value) {
  if (field.is<uint32_t>()) {
    value = field.as<uint32_t>();
    return value <= maximum;
  }
  JsonString text = field.as<JsonString>();
  return owNumber(text.c_str(), text.size(), maximum, value);
}

inline bool owArg(const char* key, String& value, bool& present) {
  present = false;
  for (int i = 0; i < server.args(); i++) {
    if (server.argName(i) != key) continue;
    if (present) return false;
    present = true;
    value = server.arg(i);
    if (value.length() != strlen(value.c_str())) return false;
  }
  return true;
}

inline bool owStageInterval(JsonVariant& row, JsonVariant& response, bool& changed, int interval) {
  String text;
  bool present;
  uint32_t period;
  if (!owArg("interval", text, present)) return false;
  if (!present) return true;
  if (!owNumber(text.c_str(), text.length(), INT_MAX / T_PERIOD, period) ||
      period < MIN_INTERVAL) return false;
  changed = changed || period != uint32_t(interval);
  row["interval"] = period;
  response["interval"] = period;
  return true;
}

class OWModule {
public:
  OWModule(OneWire, byte*, JsonVariant);
  virtual ~OWModule() = default;

  OWModule* next() { return _next; }void next(OWModule* r) { _next = r; };

  bool is_this(byte*);                     //Проверяет этот ли это чип
  void selectThis();                        //Выбравть чип
  void getAddr(JsonVariant&);              //получение в JSON адреса
  byte getAddr(byte i) { return addr[i]; }; //получение одного байта
  byte* getAddr() { return addr; };         //получение адресса ввиде массива

  // Сверяем короткие имена на всех шинах до первой команды.
  virtual uint32_t portId() const = 0;
  virtual void startDevice() = 0;
#ifdef MQTT_CLIENT
  virtual void collectMqtt(MqttTopicSet &) {}
#endif
  bool available() const { return present && !conflict; }
  bool ambiguous() const { return conflict; }
  bool validSettings() const { return valid; }
  bool portAvailable() const {
    const uint32_t id = portId();
    if (!id) return false;
    for (auto *other = ports(); other; other = other->nextPort)
      if (other->portId() == id) return false;
    return true;
  }
  void registerPort(bool connected) {
    present = connected;
    const uint32_t id = portId();
    if (!id) conflict = true;
    for (auto *other = ports(); other; other = other->nextPort)
      if (other->portId() == id) conflict = other->conflict = true;
    nextPort = ports();
    ports() = this;
  }

  //Функции для чипов
  virtual bool stageParams(JsonVariant&, JsonVariant&, bool&) = 0;
  virtual void applyParams(JsonVariantConst) = 0;
  inline virtual void val(JsonVariant&) {};                                //получить данные для чипа с POST запроса
  virtual bool configParams(JsonVariant& c, byte is_local = 255) = 0;
  virtual bool saveParams(File) = 0;                                  //сохранить текущие параметры чипа в фаил
  inline virtual void loop() {};                                            //Оснонвой цикл программы
  inline virtual void mqttIn(String mqtt_full, String mqtt08, byte j, String val_s) {};
  inline virtual void addrIn(String addr_full, String val_s, String addr08, byte j) {};

  //Ретранслируем работу с портом
  byte ds_read() { return ds.read(); };
  void ds_write(byte d) { ds.write(d); }void ds_write(byte d, byte t) { ds.write(d, t); }

protected:
  bool valid = true;
  bool writeRoute(JsonVariant& row, const SignalAddress& route) {
    String text = route.text();
    return text.length() == route.length() && row["mqtt"].set(text);
  }

private:
  static OWModule*& ports() {
    static OWModule* first = nullptr;
    return first;
  }
  OWModule* _next = nullptr;
  OWModule* nextPort = nullptr;
  bool present = false;
  bool conflict = false;

  OneWire ds;
  byte addr[8];
};
