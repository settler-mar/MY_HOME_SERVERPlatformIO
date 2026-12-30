
/**
 * fpm_control module.  FPM10a optical fingerprint sensor (UART).
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#define FPM_DEBUG_LEVEL 0
#include <fpm.h>
FPM finger(&Serial2);
FPMSystemParams fpm_params;

class FPM_Model : public BaseModule {
public:
  FPM_Model();
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);

private:
  boolean configJson();
  boolean load();
  void init();
  void mode_live();
  void start_create();
  void next_step();
  bool readLed(const String& key, uint32_t& result);
  String modes_name();
  bool get_free_id(int16_t* fid);
  FPMStatus enroll_finger(int16_t fid);
  FPMStatus deleteFingerprint(int fid);
  String finger_err_str(FPMStatus p);
  void show_color(unsigned long color);

  String baseJson = "/pages_base/fpm.json";

  SignalAddress addr_val;
  SignalAddress addr_confidence;
  SignalAddress addr_err;

  unsigned long color_ok = 0x01C80203;  //1, 200, 2, 3
  unsigned long color_err = 0x01320103; //1, 50, 1, 3
  unsigned long color_info = 0x010f0303; //1 10 3 1
  byte err_cnt = 0;
  uint16_t fid = 65535;
  uint16_t score = 65535;
  byte mode = 0;
  uint64_t mode_timer = 0;
  byte mode_step = 0;
  boolean active = false;
  uint16_t last_error = 0;
};

FPM_Model::FPM_Model() {
  name = FPM_CONTROL;
  url = "fpm";

  configJson();
  load();
  init();
}

String FPM_Model::modes_name() {
  if (mode == 1) {
    String out = "registre: ";

    if (mode_step == 0) {
      out += "wait finger";
    }elif(mode_step == 1) {
      out += "remove finger";
    }elif(mode_step == 2) {
      out += "finger again";
    };
    return out;
  }
  return "live";
}

boolean FPM_Model::configJson() {
  tryLoad("FPM page", baseJson, JSON, 3068);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }serializeJson(JSON, configFile);
  return true;
}

boolean FPM_Model::load() {
  tryLoad("FPM load config", "/config/" + url + ".json", root, 1024);

  loadStr(addr_val, "addr_val", root);
  loadStr(addr_err, "addr_err", root);
  loadStr(addr_confidence, "addr_confidence", root);
  if (addr_val == "m/FPM_Model/val") addr_val.clear();
  if (addr_err == "m/FPM_Model/err") addr_err.clear();
  if (addr_confidence == "m/FPM_Model/confidence") addr_confidence.clear();
  loadInt(color_ok, "color_ok", root);
  loadInt(color_err, "color_err", root);
  loadInt(color_info, "color_info", root);

  return true;
}

bool FPM_Model::readLed(const String& key, uint32_t& result) {
  const char* suffix[] = {"_code", "", "_color", "_time"};
  const byte limit[] = {6, 255, 3, 255};
  result = 0;
  for (byte i = 0; i < 4; i++) {
    String text = server.arg(key + suffix[i]);
    if (!text.length() || text.length() > 3) return false;
    uint16_t value = 0;
    for (size_t j = 0; j < text.length(); j++) {
      if (text[j] < '0' || text[j] > '9') return false;
      value = value * 10 + text[j] - '0';
    }
    if (value > limit[i] || (i && !value)) return false;
    result = (result << 8) | value;
  }
  return true;
}

void FPM_Model::init() {
  Serial2.begin(57600);

  if (finger.begin()) {
    finger.readParams(&fpm_params);
    Serial.println("Found fingerprint sensor!");
    Serial.print("Capacity: "); Serial.println(fpm_params.capacity);
    Serial.print("Packet length: ");
    Serial.println(FPM::packetLengths[static_cast<uint16_t>(fpm_params.packetLen)]);
    finger.ledOn();
    active = true;
  }
  else {
    Serial.println("Did not find fingerprint sensor :(");
    return;
  }

  /* just to find out if your sensor supports the handshake command */
  if (finger.handshake()) {
    Serial.println("Handshake command is supported.");
  }
  else {
    Serial.println("Handshake command not supported.");
  }
}

