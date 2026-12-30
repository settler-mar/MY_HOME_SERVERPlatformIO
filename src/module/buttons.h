
/**
 * buttons module.  Short-press button inputs.
 *
 * Dependencies: BTN_MIN_INTERVAL
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "button_settings.h"

#define btn_max_list ButtonSettings::maxButtons
#ifndef BTN_MIN_INTERVAL
#define BTN_MIN_INTERVAL 2
#endif

class BUTTON_Model : public BaseModule {
public:
  BUTTON_Model(String _name = "button", byte i = 0);
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

private:
  boolean configJson();
  boolean load();
  void init();
  void print();

  String baseJson = "/pages_base/buttons.json";

  bool settingsInvalid = false;
  bool recovered = false;
  byte btn_cnt = 0;
  String off_str[btn_max_list];
  SignalAddress btn_addr[btn_max_list];
  byte long_after = 10;
  byte long_period = 5;
  byte max_pause = 5;
  byte method_send = 0;
  byte method_long = 0;

  byte processed_i = 0;
  byte has_pressed = 0;
  byte key_map[3];
  byte last_key = 0;
  bool long_map[3];
  int is_pressed[btn_max_list];
  int time_click;
  bool isLong = false;
  bool isPress = false;
  byte wait_pause = 0;
  bool isDouble = false;

  SignalAddress addr_out;
  String out = "";
};

BUTTON_Model::BUTTON_Model(String _name, byte i) {
  name = _name;
  url = "button" + String(i);
  configJson();
  load();
  init();
}

void BUTTON_Model::print() {
  if (!processed_i || processed_i > btn_max_list) return;
  out = "";
  if (isDouble && processed_i >= 2) {
    out += "W";
    if (isLong && method_long != 2)
      out += "L";
    out += min(key_map[0], key_map[1]);
    out += max(key_map[0], key_map[1]);
  }
  else {
    if (method_long == 1 && isLong) {
      out += "L";
    }  for (byte i = 0; i < processed_i; i++) {
      if (i > 0)
        out += "_";
      if (method_long == 0 && long_map[i]) {
        out += "L";
      }    out += key_map[i];
    }
  }ModelSetLocalStart(url, out);
  if (addr_out.empty()) return;
  if (method_send == 0) {
    pub_value(addr_out + out, 255);
  }
  else {
    pub_value(addr_out, out);
  }//Serial.println(out);
}

boolean BUTTON_Model::configJson() {
  return ButtonSettings::page(baseJson, url, name);
}

boolean BUTTON_Model::load() {
  ButtonSettings::Field fields[] = {{"long_after", long_after, 255}, {"long_period", long_period, 255},
                                    {"method_send", method_send, 1},
                                    {"max_pause", max_pause, 255}, {"method_long", method_long, 2}};
  settingsInvalid = !ButtonSettings::load("/config/" + url + ".json", addr_out, btn_addr,
                                          off_str, btn_cnt, fields, sizeof(fields) / sizeof(fields[0]), recovered);
  if (addr_out == "m/button/st") addr_out.clear();
  return !settingsInvalid;
}

void BUTTON_Model::init() {
  processed_i = 0;
  has_pressed = 0;
  wait_pause = 0;
  time_click = 0;
  isLong = false;
  isPress = false;
  isDouble = false;
  for (int j = 0; j < btn_max_list; j++) {
    is_pressed[j] = -1;
  }
}

void BUTTON_Model::loop() {
  if (settingsInvalid) return;
  if (wait_pause > 0) {
    wait_pause--;
    if (wait_pause == 0) {
      if (has_pressed == 0) {
        if (isPress or isLong) {
          //  Serial.print("!"); //не нужно слать
        }
        else {
       // Serial.print("end: ");
          print();
        }      init();
        // Serial.println();
      }
      else {
     // Serial.print("start_press: ");
        isPress = true;
        print();
      }
    }
  }if (has_pressed == 0)
    return;

  if (processed_i && processed_i <= btn_max_list && last_key < btn_cnt && is_pressed[last_key] != -1) {
    if (time_click <= long_after) time_click++;
    if (time_click > long_after) {
      time_click -= long_period;
      long_map[processed_i - 1] = true;
      isLong = true;
      // Serial.print("long:");
      print();
    }
  }
}

bool BUTTON_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  ButtonSettings::Field fields[] = {{"long_after", long_after, 255}, {"long_period", long_period, 255},
                                    {"method_send", method_send, 1},
                                    {"max_pause", max_pause, 255}, {"method_long", method_long, 2}};
  String out;
  bool changed = false;
  int status = ButtonSettings::request("/config/" + url + ".json", addr_out, btn_addr,
                                       off_str, btn_cnt, fields, sizeof(fields) / sizeof(fields[0]),
                                       recovered, settingsInvalid, out, changed);
  if (status == 200) {
    if (changed) init();
    server.send(200, "text/html", out);
  } else {
    server.send(status, "application/json", "{\"err\":\"Button settings unavailable or invalid\"}");
  }
  return true;
}

void BUTTON_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = out;
  if (!settingsInvalid) data["mqtt"] = addr_out;
}

void BUTTON_Model::dataIn(const String &addr, const String &val) {
  if (settingsInvalid) return;
  for (byte i = 0; i < btn_cnt; i++) {
    if (!btn_addr[i].empty() && addr == btn_addr[i]) {
      if (val == off_str[i]) {
        // Serial.print("up:");
        // Serial.print(is_pressed[i]!=-1?"+":"-");
        // Serial.println(i);
        if (is_pressed[i] != -1) {
          is_pressed[i] = -1;
          wait_pause = max_pause;
          if (has_pressed > 0)
            has_pressed--;
          if (has_pressed > 0 && isPress && last_key == i) {
            if (isLong) {
              isLong = false;
            }
            else {
//Serial.print("press:");
              print();
            }
          }
        }
      }
      else {
        if (is_pressed[i] == -1 && processed_i < BTN_MIN_INTERVAL &&
            processed_i < btn_max_list && has_pressed < btn_max_list) {
          if (isDouble) return;
          if (isPress && processed_i) processed_i--;
          // Serial.print("down:");
          // Serial.println(i);
          last_key = i;
          is_pressed[i] = processed_i;
          time_click = 0;
          wait_pause = 0;
          key_map[processed_i] = i;
          long_map[processed_i] = false;
          if (processed_i && has_pressed && !isLong) {
            isDouble = true;
          }        processed_i++;
          has_pressed++;
          if (isLong) {
            isLong = 0;
          }
        }
      }
    }
  }
}

void BUTTON_Model_init() {
  const String NAME_[] = BUTTON_CTRL;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new BUTTON_Model(NAME_[i], i));
  }
}