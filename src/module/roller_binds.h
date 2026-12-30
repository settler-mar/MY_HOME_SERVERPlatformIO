
/**
 * roller_binds module.  Roller-blind binds (buttons ↔ roller logic).
 *
 * https://www.mikrocontroller.net/attachment/378394/Problems_with_external_Interrupts.pdf
 *
 * Dependencies: UN_
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

struct ROLLER_BLINDS_STRUCT {
  uint8_t counter_pin;
  byte counter_type;
  uint8_t end_pin;
  byte end_type;
  String name;
};

#define ROLLER_BLINDS_INTERRUPT_CB(i)                                                                              \
  void ISR_PREFIX ROLLER_BLINDS_MODULE::_interrupt_counter##i() { roller_blinds_models[i]->interrupt_counter(); }; \
  void ISR_PREFIX ROLLER_BLINDS_MODULE::_interrupt_end##i() { roller_blinds_models[i]->interrupt_end(); };

#define ROLLER_BLINDS_INTERRUPT_SETUP(i)                                                                  \
  case i:                                                                                                 \
    if (data.counter_type){                                                                               \
      attachInterrupt(digitalPinToInterrupt(data.counter_pin), _interrupt_counter##i, data.counter_type); \
    }                                                                                                     \
    if (data.end_type){                                                                                   \
      attachInterrupt(digitalPinToInterrupt(data.end_pin), _interrupt_end##i, data.end_type);             \
    }                                                                                                     \
    break;

class ROLLER_BLINDS_MODULE : public BaseModule {
public:
  ROLLER_BLINDS_MODULE(ROLLER_BLINDS_STRUCT, byte);
  void loop();
  void loopFast();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

  static void _interrupt_counter0();
  void static _interrupt_end0();
#if ROLLER_BLINDS_COUNT > 1
  static void _interrupt_counter1();
  void static _interrupt_end1();
#endif
#if ROLLER_BLINDS_COUNT > 2
  static void _interrupt_counter2();
  void static _interrupt_end2();
#endif

  void interrupt_counter();
  void interrupt_end();

private:
  boolean configJson();
  boolean load();
  void init();
  boolean save(long maximum, byte position, const SignalAddress& up, const SignalAddress& down, const SignalAddress& source);
  bool settingsFields(JsonDocument& root, long maximum, byte position, const SignalAddress& up, const SignalAddress& down, const SignalAddress& source);
  bool settingsResponse(String& out, long maximum, byte position, const SignalAddress& up, const SignalAddress& down, const SignalAddress& source, bool update);
  int applySettings(JsonDocument& root, bool update, String* out = nullptr);
  bool parseNumber(JsonVariantConst value, long limit, long& result);
  bool parseNumber(const char* text, size_t size, long limit, long& result);
  long targetPosition(long maximum, byte position);
  bool selfModuleTarget(const SignalAddress& address);
  bool canMove();
  void stop();
  void move(boolean);
  int setPos(byte pos, bool from_local = false);

  String baseJson = "/pages_base/roller_binds.json";

  uint8_t counter_pin;
  byte counter_type;
  byte counter_cnt = 0;
  uint8_t end_pin;
  byte end_type;
  byte end_cnt = 0;
  uint8_t moto_dir;
  uint8_t moto_on;

  byte moto_dir_invert = 0;
  byte moto_on_invert = 0;

  volatile long count = 0; // текущая позиция
  byte pos = 0;
  volatile long end_pos = 0; // ожидаемая позиция
  volatile long max_pos = 0; // максимальная позиция
  volatile byte dir = true;  // направление

  volatile boolean has_move = false; // было перемещение
  volatile boolean on_test = false;  //режим калибровки
  volatile boolean is_move = false;  //идет движение
  volatile bool nead_stop = true;             // ожидает остановки

  bool recovered = false;
  bool settingsInvalid = false;
  bool calibrationPendingSave = false;

  SignalAddress addr_up = "lgpio-20.6";
  SignalAddress addr_down = "lgpio-20.7";
  SignalAddress addr_pos;
};

ROLLER_BLINDS_MODULE::ROLLER_BLINDS_MODULE(ROLLER_BLINDS_STRUCT data, byte index) {
  name = data.name;
  url = "roller-binds-" + PrintBytes(index);

  counter_pin = data.counter_pin;
  counter_type = data.counter_type;
  end_pin = data.end_pin;
  end_type = data.end_type;

  //moto_dir = data.moto_dir;
  //moto_on = data.moto_on;

  //pinMode (data.moto_dir, OUTPUT);
  //pinMode (data.moto_on, OUTPUT);
  pinMode(data.counter_pin, INPUT);
  pinMode(data.end_pin, INPUT);

  switch (index) {
    ROLLER_BLINDS_INTERRUPT_SETUP(0)
#if ROLLER_BLINDS_COUNT > 1
      ROLLER_BLINDS_INTERRUPT_SETUP(1)
#endif
#if ROLLER_BLINDS_COUNT > 2
      ROLLER_BLINDS_INTERRUPT_SETUP(2)
#endif
  }

  configJson();
  load();
  init();
}

void ROLLER_BLINDS_MODULE::stop() {
  if (!settingsInvalid) {
    if (addr_up.length()) pub_value(addr_up, 0);
    if (addr_down.length()) pub_value(addr_down, 0);
  }
  is_move = false;
}

void ROLLER_BLINDS_MODULE::interrupt_counter() {
  if (!is_move)
    return;

  has_move = true;
  if (dir) {
    if (count < INT32_MAX) count++;
    if (count >= end_pos) {
      //Serial.println("at pos. dir down");
      //stop();
      nead_stop = true;
    }
  }
  else {
    if (count > 0) count--;
    else if (on_test) {
      if (max_pos < INT32_MAX) max_pos++;
      else nead_stop = true;
    }
    if (on_test) return;
    if (count <= end_pos) {
      //Serial.println("at pos. dir up");
      //stop();
      nead_stop = true;
    }
  }
}

void ROLLER_BLINDS_MODULE::interrupt_end() {
  //Serial.println("interrupt_end");
  if (on_test) {
    max_pos = count < max_pos ? max_pos - count : 0;
  }count = 0;
  nead_stop = true;
  //stop();
}

void ROLLER_BLINDS_MODULE::move(boolean dir_) {
  dir = dir_;
  is_move = true;
  pub_value(addr_up, dir ? 255 : 0);
  pub_value(addr_down, dir ? 0 : 255);
  //digitalWrite(moto_dir, dir^moto_on_invert);
  //digitalWrite(moto_on, !moto_on_invert);
}

boolean ROLLER_BLINDS_MODULE::configJson() {
  DynamicJsonDocument JSON(4096);
  if (!loadJsonFile(baseJson, JSON) || !JSON.is<JsonObject>()) return false;
  if (!JSON["title"].set(name) || !JSON["url"].set("/" + url)) return false;
  for (JsonObject field : JSON["data"][0]["data"].as<JsonArray>()) {
    if (field["name"] == "max_pos" && !field["update"].set(url + ".mp")) return false;
  }
  return saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages);
}

bool ROLLER_BLINDS_MODULE::parseNumber(const char* text, size_t size, long limit, long& result) {
  if (!text || !size || strlen(text) != size) return false;
  long number = 0;
  for (size_t i = 0; i < size; i++) {
    int digit = text[i] - '0';
    if (digit < 0 || digit > 9 || digit > limit || number > (limit - digit) / 10) return false;
    number = number * 10 + digit;
  }
  if (number > limit) return false;
  result = number;
  return true;
}

bool ROLLER_BLINDS_MODULE::parseNumber(JsonVariantConst value, long limit, long& result) {
  if (value.is<long>()) {
    long number = value.as<long>();
    if (number < 0 || number > limit) return false;
    result = number;
    return true;
  }
  JsonString text = value.as<JsonString>();
  return parseNumber(text.c_str(), text.size(), limit, result);
}

long ROLLER_BLINDS_MODULE::targetPosition(long maximum, byte position) {
  // Avoid overflow when the calibrated count approaches INT32_MAX.
  return maximum / 255 * position + maximum % 255 * position / 255;
}

boolean ROLLER_BLINDS_MODULE::load() {
  DynamicJsonDocument root(2048);
  const String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200) {
    end_pos = targetPosition(max_pos, pos);
    count = end_pos;
    return true;
  }
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  return !settingsInvalid;
}

bool ROLLER_BLINDS_MODULE::settingsFields(JsonDocument& root, long maximum, byte position,
                                        const SignalAddress& up, const SignalAddress& down, const SignalAddress& source) {
  const char* keys[] = {"addr_up", "addr_down", "addr_pos"};
  const SignalAddress* routes[] = {&up, &down, &source};
  for (byte i = 0; i < 3; i++) {
    String text = routes[i]->text();
    if (text.length() != routes[i]->length() || !root[String(keys[i])].set(text)) return false;
  }
  return root[String("max_pos")].set(maximum) && root[String("pos")].set(position);
}

bool ROLLER_BLINDS_MODULE::save(long maximum, byte position, const SignalAddress& up,
                               const SignalAddress& down, const SignalAddress& source) {
  // Use the same capacity to save and reload the settings.
  DynamicJsonDocument root(2048);
  if (!settingsFields(root, maximum, position, up, down, source) ||
      !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) return false;
  recovered = false;
  calibrationPendingSave = false;
  return true;
}

bool ROLLER_BLINDS_MODULE::settingsResponse(String& out, long maximum, byte position,
                                          const SignalAddress& up, const SignalAddress& down,
                                          const SignalAddress& source, bool update) {
  DynamicJsonDocument response(3072);
  if (!settingsFields(response, maximum, position, up, down, source)) return false;
  response["calibration"] = 0;
  if (update) response["msg"] = "Data updated.";
  size_t size = response.overflowed() ? 0 : measureJson(response);
  return size && serializeJson(response, out) == size && out.length() == size;
}

bool ROLLER_BLINDS_MODULE::selfModuleTarget(const SignalAddress& address) {
  if (address.route() != SignalAddress::Route::Module) return false;
  // The module dispatcher accepts e<name>: and e/<name>:.
  size_t start = address[1] == '/' ? 2 : 1;
  if (address.length() <= start + url.length() || address[start + url.length()] != ':') return false;
  for (size_t i = 0; i < url.length(); i++) {
    if (address[start + i] != url[i]) return false;
  }
  return true;
}

bool ROLLER_BLINDS_MODULE::canMove() {
  if (settingsInvalid || nead_stop || on_test || addr_up.route() == SignalAddress::Route::Unknown ||
      addr_down.route() == SignalAddress::Route::Unknown || addr_up == addr_down ||
      addr_up == addr_pos || addr_down == addr_pos || selfModuleTarget(addr_up) || selfModuleTarget(addr_down)) return false;
  // A relay publication must not feed this module's position input.
  String local = "l" + url + ".pos";
  return local.length() == url.length() + 5 && addr_up != local && addr_down != local;
}

int ROLLER_BLINDS_MODULE::applySettings(JsonDocument& root, bool update, String* out) {
  if (!root.is<JsonObject>() || root.overflowed()) return 400;
  long maximum = max_pos, position = pos, calibration = 0;
  if (root.containsKey("max_pos") && !parseNumber(root["max_pos"], INT32_MAX, maximum)) return 400;
  const bool hasPosition = root.containsKey("pos") || (update && root.containsKey("count"));
  if (update && root.containsKey("pos") && root.containsKey("count")) return 400;
  if (hasPosition && !parseNumber(root[root.containsKey("pos") ? "pos" : "count"], 255, position)) return 400;
  if (update && root.containsKey("calibration") && !parseNumber(root["calibration"], 1, calibration)) return 400;

  const char* keys[] = {"addr_up", "addr_down", "addr_pos"};
  SignalAddress* current[] = {&addr_up, &addr_down, &addr_pos};
  SignalAddress next[3];
  bool settings = root.containsKey("max_pos");
  bool changed = maximum != max_pos;
  for (byte i = 0; i < 3; i++) {
    if (root.containsKey(keys[i])) {
      settings = true;
      JsonString text = root[keys[i]].as<JsonString>();
      if (text.isNull() || text.size() != strlen(text.c_str())) return 400;
      if (!next[i].set(text.c_str())) return 500;
    } else if (!next[i].tryCopy(*current[i])) return 500;
    if (i == 2 && next[i] == "lroller.pr") next[i].clear();
    if (next[i] != *current[i]) changed = true;
  }
  if (update) {
    // A settings form must never start motion. Accept an unchanged legacy pos.
    if (settings && hasPosition && position != pos) return 400;
    if (calibration && (changed || (hasPosition && !settings))) return 400;
    if (changed && (is_move || on_test || nead_stop)) return 409;
    const bool positionCommand = hasPosition && !settings;
    if (!out || !settingsResponse(*out, maximum, position, next[0], next[1], next[2], true)) return 500;
    if (calibration) {
      if (is_move || !canMove()) return 409;
      on_test = true;
      end_pos = max_pos;
      move(false);
      to_debug(2, "Start roller calibration");
      return 200;
    }
    if (positionCommand) return setPos((byte)position);
    if ((changed || (settings && calibrationPendingSave)) &&
        !save(maximum, pos, next[0], next[1], next[2])) return 500;
    if (!changed) return 200;
  }
  max_pos = maximum;
  pos = (byte)position;
  for (byte i = 0; i < 3; i++) {
    if (next[i] != *current[i]) *current[i] = std::move(next[i]);
  }
  return 200;
}

void ROLLER_BLINDS_MODULE::init() {
}

void ROLLER_BLINDS_MODULE::loopFast() {
  if (!counter_type) {
    byte d = digitalRead(counter_pin);
    if (!d) {
      counter_cnt = 0;
    }
    else {
#ifdef UN_drebizg
      if (counter_cnt < UN_drebizg) {
        counter_cnt++;
        if (counter_cnt == UN_drebizg) {
          interrupt_counter();
        }
      }
#else
      if (counter_cnt == 0) {
        counter_cnt = 1;
        interrupt_counter();
      }
#endif
    }
  }if (!end_type) {
    byte d = digitalRead(end_pin);
    if (!d) {
      end_cnt = 0;
    }
    else {
#ifdef UN_drebizg
      if (end_cnt < UN_drebizg) {
        end_cnt++;
        if (end_cnt == UN_drebizg) {
          interrupt_end();
        }
      }
#else
      if (end_cnt == 0) {
        end_cnt = 1;
        interrupt_end();
      }
#endif
    }
  }if (nead_stop) {
    nead_stop = false;
    stop();
  }
}

void ROLLER_BLINDS_MODULE::loop() {
  if (has_move) {
    //Serial.println(count);
    if (on_test) {
      ModelSendSocket(url + ".mp", String(max_pos));
    }  has_move = false;
  }if (!is_move && on_test) {
    on_test = false;
    //Serial.println("END COLEBRATION");
    calibrationPendingSave = !save(max_pos, pos, addr_up, addr_down, addr_pos);
    if (calibrationPendingSave) to_debug(3, "Failed to save roller calibration");
  }
}

bool ROLLER_BLINDS_MODULE::config_http(String url_) {
  if (url_ != "/" + url) return false;
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored roller settings\"}");
    return true;
  }
  String out;
  int status = 200;
  if (server.method() == HTTP_POST) {
    DynamicJsonDocument root(2048);
    root.to<JsonObject>();
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      if (key != "max_pos" && key != "pos" && key != "count" && key != "calibration" &&
          key != "addr_up" && key != "addr_down" && key != "addr_pos") continue;
      String text = server.arg(i);
      if (root.containsKey(key) || text.length() != strlen(text.c_str())) { status = 400; break; }
      if (!root[key].set(text)) { status = 500; break; }
    }
    if (status == 200) status = applySettings(root, true, &out);
  } else if (!settingsResponse(out, max_pos, pos, addr_up, addr_down, addr_pos, false)) status = 500;
  if (status != 200) server.send(status, "application/json", "{\"err\":\"Roller request failed\"}");
  else server.send(200, "text/html", out);
  return true;
}

void ROLLER_BLINDS_MODULE::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url + ".pos";
  data["type"] = "out.analog";
  data["val"] = pos;
  if (!settingsInvalid) data["mqtt"] = addr_pos;
  data["min"] = 0;
  data["max"] = 255;
}

void ROLLER_BLINDS_MODULE::dataIn(const String &addr, const String &val) {
  if (!addr.length() || (addr != addr_pos && addr != "l" + url + ".pos")) return;
  long position;
  if (parseNumber(val.c_str(), val.length(), 255, position))
    setPos((byte)position, addr != addr_pos);
}

int ROLLER_BLINDS_MODULE::setPos(byte pos_, bool from_local) {
  long new_pos = targetPosition(max_pos, pos_);
  if (!canMove()) return 409;
  if ((pos_ != pos || calibrationPendingSave) && !save(max_pos, pos_, addr_up, addr_down, addr_pos)) return 500;
  pos = pos_;
  // A limit interrupt can request STOP during the file write. Keep the saved
  // position, but do not start motion or replace the active target.
  if (!canMove()) return 409;
  if ((is_move && end_pos == new_pos) || (!is_move && count == new_pos)) return 200;
  end_pos = new_pos;
  if (count == end_pos) {
    stop();
    return 200;
  }
  move(end_pos > count);
  if (!from_local) ModelSetLocalStart(url + ".pos", pos);
  return 200;
}

ROLLER_BLINDS_MODULE* roller_blinds_models[ROLLER_BLINDS_COUNT];

ROLLER_BLINDS_INTERRUPT_CB(0)
#if ROLLER_BLINDS_COUNT > 1
ROLLER_BLINDS_INTERRUPT_CB(1)
#endif
#if ROLLER_BLINDS_COUNT > 2
ROLLER_BLINDS_INTERRUPT_CB(2)
#endif

void ROLLER_BLINDS_init() {
  //{3,RISING,4,RISING,"roller blinds"}
  ROLLER_BLINDS_STRUCT data[] = ROLLER_BLINDS;

  int cnt = COUNT(data);
  for (int i = 0; i < cnt; i++) {
    roller_blinds_models[i] = new ROLLER_BLINDS_MODULE(data[i], i);

    addModel(roller_blinds_models[i]);
  }
}