void FPM_Model::mode_live() {
  FPMStatus p = finger.getImage();
  if (p != FPMStatus::OK) {
    // finger.ledConfigure(1, 100, 1, 3);
    // return -1;
    return;
  }

  p = finger.image2Tz();
  if (p != FPMStatus::OK) {
    // finger.ledConfigure(2, 100, 1, 3);
    // return -1;
    return;
  }

  p = finger.searchDatabase(&fid, &score);
  if (p != FPMStatus::OK) {
    // finger.led_control(2, 100, 1, 3);
    show_color(color_err);
    err_cnt++;
    if (err_cnt < 10)err_cnt = 10;
    ModelSetLocalStart(url + ".err", err_cnt);
    pub_value(addr_err, err_cnt);
    // return -2;
    return;
  }

  // found a match!
  // Serial.print("Found ID #"); Serial.print(fid);
  // Serial.print(" with confidence of "); Serial.println(score);
  // send command to turn on R503 led

  ModelSetLocalStart(url + ".val", fid);
  ModelSetLocalStart(url + ".conf", score);
  pub_value(addr_val, fid);
  pub_value(addr_confidence, score);

  show_color(color_ok);
  // finger.led_control(1, 200, 2, 3); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
  // wakeUp = false;
  // return;
  // return score;
}

String FPM_Model::finger_err_str(FPMStatus p) {
  last_error = static_cast<uint16_t>(p);
  switch (p) {
  case FPMStatus::OK:
    return "OK";
  case FPMStatus::PACKETRECIEVEERR:
    return "Communication error!";
  case FPMStatus::TIMEOUT:
    return "Timeout!";
  case FPMStatus::READ_ERROR:
    return "Got wrong PID or length!";
  case FPMStatus::DBCLEARFAIL:
    return "Could not clear database!";
  case FPMStatus::BADLOCATION:
    return "Could not delete in that location";
  case FPMStatus::FLASHERR:
    return "Error writing to flash";
  case FPMStatus::FPM_IMAGEFAIL:
    return "Imaging error";
  case FPMStatus::IMAGEMESS:
    return "Image too messy";
  case FPMStatus::FEATUREFAIL:
    return "Could not find fingerprint features";
  case FPMStatus::INVALIDIMAGE:
    return "Could not find fingerprint features";
  case FPMStatus::ENROLLMISMATCH:
    return "Fingerprints did not match";
  default:
    return "Unknown error: 0x" + String(static_cast<uint16_t>(p), HEX);
  }
}

bool FPM_Model::get_free_id(int16_t* fid) {
  for (int page = 0; page < (fpm_params.capacity / FPM_TEMPLATES_PER_PAGE) + 1; page++) {
    FPMStatus p = finger.getFreeIndex(page, fid);
    if (p == FPMStatus::OK) {
      // FPM v2 reports "no free index" via the id field (-1) rather than a status code.
      if (*fid >= 0) {
        Serial.print("Free slot at ID ");
        Serial.println(*fid);
        return true;
      }
    }
    else {
      Serial.println(finger_err_str(p));
      return false;
    }
    yield();
  }

  Serial.println("No free slots!");
  return false;
}

void FPM_Model::next_step() {
  mode_step++;
  mode_timer = millis() + 10 * 1000;
  ModelSetLocalStart(url + ".mode", modes_name());
}

FPMStatus FPM_Model::deleteFingerprint(int fid) {
  FPMStatus p = finger.deleteTemplate(fid);

  if (p == FPMStatus::OK) {
    Serial.println("Deleted!");
  }
  else {
    Serial.println(finger_err_str(p));
  }
  return p;
}

void FPM_Model::show_color(unsigned long color) {
  byte code = color >> 24 & 0xFF;
  if (code == 0) return;
  byte speed = color >> 16 & 0xFF;
  byte color_ = color >> 8 & 0xFF;
  byte time = color & 0xFF;
  finger.ledConfigure(code, speed, color_, time); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
}

