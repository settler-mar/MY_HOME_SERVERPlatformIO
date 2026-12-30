
/**
 * pca9685_ module.  PCA9685 16-ch PWM driver (I2C).
 *
 * Parameters:
 *   PCA9685_NAME                 — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#define PCA9685_MAX_VALUE 0xFFF
#define PCA9685_FULL_ON 0xFFF
#define PCA9685_FULL_OFF 0x0

class PCA9685Model : public BaseModule {
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    if (!settingsInvalid) {
      out.add(mqtt_analog, "/#");
      out.add(mqtt_d, "/#");
    }
  }
#endif
  PCA9685Model(uint8_t addr_, String name_ = "PCA9685");
  PCA9685Model(String name_ = "PCA9685");
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &, const String &, byte);
  void loop();

private:
  bool recovered = false;
  bool settingsInvalid = false;
  byte publishingChannel = 255;
  bool publishingAnalog = false;
  word publishingValue = 0;
  PCA9685 PCA;

  void configJson();
  void init();
  void load();
  int applySettings(JsonDocument&, bool, String* = nullptr);
  bool settingsResponse(const SignalAddress&, const SignalAddress&, const byte*, word, String&, bool);
  bool parseNumber(const char*, size_t, word, word&);
  bool parseNumber(JsonVariantConst, word, word&);
  void publishChannel(byte, bool, word);
  void updateOutPin(byte, String,bool = false);
  void updateOutPin(byte,bool = false);
  void updateOutSt(byte, String,bool = false);

  //	установка	параметров для сервопривода
  //(№ выхода от 0 до 15,
  //максимальный угол поворота от 1° до 360°,
  //коэффициент заполнения от 0 до 4095 для угла 0°,
  //коэффициент заполнения от 0 до 4095 для максимального угла поворота)
  void servoSet(byte, word, word, word, word);
  void servoSet(byte, byte);

  String baseJson = "/pages_base/pca9685.json";
  uint8_t addr;
  word level[16];
  byte type[16];
  word state = 0;
  word mode = 0;
  word timer[16] = {};

  word PCA_uint_ANGLE[16];     //	максимальный угол поворота
  word PCA_uint_ANGLE_MIN[16]; //	коэффициент заполнения для угла 0°
  word PCA_uint_ANGLE_MAX[16]; //	коэффициент заполнения для максимального угла
  word PCA_uint_ANGLE_OFF[16]; //	коэффициент заполнения для максимального угла

  SignalAddress mqtt_analog;
  SignalAddress mqtt_d;
  byte is_init = 0;
};

PCA9685Model::PCA9685Model(uint8_t addr_, String name_) {
  name = name_;
  addr = addr_;
  init();
}

PCA9685Model::PCA9685Model(String name_) {
  name = name_;
  addr = 0x40;
  init();
}


void PCA9685Model::init() {
  url = "pca9685-" + PrintBytes(addr);

  Wire.beginTransmission(addr?addr:0x7f);
  is_init = not Wire.endTransmission();

  PCA.resetDevices();
  PCA.init(addr);          // Address pins A5-A0 set to B010101
  PCA.setPWMFrequency(50); // Default is 200Hz, supports 24Hz to 1526Hz
  for (byte i = 0; i < 16; i++) {
    level[i] = 0;
    type[i] = 0;
  }configJson();

  load();

  mqttRequestTopics();

  for (byte i = 0; i < 16; i++) {
    servoSet(i, type[i]);
    if (is_init && !settingsInvalid) PCA.setChannelPWM(i, PCA_uint_ANGLE_OFF[i]);
  }

  to_debug(2, "PCA9685(" + PrintBytes(addr) + ") init", String(name));
}

void PCA9685Model::configJson() {
  DynamicJsonDocument JSON(4096);
  if (!loadJsonFile(baseJson, JSON) || !JSON.is<JsonObject>() ||
      !JSON["title"].set(name) || !JSON["url"].set("/" + url) ||
      !saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages)) {
    to_debug(3, "Failed to generate PCA9685 page");
  }
}

void PCA9685Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");

  word val = 1;
  for (int j = 0; j < 16; j++) {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".d." + String(j);
    data["type"] = "out.didgi";

    if (val & state) {
      data["val"] = 255;
    }
    else {
      data["val"] = 0;
    }
    if (!settingsInvalid && !mqtt_d.empty()) data["mqtt"] = mqtt_d.text() + "/" + String(j);
    val = val * 2;
  }

  val = 1;
  for (int j = 0; j < 16; j++) {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".analog." + String(j);
    data["type"] = "out.analog";

    if (val & state) {
      data["val"] = level[j];
    }
    else {
      data["val"] = 0;
    }

    data["min"] = 0;
    data["max"] = PCA_uint_ANGLE[j];
    if (!settingsInvalid && !mqtt_analog.empty()) data["mqtt"] = mqtt_analog.text() + "/" + String(j);

    val = val * 2;
  }
}

void PCA9685Model::servoSet(byte i, byte j) {
  switch (j) {
  // PCA_uint_ANGLE  PCA_uint_ANGLE_MIN  PCA_uint_ANGLE_MAX  MODE
  case 0:
    servoSet(i, 4095, 0, 4095, 0);
    break; //Обычный PWM
  case 1:
    servoSet(i, 4095, 0, 4095, 4095);
    break; //Инвертированный PWM
  case 2:
    servoSet(i, 180, 127, 540, 0);
    break; //SERVO SG90 0-180
  //case 2:		servoSet(i, 180, 150, 555,0); break; //SERVO MG90 0-180
  case 3:
    servoSet(i, 180, 114, 510, 0);
    break; //SERVO MG90S 0-180
  case 4:
    servoSet(i, 180, 130, 515, 0);
    break; //SERVO MG996R 0-180
  case 5:
    servoSet(i, 180, 140, 490, 0);
    break; //SERVO FutabaS3003 0-180
  case 6:
    servoSet(i, 255, 0, 4095, 0);
    break; //N-type 0-255
  case 7:
    servoSet(i, 255, 4095, 0, 4095);
    break; //P-type 0-255
  }
}

// установка параметров для сервопривода
void PCA9685Model::servoSet(byte i, word j, word a, word b, word o) {
  //uint8_t k=i;
  //if(i>=16||j==0||j>360||a>4095||b>4095||b==0){return;} 	//	игнорируем команду
  byte n = i;
  //for(int n=k; n<=i; n++){
  PCA_uint_ANGLE[n] = j;
  PCA_uint_ANGLE_MIN[n] = a;
  PCA_uint_ANGLE_MAX[n] = b;
  PCA_uint_ANGLE_OFF[n] = o;
  level[n] = j / 2;
  //}// применяем значения максимального угла поворота и коэффициентов заполнения для крайних положений сервопривода
}

bool PCA9685Model::parseNumber(const char* text, size_t size, word limit, word& result) {
  if (!text || !size || strlen(text) != size) return false;
  uint32_t n = 0;
  for (size_t i = 0; i < size; i++) {
    int digit = text[i] - '0';
    if (digit < 0 || digit > 9 || digit > limit || n > (limit - digit) / 10) return false;
    n = n * 10 + digit;
  }
  result = n;
  return true;
}

bool PCA9685Model::parseNumber(JsonVariantConst value, word limit, word& result) {
  if (value.is<word>()) {
    word n = value.as<word>();
    if (n > limit) return false;
    result = n;
    return true;
  }
  JsonString text = value.as<JsonString>();
  return parseNumber(text.c_str(), text.size(), limit, result);
}

// Only ignore the synchronous echo of this exact local publication.
void PCA9685Model::publishChannel(byte j, bool analog, word value) {
  byte oldChannel = publishingChannel;
  bool oldAnalog = publishingAnalog;
  word oldValue = publishingValue;
  publishingChannel = j;
  publishingAnalog = analog;
  publishingValue = value;
  ModelSetLocalStart(url + (analog ? ".analog." : ".d.") + String(j), uint32_t(value));
  publishingChannel = oldChannel;
  publishingAnalog = oldAnalog;
  publishingValue = oldValue;
}

void PCA9685Model::updateOutPin(byte j, String val_s, bool is_local) {
  word v;
  if (!parseNumber(val_s.c_str(), val_s.length(), UINT16_MAX, v)) return;
  if (v > PCA_uint_ANGLE[j]) v = PCA_uint_ANGLE[j];
  if (PCA_uint_ANGLE_OFF[j] & 2) v = PCA_uint_ANGLE[j] - v;
  if ((state & (1U << j)) && level[j] == v) return;
  level[j] = v;
  updateOutPin(j, is_local);
}

void PCA9685Model::updateOutPin(byte j, bool is_local) {
  word v = mapW(level[j], 0, PCA_uint_ANGLE[j], PCA_uint_ANGLE_MIN[j], PCA_uint_ANGLE_MAX[j]);
  word s = 1U << j;
  state |= s;
  if (is_init) PCA.setChannelPWM(j, v);
  timer[j] = 0;
  if (!is_local) {
    publishChannel(j, false, 255);
    publishChannel(j, true, state & s ? level[j] : 0);
  }
}

void PCA9685Model::updateOutSt(byte j, String val_s, bool is_local) {
  word command;
  if (!parseNumber(val_s.c_str(), val_s.length(), UINT16_MAX, command)) return;
  word s = 1U << j;
  if (!command) {
    bool active = state & s;
    state &= ~s;
    timer[j] = 0;
    if (is_init) PCA.setChannelPWM(j, PCA_uint_ANGLE_OFF[j] & 1 ? PCA9685_MAX_VALUE : PCA9685_FULL_OFF);
    if (!is_local || active) {
      publishChannel(j, false, 0);
      if (!(state & s)) publishChannel(j, true, 0);
    }
  } else {
    s = PCA_uint_ANGLE_OFF[j] & 1 ? PCA9685_MAX_VALUE : PCA9685_FULL_OFF;
    if (s == level[j]) level[j] = PCA_uint_ANGLE_MAX[j] / 2;
    updateOutPin(j, is_local);
  }
}

void PCA9685Model::dataIn(const String &addr, const String &val, const String &addr08, byte j) {
  if (j >= 16 || !addr08.length()) return;
  bool localAnalog = addr08 == "l" + url + ".analog";
  bool localDigital = addr08 == "l" + url + ".d";
  if (j == publishingChannel && ((localAnalog && publishingAnalog) || (localDigital && !publishingAnalog)) &&
      val == String(publishingValue)) return;
  bool analog = !mqtt_analog.empty() && addr08 == mqtt_analog;
  bool digital = !mqtt_d.empty() && addr08 == mqtt_d;
  // Canonical OFF takes precedence over an overlapping legacy analog prefix.
  if (localDigital || (!localAnalog && digital)) {
    if ((!settingsInvalid && (localDigital || !analog)) || val == "0") updateOutSt(j, val, localDigital && !digital);
  } else if (!settingsInvalid && (localAnalog || analog)) {
    updateOutPin(j, val, localAnalog && !analog);
  }
}

bool PCA9685Model::settingsResponse(const SignalAddress& analog, const SignalAddress& digital,
                                   const byte* types, word mask, String& out, bool update) {
  DynamicJsonDocument root(3072);
  String a = analog.text(), d = digital.text();
  if (a.length() != analog.length() || d.length() != digital.length() ||
      !root["mqtt_analog"].set(a) || !root["mqtt_d"].set(d)) return false;
  root["mode"] = mask;
  JsonArray values = root.createNestedArray("type");
  JsonArray rows = root.createNestedArray("type_type");
  JsonArray modes = root.createNestedArray("type_mode");
  for (byte i = 0; i < 16; i++) {
    if (!values.add(types[i]) || !rows.add(types[i])) return false;
    if ((mask & (1U << i)) && !modes.add(word(1U << i))) return false;
  }
  root["addr_analog"] = url + ".analog";
  root["addr_d"] = url + ".d";
  root["id"] = addr;
  if (update) root["msg"] = "Data updated.";
  size_t size = root.overflowed() ? 0 : measureJson(root);
  return size && serializeJson(root, out) == size && out.length() == size;
}

int PCA9685Model::applySettings(JsonDocument& root, bool persist, String* out) {
  if (!root.is<JsonObject>() || root.overflowed()) return 400;
  const char* keys[] = {"mqtt_analog", "mqtt_d"};
  SignalAddress* current[] = {&mqtt_analog, &mqtt_d};
  SignalAddress next[2];
  byte types[16];
  memcpy(types, type, sizeof(types));
  word mask = mode;
  for (byte i = 0; i < 2; i++) {
    if (!root.containsKey(keys[i])) {
      if (persist && !next[i].tryCopy(*current[i])) return 500;
      continue;
    }
    JsonString text = root[keys[i]].as<JsonString>();
    if (text.isNull() || strlen(text.c_str()) != text.size()) return 400;
    if (!next[i].set(text.c_str())) return 500;
  }
  if (next[0] == "/home/" + url + "/analog") next[0].clear();
  if (next[1] == "/home/" + url + "/d") next[1].clear();
  if (root.containsKey("type")) {
    JsonArrayConst rows = root["type"].as<JsonArrayConst>();
    if (rows.isNull() || rows.size() > 16 || (persist && rows.size() != 16)) return 400;
    byte i = 0;
    for (JsonVariantConst row : rows) {
      word n;
      if (!parseNumber(row, 7, n)) return 400;
      types[i++] = n;
    }
  }
  if (root.containsKey("mode") && !parseNumber(root["mode"], UINT16_MAX, mask)) return 400;
  bool routesChanged = next[0] != mqtt_analog || next[1] != mqtt_d;
  word affected = mask ^ mode;
  for (byte i = 0; i < 16; i++) if (types[i] != type[i]) affected |= 1U << i;
  if (persist) {
    if (routesChanged && ((!next[0].empty() && next[0] == next[1]) ||
        next[0] == "l" + url + ".d" || next[1] == "l" + url + ".analog" ||
        next[0] == "e" + url + ":" + url + ".d" || next[0] == "e/" + url + ":" + url + ".d" ||
        next[1] == "e" + url + ":" + url + ".analog" || next[1] == "e/" + url + ":" + url + ".analog")) return 400;
    if ((routesChanged && state) || (affected & state)) return 409;
    bool changed = routesChanged || affected;
    if (!out || !settingsResponse(next[0], next[1], types, mask, *out, changed || recovered)) return 500;
    if (changed || recovered) {
      root.clear();
      for (byte i = 0; i < 2; i++) {
        String text = next[i].text();
        if (text.length() != next[i].length() || !root[String(keys[i])].set(text)) return 500;
      }
      JsonArray rows = root.createNestedArray(String("type"));
      for (byte value : types) if (!rows.add(value)) return 500;
      if (!root[String("mode")].set(mask) || !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) return 500;
      recovered = false;
    }
  }
  for (byte i = 0; i < 2; i++) *current[i] = std::move(next[i]);
  for (byte i = 0; i < 16; i++) {
    if (type[i] == types[i]) continue;
    type[i] = types[i];
    servoSet(i, type[i]);
    timer[i] = 0;
  }
  mode = mask;
  if (persist && routesChanged) mqttRequestTopics();
  return 200;
}

bool PCA9685Model::config_http(String url_) {
  if (url_ != "/" + url) return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored PCA9685 settings\"}");
    return true;
  }
  String out;
  int status = 200;
  if (server.method() == HTTP_POST) {
    DynamicJsonDocument root(2048);
    root.to<JsonObject>();
    word mask = 0;
    byte modeRows = 0, typeRows = 0;
    bool scalarMode = false;
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i), value = server.arg(i);
      if (key == "type_type[]") {
        word n;
        if (typeRows >= 16 || !parseNumber(value.c_str(), value.length(), 7, n)) { status = 400; break; }
        if (!typeRows++) root.createNestedArray("type");
        if (!root["type"].as<JsonArray>().add(n)) { status = 500; break; }
      } else if (key == "mode" || key == "type_mode") {
        if (scalarMode || modeRows || !parseNumber(value.c_str(), value.length(), UINT16_MAX, mask)) { status = 400; break; }
        scalarMode = true;
      } else if (key == "type_mode[]") {
        word n = 0;
        if (scalarMode || modeRows++ >= 16 || (value.length() && !parseNumber(value.c_str(), value.length(), UINT16_MAX, n)) ||
            (n && ((n & (n - 1)) || (mask & n)))) { status = 400; break; }
        mask |= n;
      } else if (key == "mqtt_analog" || key == "mqtt_d") {
        if (root.containsKey(key) || strlen(value.c_str()) != value.length()) { status = 400; break; }
        if (!root[key].set(value)) { status = 500; break; }
      }
    }
    if (status == 200 && (scalarMode || modeRows) && !root["mode"].set(mask)) status = 500;
    if (status == 200) status = applySettings(root, true, &out);
  } else if (!settingsResponse(mqtt_analog, mqtt_d, type, mode, out, false)) status = 500;
  if (status != 200) server.send(status, "application/json", "{\"err\":\"PCA9685 request failed\"}");
  else server.send(200, "text/html", out);
  return true;
}

void PCA9685Model::load() {
  DynamicJsonDocument root(2048);
  const String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200) return;
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (settingsInvalid) to_debug(3, "PCA9685 read config", "Invalid stored settings");
}

void PCA9685Model::loop() {
  word active = mode & state;
  for (byte j = 0; active && j < 16; j++) {
    if (active & (1U << j)) {
      if (++timer[j] >= pulse_perion) updateOutSt(j, "0");
    }
  }
}

void PCA9685Model_init() {
  constexpr uint8_t PCA9685_[] = PCA9685_ADDR;
#ifdef PCA9685_NAME
  const String NAME_[] = PCA9685_NAME;
#endif

  int cnt = COUNT(PCA9685_);
  for (int i = 0; i < cnt; i++) {
#ifdef PCA9685_NAME
    addModel(new PCA9685Model(PCA9685_[i], NAME_[i]));
#else
    addModel(new PCA9685Model(PCA9685_[i]));
#endif
  }
}
