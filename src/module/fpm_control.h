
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
  boolean save();
  String modes_name();
  bool get_free_id(int16_t* fid);
  FPMStatus enroll_finger(int16_t fid);
  void empty_database(void);
  FPMStatus deleteFingerprint(int fid);
  String finger_err_str(FPMStatus p);
  void show_color(unsigned long color);

  String baseJson = "/pages_base/fpm.json";

  String addr_val = "m/FPM_Model/val";
  String addr_confidence = "m/FPM_Model/confidence";
  String addr_err = "m/FPM_Model/err";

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
  loadInt(color_ok, "color_ok", root);
  loadInt(color_err, "color_err", root);
  loadInt(color_info, "color_info", root);

  return true;
}

bool FPM_Model::save() {
  DynamicJsonDocument root(1024);

  varToDict(addr_val, "addr_val", root);
  varToDict(addr_err, "addr_err", root);
  varToDict(addr_confidence, "addr_confidence", root);
  varToDict(color_ok, "color_ok", root);
  varToDict(color_err, "color_err", root);
  varToDict(color_info, "color_info", root);

  trySave("FPM save config", "/config/" + url + ".json", root);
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

void FPM_Model::empty_database(void) {
  FPMStatus p = finger.emptyDatabase();
  if (p == FPMStatus::OK) {
    Serial.println("Database empty!");
  }
  else {
    Serial.println(finger_err_str(p));
  }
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
    byte command = StringToInt(server.arg("command"));
    if (command == 0) {
      fid = StringToInt(server.arg("finger"));
      FPMStatus p = deleteFingerprint(fid);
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
      root["msg"] = mode ? "Press finger" : finger_err_str(static_cast<FPMStatus>(last_error));
    }
    if (command == 2) {
      empty_database();
      root["msg"] = last_error ? finger_err_str(static_cast<FPMStatus>(last_error)) : "Finger datebase empty";
    }
    if (command == 3) {
      mode = 0;
      ModelSetLocalStart(url + ".mode", modes_name());
      root["msg"] = "Return to live";
    }
  }
  if (server.hasArg("addr_val")) {
    addr_val = server.arg("addr_val");
    addr_err = server.arg("addr_err");
    addr_confidence = server.arg("addr_confidence");

    {
      uint64_t code = StringToInt(server.arg("color_ok_code")) & 0xFF;
      if (code > 6) code = 0;
      uint64_t speed = StringToInt(server.arg("color_ok")) & 0xFF;
      uint64_t color_ = StringToInt(server.arg("color_ok_color")) & 0xFF;
      if (color_ > 3) color_ = 1;
      uint64_t time = StringToInt(server.arg("color_ok_time")) & 0xFF;
      color_ok = time + (color_ << 8) + (speed << 16) + (code << 24);
    }
    {
      uint64_t code = StringToInt(server.arg("color_err_code")) & 0xFF;
      if (code > 6) code = 0;
      uint64_t speed = StringToInt(server.arg("color_err")) & 0xFF;
      uint64_t color_ = StringToInt(server.arg("color_err_color")) & 0xFF;
      if (color_ > 3) color_ = 1;
      uint64_t time = StringToInt(server.arg("color_err_time")) & 0xFF;
      color_err = time + (color_ << 8) + (speed << 16) + (code << 24);
    }
    {
      uint64_t code = StringToInt(server.arg("color_info_code")) & 0xFF;
      if (code > 6) code = 0;
      uint64_t speed = StringToInt(server.arg("color_info")) & 0xFF;
      uint64_t color_ = StringToInt(server.arg("color_info_color")) & 0xFF;
      if (color_ > 3) color_ = 1;
      uint64_t time = StringToInt(server.arg("color_info_time")) & 0xFF;
      color_info = time + (color_ << 8) + (speed << 16) + (code << 24);
    }
    if (!save()) {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else {
      root["msg"] = "Data updated.";
    }
  }

  root["val"] = 1;
  root["local_name"] = url;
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