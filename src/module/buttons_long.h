
/**
 * buttons_long module.  Long-press / hold button inputs.
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "button_settings.h"

#define btn_max_list ButtonSettings::maxButtons

class BUTTON_LONG_Model : public BaseModule {
public:
  BUTTON_LONG_Model(String _name = "button long", byte i = 0);
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);

private:
  boolean configJson();
  boolean load();
  void init();
  void print(byte i);

  String baseJson = "/pages_base/buttons_long.json";

  bool settingsInvalid = false;
  bool recovered = false;
  byte btn_cnt = 0;
  String off_str[btn_max_list];
  SignalAddress btn_addr[btn_max_list];
  byte long_after = 10;
  byte long_period = 5;
  byte method_send = 0;
  byte start_send = 1;

  SignalAddress addr_out;
  String out = "";

  long is_pressed[btn_max_list];
  byte has_pressed = 0;
};

BUTTON_LONG_Model::BUTTON_LONG_Model(String _name, byte i) {
  name = _name;
  url = "btn-lg" + String(i);
  configJson();
  load();
  init();
}

boolean BUTTON_LONG_Model::configJson() {
  return ButtonSettings::page(baseJson, url, name);
}

boolean BUTTON_LONG_Model::load() {
  ButtonSettings::Field fields[] = {{"long_after", long_after, 255}, {"long_period", long_period, 255},
                                    {"method_send", method_send, 1}, {"start_send", start_send, 1}};
  settingsInvalid = !ButtonSettings::load("/config/" + url + ".json", addr_out, btn_addr,
                                          off_str, btn_cnt, fields, sizeof(fields) / sizeof(fields[0]), recovered);
  if (addr_out == "m/button/st") addr_out.clear();
  return !settingsInvalid;
}

void BUTTON_LONG_Model::init() {
  has_pressed = 0;
  for (int j = 0; j < btn_max_list; j++) {
    is_pressed[j] = -1;
  }
}

void BUTTON_LONG_Model::print(byte i) {
  out = String(i);
  ModelSetLocalStart(url, i);
  if (addr_out.empty()) return;
  if (method_send == 0) {
    pub_value(addr_out + String(i), 255);
  }
  else {
    pub_value(addr_out, i);
  }
}

void BUTTON_LONG_Model::loop() {
  if (settingsInvalid || has_pressed == 0)
    return;

  for (byte i = 0; i < btn_cnt; i++) {
    if (is_pressed[i] > 0) {
      is_pressed[i]--;
      if (is_pressed[i] == 0) {
        print(i);
        is_pressed[i] = long_period;
      }
    }
  }
}

bool BUTTON_LONG_Model::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  ButtonSettings::Field fields[] = {{"long_after", long_after, 255}, {"long_period", long_period, 255},
                                    {"method_send", method_send, 1}, {"start_send", start_send, 1}};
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

void BUTTON_LONG_Model::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "in.analog";
  data["val"] = out;
  if (!settingsInvalid) data["mqtt"] = addr_out;
}

void BUTTON_LONG_Model::dataIn(const String &addr, const String &val) {
  if (settingsInvalid) return;
  for (byte i = 0; i < btn_cnt; i++) {
    if (!btn_addr[i].empty() && addr == btn_addr[i]) {
      if (val == off_str[i]) {
        if (is_pressed[i] >= 0) {
          is_pressed[i] = -1;
          if (has_pressed > 0) has_pressed--;
        }
      }
      else if (is_pressed[i] < 0 && has_pressed < btn_max_list) {
        is_pressed[i] = long_after;
        has_pressed++;
        if (start_send) print(i);
      }
    }
  }
}

void BUTTON_LONG_Model_init() {
  const String NAME_[] = BUTTON_LONG;
  int cnt = COUNT(NAME_);
  for (int i = 0; i < cnt; i++) {
    addModel(new BUTTON_LONG_Model(NAME_[i], i));
  }
}