FPMStatus FPM_Model::enroll_finger(int16_t fid) {
  FPMStatus p;

  if (mode_step == 0) {
    p = finger.getImage();
    if (p == FPMStatus::OK) {
      Serial.println("Image taken");
    }elif(p == FPMStatus::NOFINGER) {
        // Serial.println(".");
      return p;
    }
    else {
      Serial.println(finger_err_str(p));
      return p;
    }
    yield();
    next_step();
    p = finger.image2Tz(1);
    if (p == FPMStatus::OK) {
      Serial.println("Image converted");
    }
    else {
      Serial.println(finger_err_str(p));
      return p;
    }
    Serial.println("Remove finger");
    show_color(color_info);
    // finger.ledConfigure(1, 10, 3, 1); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
  }
  // OK success!

  if (mode_step == 1) {
    // Advance when the user has lifted their finger (NOFINGER) before the 8 s window closes.
    if (mode_timer - 8 * 1000 > millis() and finger.getImage() == FPMStatus::NOFINGER) {
      next_step();
      Serial.println("Place same finger again");
      // finger.ledConfigure(1, 30, 3, 1); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
    }
    else {
      return FPMStatus::OK;
    }
  }

  if (mode_step == 2) {
    p = finger.getImage();
    if (p == FPMStatus::OK) {
      Serial.println("Image taken");
      show_color(color_info);
    }elif(p == FPMStatus::NOFINGER) {
        //Serial.print(".");
      return p;
    }
    else {
      show_color(color_err);
      Serial.println(finger_err_str(p));
      return p;
    }

    yield();
  }

  // OK success!
  p = finger.image2Tz(2);
  if (p == FPMStatus::OK) {
    Serial.println("Image converted");
  }
  else {
    show_color(color_err);
    Serial.println(finger_err_str(p));
    return p;
  }

// OK converted!
  p = finger.generateTemplate();
  if (p == FPMStatus::OK) {
    Serial.println("Prints matched!");
    show_color(color_err);
    // finger.ledConfigure(1, 50, 2, 3); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
    delay(2000);
    // wakeUp = false;
  }
  else {
    Serial.println(finger_err_str(p));
    if (p == FPMStatus::ENROLLMISMATCH) {
      show_color(color_err);
      // finger.ledConfigure(1, 50, 1, 3); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
      delay(2000);
    }
    return p;
  }

  Serial.print("ID "); Serial.println(fid);
  p = finger.storeTemplate(fid);
  if (p == FPMStatus::OK) {
    start_create();
    return FPMStatus::OK;
  }
  else {
    Serial.println(finger_err_str(p));
    return p;
  }
}

void FPM_Model::start_create() {
  int16_t fid_ = 0;
  if (not get_free_id(&fid_)) {
    Serial.println("No free slot in flash library!");
    return;
  }
  fid = fid_;

  mode = 1;
  mode_step = 0;
  mode_timer = millis() + 60 * 1000;
  ModelSetLocalStart(url + ".mode", modes_name());
}

void FPM_Model::loop() {
  if (not active) return;
  if (mode == 0) {
    mode_live();
  }
  if (mode == 1) {
    if (mode_timer < millis()) { // если долго ждем то вернуть в состояние ожадания
      mode = 0;
      ModelSetLocalStart(url + ".mode", modes_name());
      return;
    }
    enroll_finger(fid);
  }
}

