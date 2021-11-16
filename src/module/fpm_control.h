#define FPM_DEBUG_LEVEL 0
#include <FPM.h>
FPM finger(&SoftwareSerial0);
FPM_System_Params params;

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
  int16_t enroll_finger(int16_t fid);
  void empty_database(void);
  int deleteFingerprint(int fid);
  String finger_err_str(int p);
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
  sserial0.begin(57600);

  if (finger.begin()) {
    finger.readParams(&params);
    Serial.println("Found fingerprint sensor!");
    Serial.print("Capacity: "); Serial.println(params.capacity);
    Serial.print("Packet length: "); Serial.println(FPM::packet_lengths[params.packet_len]);
    finger.led_on();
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
  uint8_t p = finger.getImage();
  if (p != FPM_OK) {
    // finger.led_control(1, 100, 1, 3);
    // return -1;
    return;
  }

  p = finger.image2Tz();
  if (p != FPM_OK) {
    // finger.led_control(2, 100, 1, 3);
    // return -1;
    return;
  }

  p = finger.searchDatabase(&fid, &score);
  if (p != FPM_OK) {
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

String FPM_Model::finger_err_str(int p) {
  switch (p) {
  case FPM_OK:
    return "OK";
  case FPM_PACKETRECIEVEERR:
    return "Communication error!";
  case FPM_TIMEOUT:
    return "Timeout!";
  case FPM_READ_ERROR:
    return "Got wrong PID or length!";
  case FPM_DBCLEARFAIL:
    return "Could not clear database!";
  case FPM_BADLOCATION:
    return "Could not delete in that location";
  case FPM_FLASHERR:
    return "Error writing to flash";
  case FPM_IMAGEFAIL:
    return "Imaging error";
  case FPM_IMAGEMESS:
    return "Image too messy";
  case FPM_FEATUREFAIL:
    return "Could not find fingerprint features";
  case FPM_INVALIDIMAGE:
    return "Could not find fingerprint features";
  case FPM_ENROLLMISMATCH:
    return "Fingerprints did not match";
  default:
    return "Unknown error: 0x" + String(p, HEX);
  }
}

bool FPM_Model::get_free_id(int16_t* fid) {
  int16_t p = -1;
  for (int page = 0; page < (params.capacity / FPM_TEMPLATES_PER_PAGE) + 1; page++) {
    p = finger.getFreeIndex(page, fid);
    if (p == FPM_OK) {
      if (*fid != FPM_NOFREEINDEX) {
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
// bool FPM_Model::get_free_id(int16_t* fid) {
//   int16_t p = -1;
//   for (int page = 0; page < (params.capacity / FPM_TEMPLATES_PER_PAGE) + 1; page++) {
//     Serial.println("start getFreeIndex");
//     p = finger.getFreeIndex(page, fid);
//     Serial.println("getFreeIndex");
//     switch (p) {
//     case FPM_OK:
//       if (*fid != FPM_NOFREEINDEX) {
//         Serial.print("Free slot at ID ");
//         Serial.println(*fid);
//         return true;
//       }
//       break;
//     case FPM_PACKETRECIEVEERR:
//       Serial.println("Communication error!");
//       return false;
//     case FPM_TIMEOUT:
//       Serial.println("Timeout!");
//       return false;
//     case FPM_READ_ERROR:
//       Serial.println("Got wrong PID or length!");
//       return false;
//     default:
//       Serial.println("Unknown error!");
//       return false;
//     }
//     yield();
//   }

// Serial.println("No free slots!");
// return false;
// }

void FPM_Model::next_step() {
  mode_step++;
  mode_timer = millis() + 10 * 1000;
  ModelSetLocalStart(url + ".mode", modes_name());
}

void FPM_Model::empty_database(void) {
  int16_t p = finger.emptyDatabase();
  if (p == FPM_OK) {
    Serial.println("Database empty!");
  }
  else {
    Serial.println(finger_err_str(p));
  }
}

int FPM_Model::deleteFingerprint(int fid) {
  int p = -1;

  p = finger.deleteModel(fid);

  if (p == FPM_OK) {
    Serial.println("Deleted!");
    return p;
  }
  else {
    Serial.println(finger_err_str(p));
    return p;
  }
}

void FPM_Model::show_color(unsigned long color) {
  byte code = color >> 24 & 0xFF;
  if (code == 0) return;
  byte speed = color >> 16 & 0xFF;
  byte color_ = color >> 8 & 0xFF;
  byte time = color & 0xFF;
  finger.led_control(code, speed, color_, time); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
}

int16_t FPM_Model::enroll_finger(int16_t fid) {
  int16_t p;

  if (mode_step == 0) {
    p = finger.getImage();
    if (p == FPM_OK) {
      Serial.println("Image taken");
    }elif(p == FPM_NOFINGER) {
        // Serial.println(".");
      return p;
    }
    else {
      Serial.println(finger_err_str(p));
      return p;
    }
    yield();
    if (p == FPM_OK) {
      next_step();
      p = finger.image2Tz(1);
      if (p == FPM_OK) {
        Serial.println("Image converted");
      }
      else {
        Serial.println(finger_err_str(p));
        return p;
      }
      Serial.println("Remove finger");
      show_color(color_info);
      // finger.led_control(1, 10, 3, 1); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
    }
    else {
      return 0;
    }
  }
  // OK success!

  if (mode_step == 1) {
    if (mode_timer - 8 * 1000 > millis() and finger.getImage()) {
      next_step();
      Serial.println("Place same finger again");
      // finger.led_control(1, 30, 3, 1); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
    }
    else {
      return 0;
    }
  }

  if (mode_step == 2) {
    p = finger.getImage();
    if (p == FPM_OK) {
      Serial.println("Image taken");
      show_color(color_info);
    }elif(p == FPM_NOFINGER) {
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
  if (p == FPM_OK) {
    Serial.println("Image converted");
  }
  else {
    show_color(color_err);
    Serial.println(finger_err_str(p));
    return p;
  }

// OK converted!
  p = finger.createModel();
  if (p == FPM_OK) {
    Serial.println("Prints matched!");
    show_color(color_err);
    // finger.led_control(1, 50, 2, 3); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
    delay(2000);
    // wakeUp = false;
  }
  else {
    Serial.println(finger_err_str(p));
    if (p == FPM_ENROLLMISMATCH) {
      show_color(color_err);
      // finger.led_control(1, 50, 1, 3); // code(1-6),speed(1-255),color(1-R/2-B/3_P),time(1-255)
      delay(2000);
    }
    return p;
  }

  Serial.print("ID "); Serial.println(fid);
  p = finger.storeModel(fid);
  if (p == FPM_OK) {
    Serial.println("Stored!");
    start_create();
    return 0;
  }
  else {
    Serial.println(finger_err_str(p));
    return p;
  }
}

void FPM_Model::start_create() {
  int16_t fid_;
  if (not get_free_id(&fid_)) {
    Serial.println("No free slot in flash library!");
    return;
  }
  fid = fid_;

  mode = 1;
  mode_step = 0;
  mode_timer = millis() + 10 * 1000;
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
      int p = deleteFingerprint(fid);
      if (p == FPM_OK) {
        root["msg"] = "Finger remove";
      }
      else {
        root["err"] = finger_err_str(p);
      }

    }
    if (command == 1) {
      start_create();
      root["msg"] = mode ? "Press finger" : "No free slot";
    }
    if (command == 2) {
      empty_database();
      root["msg"] = "Finger datebase empty";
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
      uint64 color_ = StringToInt(server.arg("color_ok_color")) & 0xFF;
      if (color_ > 3) color_ = 1;
      uint64 time = StringToInt(server.arg("color_ok_time")) & 0xFF;
      color_ok = time + (color_ << 8) + (speed << 16) + (code << 24);
    }
    {
      uint64 code = StringToInt(server.arg("color_err_code")) & 0xFF;
      if (code > 6) code = 0;
      uint64 speed = StringToInt(server.arg("color_err")) & 0xFF;
      uint64 color_ = StringToInt(server.arg("color_err_color")) & 0xFF;
      if (color_ > 3) color_ = 1;
      uint64 time = StringToInt(server.arg("color_err_time")) & 0xFF;
      color_err = time + (color_ << 8) + (speed << 16) + (code << 24);
    }
    {
      uint64 code = StringToInt(server.arg("color_info_code")) & 0xFF;
      if (code > 6) code = 0;
      uint64 speed = StringToInt(server.arg("color_info")) & 0xFF;
      uint64 color_ = StringToInt(server.arg("color_info_color")) & 0xFF;
      if (color_ > 3) color_ = 1;
      uint64 time = StringToInt(server.arg("color_info_time")) & 0xFF;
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
    data["code"] = url + ".mode";
    data["type"] = "out.text";
    data["val"] = modes_name();
    // data["mqtt"] = addr_val;
  }
}


void FPM_Model_init() {
  addModel(new FPM_Model());
}