bool FPM_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("command")) {
    String action = server.arg("command");
    bool valid = server.method() == HTTP_POST && action.length() == 1 && action[0] >= '0' && action[0] <= '3';
    int commands = 0, slots = 0;
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      if (key == "command") commands++;
      else if (key == "finger") slots++;
      else if (key != "url") valid = false;
    }
    if (!valid || commands != 1 || slots > 1) {
      server.send(400, "application/json", "{\"err\":\"Invalid command\"}");
      return true;
    }
    byte command = action[0] - '0';
    if (mode == 1 && command != 3) {
      server.send(409, "application/json", "{\"err\":\"Enrollment in progress\"}");
      return true;
    }
    if (command == 0) {
      String slot = server.arg("finger");
      uint32_t index = 0;
      valid = slot.length() > 0 && slot.length() <= 5;
      for (size_t i = 0; valid && i < slot.length(); i++) {
        valid = slot[i] >= '0' && slot[i] <= '9';
        index = index * 10 + slot[i] - '0';
      }
      if (!valid || index >= fpm_params.capacity) {
        server.send(400, "application/json", "{\"err\":\"Invalid slot\"}");
        return true;
      }
      FPMStatus p = deleteFingerprint(index);
      if (p == FPMStatus::OK) {
        root["msg"] = "Finger remove";
      }
      else {
        root["err"] = finger_err_str(p);
      }

    }
    last_error = 0;
    if (command == 1) {
      start_create();
      if (mode) root["msg"] = "Press finger";
      else root["err"] = "No free slot available";
    }
    if (command == 2) {
      FPMStatus status = finger.emptyDatabase();
      if (status == FPMStatus::OK) root["msg"] = "Fingerprint database empty";
      else root["err"] = finger_err_str(status);
    }
    if (command == 3) {
      mode = 0;
      ModelSetLocalStart(url + ".mode", modes_name());
      root["msg"] = "Return to live";
    }
  }
  else if (server.method() == HTTP_POST && server.args()) {
    uint32_t ok, error, info;
    bool valid = readLed("color_ok", ok) && readLed("color_err", error) && readLed("color_info", info);
    for (int i = 0; valid && i < server.args(); i++) {
      String key = server.argName(i);
      for (int j = 0; j < i; j++)
        if (server.argName(j) == key) valid = false;
    }
    if (!valid) {
      server.send(400, "application/json", "{\"err\":\"Invalid LED settings\"}");
      return true;
    }
    root["addr_val"] = addr_val;
    root["addr_err"] = addr_err;
    root["addr_confidence"] = addr_confidence;
    root["color_ok"] = ok;
    root["color_err"] = error;
    root["color_info"] = info;
    if (!saveJsonFileAtomic("/config/" + url + ".json", root)) {
      server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
      return true;
    }
    color_ok = ok;
    color_err = error;
    color_info = info;
    root.clear();
    root["msg"] = "Data updated.";
  }

  root["val"] = 1;
  root["local_name"] = url;
  root["capacity"] = fpm_params.capacity;
  root["local_mode"] = url + ".mode";
  root["mode"] = modes_name();
  root["addr_val"] = addr_val;
  root["addr_err"] = addr_err;
  root["addr_confidence"] = addr_confidence;

  root["color_ok_code"] = color_ok >> 24 & 0xFF;
  root["color_ok"] = color_ok >> 16 & 0xFF;
  root["color_ok_color"] = color_ok >> 8 & 0xFF;
  root["color_ok_time"] = color_ok & 0xFF;

  root["color_err_code"] = color_err >> 24 & 0xFF;
  root["color_err"] = color_err >> 16 & 0xFF;
  root["color_err_color"] = color_err >> 8 & 0xFF;
  root["color_err_time"] = color_err & 0xFF;

  root["color_info_code"] = color_info >> 24 & 0xFF;
  root["color_info"] = color_info >> 16 & 0xFF;
  root["color_info_color"] = color_info >> 8 & 0xFF;
  root["color_info_time"] = color_info & 0xFF;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void FPM_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".val";
    data["type"] = "out.text";
    data["val"] = "-";
    data["mqtt"] = addr_val;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".conf";
    data["type"] = "out.text";
    data["val"] = "-";
    data["mqtt"] = addr_confidence;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".err";
    data["type"] = "out.text";
    data["val"] = err_cnt;
    data["mqtt"] = addr_err;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".cnt";
    data["type"] = "out.text";
    uint16_t template_cnt;
    finger.getTemplateCount(&template_cnt);
    data["val"] = template_cnt;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".capacity";
    data["type"] = "out.text";
    data["val"] = fpm_params.capacity;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".packet_len";
    data["type"] = "out.text";
    data["val"] = FPM::packetLengths[static_cast<uint16_t>(fpm_params.packetLen)];
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".mode";
    data["type"] = "out.text";
    data["val"] = modes_name();
    // data["mqtt"] = addr_val;
  }
}


void FPM_Model_init() {
  addModel(new FPM_Model());
}