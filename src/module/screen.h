
/**
 * screen module.  OLED/LCD screen rendering.
 *
 * #define cos_(x)x-x*x*x/6
 *
 * Parameters:
 *   SCREEN_NAME                  — enables this module (required)
 *
 * Dependencies: ESP32
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <U8g2lib.h>

#ifndef rotX
#define rotXr(cx, r, rad) cx + (r)*cos(rad + PI)
#define rotX(cx, r, degrees) rotXr(cx, r, 2 * PI * (degrees / 2.0 + 90) / 180)
#endif

#ifndef rotY
#define rotYr(cy, r, rad) cy + (r)*sin(rad + PI)
#define rotY(cy, r, degrees) rotYr(cy, r, 2 * PI * (degrees / 2.0 + 90) / 180);
#endif

//SCREEN_TYPE u8g2(SCREEN_ROTATE, /* clock=*/ SCL, /* data=*/ SDA, /* reset=*/ U8X8_PIN_NONE);
// https://p3dt.net/post/2019/09/17/simple-ui-elements.html
// https://p3dt.net/u8g2sim/
class SCREEN : public BaseModule {
public:
  SCREEN(String _name = "Screen");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);
  void initAddrArhive();

private:
  bool recovered = false;
  bool settingsInvalid = false;
  SCREEN_TYPE u8g2 = SCREEN_DISPLAY;

  void configJson();
  void load();
  void init();
  int applySettings(JsonDocument& root, bool save, const String* selected = nullptr, String* out = nullptr);
  bool settingsResponse(const SignalAddress* buttons, const String& standby, int time,
                        const String& selected, bool update, String& out);

  void loadScreen(String name = "index");
  void renderJson(JsonVariant&);
  void drowWIFI(int x, int y);
  void drowMenu(JsonVariant& root, bool isMenu = true);
  void drawDisc(uint8_t x, uint8_t y, uint8_t r, float a, float a1);
  void drawArc(uint8_t x, uint8_t y, uint8_t r, float a, float a1);

  void addAddr(String);
  void setFont(int size = 5);
  void setFont(String);
  void setParamBtn(byte, byte, ArduinoJson::JsonObject&);
  void runCMD(String, byte = 0);

  void gauge(uint8_t x, uint8_t y, uint8_t r, float percent, float a, float a1, int mode);
  void gauge(uint8_t x, uint8_t y, uint8_t r, float minVal, float maxVal, float value, int a, int a1, int mode);

  void button(int x, int y, int w, String str);
  void switch_(int x, int y, int w, int h, boolean val);

  void progressbar(int x, int y, int w, int h, float value);
  void progressbar(int x, int y, int w, int h, float minVal, float maxVal, float value);

  int Height = 0;
  int Width = 0;
  int titleH = 16;

  String lastScreen = "";
  String pendingScreen;
  bool screenChangePending = false;
  bool screenReady = false;
  String standby_screen = "index";
  int standby_time = 0;
  int standby_timer = 0;

  SignalAddress btn[SCREEN_BTN];
  String cmd[SCREEN_BTN];
  int pageI = 0;
  int pageI_last = 0;
  byte isMenu = 0;

  byte neadRedraw = 0;

  SignalAddress screen_addr[30];
  byte addr_count = 0;

  int cmdHere[SCREEN_BTN];
  float min[SCREEN_BTN];
  float max[SCREEN_BTN];
  float step[SCREEN_BTN];
  SignalAddress cmdStr[SCREEN_BTN];
  String cmdVal[SCREEN_BTN];
  //DynamicJsonDocument addrInScreen(1024);
};

SCREEN::SCREEN(String _name) {
  name = _name;
  url = "screen";

  configJson();
  load();
  u8g2.begin();

  Width = u8g2.getDisplayWidth();
  Height = u8g2.getDisplayHeight();

  u8g2.clearBuffer();

  u8g2.setFont(u8g2_font_6x12_tr);
  u8g2.setDrawColor(1);
  u8g2.drawUTF8(2, 10, "Loading...");
  uint8_t x = Width / 2;
  uint8_t y = Height / 2;
  u8g2.drawCircle(x, y, 20, U8G2_DRAW_LOWER_LEFT);
  u8g2.drawCircle(x, y, 20, U8G2_DRAW_LOWER_RIGHT);
  u8g2.drawTriangle(x - 25, y - 15, x - 12, y - 12, x - 8, y);
  u8g2.drawTriangle(x + 25, y - 15, x + 12, y - 12, x + 8, y);
  u8g2.drawTriangle(x - 5, y - 5, x + 5, y - 5, x, y + 10);
  u8g2.sendBuffer();

  init();
}

void SCREEN::addAddr(String addr) {
  if (addr.length() < 3)
    return;
  for (int i = 0; i < addr_count; i++) {
    if (screen_addr[i] == addr) {
      return;
    }
  }
  if (addr_count >= sizeof(screen_addr) / sizeof(screen_addr[0])) return;
  screen_addr[addr_count] = addr;
  addr_count++;
  return;
}

void SCREEN::configJson() {
  DynamicJsonDocument JSON(3069);
  if (!loadJsonFile("/pages_base/screen.json", JSON) || !JSON.is<JsonObject>())
    return;
  JSON["title"] = name;
  JSON["url"] = "/" + url;

  setMaxListLen(JSON, SCREEN_BTN);

  JsonObject variant = JSON.createNestedObject("variant_list"); {
    JsonObject var = variant.createNestedObject("screens");
#ifdef ESP32
    File dir = FileFS.open("/screen");
#else
    Dir dir = FileFS.openDir("/screen");
#endif
    while_dir() {
#ifdef ESP32
      String name = (String)file.name();
#else
      String name = dir.fileName();
#endif
      name.replace("/screen/", "");
      name.replace(".json", "");
      var[name] = name;
#ifdef ESP32
      file = dir.openNextFile();
#endif
    }
  }

  saveJsonFileAtomic("/pages/" + url + ".json", JSON, StoragePages);
}

void SCREEN::load() {
  for (byte i = 0; i < SCREEN_BTN; i++) {
    btn[i] = "lbtn." + String(i);
  }

  DynamicJsonDocument root(1024);
  const String path = "/config/" + url + ".json";
  if (loadJsonFile(path, root, &recovered) && applySettings(root, false) == 200)
    return;
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (settingsInvalid)
    to_debug(3, "Invalid SCREEN settings", "Button commands disabled");
}

int SCREEN::applySettings(JsonDocument& root, bool save, const String* selected, String* out) {
  if (!root.is<JsonObject>()) return 400;
  std::unique_ptr<SignalAddress[]> nextBtn(new (std::nothrow) SignalAddress[SCREEN_BTN]);
  if (!nextBtn) return 500;
  bool changed = false;
  for (byte i = 0; i < SCREEN_BTN; i++) {
    String key = "btn_" + String(i);
    if (root.containsKey(key)) {
      JsonString text = root[key].as<JsonString>();
      if (text.isNull() || strlen(text.c_str()) != text.size()) return 400;
      if (!nextBtn[i].set(text.c_str())) return 500;
    } else if (save && !nextBtn[i].tryCopy(btn[i])) return 500;
    changed = changed || nextBtn[i] != btn[i];
  }

  String nextStandby = standby_screen;
  if (nextStandby.length() != standby_screen.length()) return 500;
  if (root.containsKey("standby_screen")) {
    JsonString text = root["standby_screen"].as<JsonString>();
    if (text.isNull() || strlen(text.c_str()) != text.size()) return 400;
    nextStandby = text.c_str();
    if (nextStandby.length() != text.size()) return 500;
  }
  int nextTime = standby_time;
  if (root.containsKey("standby_time")) {
    JsonString raw = root["standby_time"].as<JsonString>();
    if (!raw.isNull() && strlen(raw.c_str()) != raw.size()) return 400;
    String text = root["standby_time"].as<String>();
    char *end;
    long n = strtol(text.c_str(), &end, 10);
    if (end == text.c_str() || end != text.c_str() + text.length() ||
        n < 0 || n > INT_MAX / T_PERIOD)
      return 400;
    nextTime = n;
  }
  changed = changed || nextStandby != standby_screen || nextTime != standby_time;

  if (save && (changed || recovered)) {
    root.clear();
    for (byte i = 0; i < SCREEN_BTN; i++) {
      String text = nextBtn[i].text();
      if (text.length() != nextBtn[i].length() || !root["btn_" + String(i)].set(text))
        return 500;
    }
    if (!root["standby_screen"].set(nextStandby)) return 500;
    root["standby_time"] = nextTime;
  }
  if (save) {
    if (!selected || !out || !settingsResponse(nextBtn.get(), nextStandby, nextTime, *selected, true, *out))
      return 500;
    if ((changed || recovered) &&
        !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered))
      return 500;
    recovered = false;
  }

  if (changed) {
    for (byte i = 0; i < SCREEN_BTN; i++) btn[i] = std::move(nextBtn[i]);
    standby_screen = std::move(nextStandby);
    if (standby_time != nextTime) standby_timer = nextTime * T_PERIOD;
    standby_time = nextTime;
  }
  return 200;
}

void SCREEN::runCMD(String cmd, byte i) {
  if (cmd == "down") {
    pageI++;
    neadRedraw = 2;
    return;
  }if (cmd == "up") {
    pageI--;
    neadRedraw = 2;
    return;
  }

  // Serial.print(cmd+" "+String(cmdHere[i])+"  ");
  if (cmd == "inc" and cmdHere[i] == 1) {
    float val = getAddrArhiveF(cmdStr[i]);
    val += step[i];
    if (val > max[i])
      val = max[i];
    // Serial.println(cmdStr[i]+" "+String(val));
    pub_value_t(cmdStr[i], String(val));
    return;
  }if (cmd == "dec" and cmdHere[i] == 1) {
    float val = getAddrArhiveF(cmdStr[i]);
    val -= step[i];
    if (val < min[i])
      val = min[i];
    // Serial.println(cmdStr[i]+" "+String(val));
    pub_value_t(cmdStr[i], String(val));
    return;
  }if (cmd == "enter") {
    if (cmdHere[i] == 2) {
      // Serial.println(cmdStr[i]+" "+cmdVal[i]);
      pub_value_t(cmdStr[i], cmdVal[i]);
    }  if (cmdHere[i] == 3) {
      loadScreen(cmdVal[i]);
    }  if (cmdHere[i] == 4) {
      float val = getAddrArhiveF(cmdStr[i]);
      // Serial.println(cmdStr[i]+" "+String(val));
      pub_value_t(cmdStr[i], val == 0 ? "255" : "0");
    }  // Serial.println();
    return;
  }

  // Serial.println(" none");
}

void SCREEN::loadScreen(String name) {
  if (name == "") name = standby_screen;
  bool inNewScreen = !screenReady || lastScreen != name;
  screenReady = false;
  neadRedraw = 0;
  addr_count = 0;
  int previousTimer = standby_timer;
  standby_timer = 0;

  File configFile = FileFS.open("/screen/" + name + ".json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open screen json file");
    return;
  }

  DynamicJsonDocument JSON(2048);
  if (!SignalStore::read(JSON, configFile) || !JSON.is<JsonObject>()) {
    to_debug(3, "Failed to read screen", name);
    return;
  }

  if (inNewScreen) {
    to_debug(3, "loadScreen", name);
    pageI = 0;
    pageI_last = -1;
    isMenu = 0;
    for (byte j = 0; j < SCREEN_BTN; j++) {
      cmd[j] = "";
      cmdHere[j] = -1;
      min[j] = 0;
      max[j] = 100;
      step[j] = 10;
      cmdStr[j] = "";
      cmdVal[j] = "";
    }
  }
  u8g2.clearBuffer();

  if (inNewScreen) {
    for (byte i = 0; i < SCREEN_BTN; i++) {
      String key = "btn" + String(i);
      if (JSON.containsKey(key)) {
        cmd[i] = JSON[key]["cmd"].as<String>();
        JsonObject item = JSON[key];
        if (item.containsKey("type")) {
          byte type = StringToInt(item["type"].as<String>());
          setParamBtn(i, type, item);
        }
      }
      else {
        cmd[i] = "";
      }
    }
  }

  if (!JSON.containsKey("fullscreen") || !JSON["fullscreen"]) {
    File configFile = FileFS.open("/screen/global.json", "r");
    if (configFile) {
      DynamicJsonDocument JSON(1024);
      if (!SignalStore::read(JSON, configFile) || !JSON.is<JsonObject>()) {
        to_debug(3, "Failed to read global screen");
        return;
      }

      if (inNewScreen) {
        titleH = JSON.containsKey("titleH") ? StringToInt(JSON["titleH"]) : 16;
      }

      JsonVariant data = JSON["data"];
      renderJson(data);
    }
  }
  else {
    titleH = 0;
  }

  if (JSON["type"] == "menu") {
    JsonVariant menu = JSON["menu"];
    isMenu = 1;
    drowMenu(menu);
  }if (JSON["type"] == "list") {
    JsonVariant menu = JSON["menu"];
    drowMenu(menu, false);
  }if (JSON["type"] == "custom") {
    JsonVariant data = JSON["data"];
    renderJson(data);
  }

  u8g2.sendBuffer();
  lastScreen = std::move(name);
  screenReady = true;
  standby_timer = inNewScreen ? standby_time * T_PERIOD : previousTimer;
}

void SCREEN::switch_(int x, int y, int w, int h, boolean val) {
  int r = h / 2;
  u8g2.drawRFrame(x, y, w, h, r);
  if (val) {
    u8g2.drawDisc(x + w - r - 1, y + r, r - 2);
  }
  else {
    u8g2.drawDisc(x + r + 1, y + r, r - 2);
  }
}

void SCREEN::button(int x, int y, int w, String str) {
  u8g2.setFont(u8g2_font_5x8_tf);
  u8g2.drawRFrame(x, y, w, u8g2.getMaxCharHeight() + 6, 4);
  int centeredX = x + (w / 2) - ((str.length() * (u8g2.getMaxCharWidth())) / 2);
  int centeredY = y + u8g2.getMaxCharHeight() + 2;
  u8g2.drawStr(centeredX, centeredY, str.c_str());
}

void SCREEN::progressbar(int x, int y, int w, int h, float minVal, float maxVal, float value) {
  if (value > maxVal)
    value = maxVal;
  if (value < minVal)
    value = minVal;
  float persent = (value - minVal) / (maxVal - minVal);
  progressbar(x, y, w, h, persent);
}

void SCREEN::progressbar(int x, int y, int w, int h, float value) {
  u8g2.drawFrame(x, y, w, h);
  u8g2.drawBox(x + 2, y + 2, (w - 4) * value, h - 4);
}

void SCREEN::renderJson(JsonVariant& array) {
  for (byte i = 0; i < array.size(); i++) {
    JsonVariant item = array[i];
    String value = "";
    if (item.containsKey("addr")) {
      value = getAddrArhive(item["addr"]);
      addAddr(item["addr"]);

      if (item.containsKey("numAfterDecimal")) {
        value = Sfloat(value, item["numAfterDecimal"]);
      }
    } elif(item.containsKey("value")) {
      value = item["value"].as<String>();
    }

    if (item.containsKey("font-mode")) {
      u8g2.setFontMode(item["font-mode"]);
    }
    else {
      u8g2.setFontMode(1);
    }

    if (item.containsKey("draw-color")) {
      u8g2.setDrawColor(item["draw-color"]);
    }
    else {
      u8g2.setDrawColor(1);
    }

    if (item["type"] == "wifi") {
      int x = item.containsKey("x") ? StringToInt(item["x"]) : Width - 14;
      int y = item.containsKey("y") ? StringToInt(item["y"]) : -2;
      drowWIFI(x, y);
      continue;
    }

    if (item["type"] == "HLine") {
      int x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      int w = item.containsKey("w") ? StringToInt(item["w"]) : Width;
      int y = item.containsKey("y") ? StringToInt(item["y"]) : titleH - 1;
      u8g2.drawHLine(x, y, w);
      continue;
    }

    if (item["type"] == "VLine") {
      int x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      int h = item.containsKey("h") ? StringToInt(item["h"]) : Height;
      int y = item.containsKey("y") ? StringToInt(item["y"]) : 1;
      u8g2.drawVLine(x, y, h);
      continue;
    }

    if (item["type"] == "box") {
      uint8_t x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      uint8_t y = item.containsKey("y") ? StringToInt(item["y"]) : Height;
      uint8_t w = item.containsKey("w") ? StringToInt(item["w"]) : Width;
      uint8_t h = item.containsKey("h") ? StringToInt(item["h"]) : 10;
      u8g2.drawBox(x, y, w, h);
      continue;
    }

    if (item["type"] == "frame") {
      uint8_t x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      uint8_t y = item.containsKey("y") ? StringToInt(item["y"]) : Height;
      uint8_t w = item.containsKey("w") ? StringToInt(item["w"]) : Width;
      uint8_t h = item.containsKey("h") ? StringToInt(item["h"]) : 10;
      u8g2.drawFrame(x, y, w, h);
      continue;
    }

    if (item["type"] == "rframe") {
      uint8_t x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      uint8_t y = item.containsKey("y") ? StringToInt(item["y"]) : Height;
      uint8_t w = item.containsKey("w") ? StringToInt(item["w"]) : Width;
      uint8_t h = item.containsKey("h") ? StringToInt(item["h"]) : 10;
      uint8_t r = item.containsKey("r") ? StringToInt(item["r"]) : 4;
      u8g2.drawRFrame(x, y, w, h, r);
      continue;
    }

    if (item["type"] == "circle") {
      uint8_t x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      uint8_t y = item.containsKey("y") ? StringToInt(item["y"]) : Height;
      uint8_t r = item.containsKey("r") ? StringToInt(item["r"]) : 20;
      uint8_t mode = item.containsKey("mode") ? StringToInt(item["mode"]) : U8G2_DRAW_ALL;
      u8g2.drawCircle(x, y, r, mode);
      continue;
    }

    if (item["type"] == "disk") {
      uint8_t x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      uint8_t y = item.containsKey("y") ? StringToInt(item["y"]) : Height;
      uint8_t r = item.containsKey("r") ? StringToInt(item["r"]) : 20;
      uint8_t mode = item.containsKey("mode") ? StringToInt(item["mode"]) : U8G2_DRAW_ALL;
      u8g2.drawDisc(x, y, r, mode);
      continue;
    }

    if (item.containsKey("font-size")) {
      setFont(StringToInt(item["font-size"]));
    }

    if (item.containsKey("substr")) {
      if (item["substr"].is<int>()) {
        value = value.substring(item["substr"]);
      } elif(item["substr"].size() == 1) {
        value = value.substring(item["substr"][0]);
      }
      else {
        value = value.substring(item["substr"][0], item["substr"][1]);
      }
    }

    if (item["type"] == "text") {
      //item.printTo(Serial);
      //Serial.println();
      int x = item.containsKey("x") ? StringToInt(item["x"]) : 1;
      int y = item.containsKey("y") ? StringToInt(item["y"]) : titleH - 2;
      if (item.containsKey("text")) {
        value = value + item["text"].as<String>();
      }    char* text = StringToCharH(value);
      u8g2.drawUTF8(x, y, text);
      continue;
    }

    if (item["type"] == "switch") {
      uint8_t x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      uint8_t y = item.containsKey("y") ? StringToInt(item["y"]) : Height;
      uint8_t w = item.containsKey("w") ? StringToInt(item["w"]) : Width;
      uint8_t h = item.containsKey("h") ? StringToInt(item["h"]) : 10;
      boolean val = value != "0";
      int v = StringToInt(value);
      switch_(x, y, w, h, v);
    }

    if (item["type"] == "gauge") {
      uint8_t x = item.containsKey("x") ? StringToInt(item["x"]) : Height - 5;
      uint8_t y = item.containsKey("y") ? StringToInt(item["y"]) : Width / 2 - 5;
      uint8_t r = item.containsKey("r") ? StringToInt(item["r"]) : Height - 8;
      float minVal = item.containsKey("min") ? StringToFloat(item["min"]) : 0;
      float maxVal = item.containsKey("max") ? StringToFloat(item["max"]) : 100;
      int a = item.containsKey("a0") ? StringToInt(item["a0"]) : 0;
      int a1 = item.containsKey("a1") ? StringToInt(item["a1"]) : 180;
      int mode = item.containsKey("mode") ? StringToInt(item["mode"]) : 109;
      float v = StringToFloat(value);
      gauge(x, y, r, minVal, maxVal, v, a, a1, mode);
      continue;
    }

    if (item["type"] == "button") {
      int x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      int w = item.containsKey("w") ? StringToInt(item["w"]) : Width;
      int y = item.containsKey("y") ? StringToInt(item["y"]) : 0;
      button(x, y, w, value);
      continue;
    }

    if (item["type"] == "progressbar") {
      uint8_t x = item.containsKey("x") ? StringToInt(item["x"]) : 0;
      uint8_t y = item.containsKey("y") ? StringToInt(item["y"]) : Height;
      uint8_t w = item.containsKey("w") ? StringToInt(item["w"]) : Width;
      uint8_t h = item.containsKey("h") ? StringToInt(item["h"]) : 10;
      float minVal = item.containsKey("min") ? StringToFloat(item["min"]) : 0;
      float maxVal = item.containsKey("max") ? StringToFloat(item["max"]) : 100;
      float v = StringToFloat(value);
      progressbar(x, y, w, h, minVal, maxVal, v);
      continue;
    }
  }
}

void SCREEN::gauge(uint8_t x, uint8_t y, uint8_t r, float minVal, float maxVal, float value, int a, int a1, int mode) {
  if (value > maxVal)
    value = maxVal;
  if (value < minVal)
    value = minVal;

  float a_ = float(a) / 57.32;
  float a1_ = float(a1) / 57.32;
  ;

  float degrees = a_ + (a1_ - a_) * (value - minVal) / (maxVal - minVal);
  gauge(x, y, r, degrees, a_, a1_, mode);
}

void SCREEN::gauge(uint8_t x, uint8_t y, uint8_t r, float degrees, float a, float a1, int mode) {

  // the needle
  if (mode & 1) {
    uint8_t px = rotXr(x, r - r / 8, degrees);
    uint8_t py = rotYr(y, r - r / 8, degrees);

    uint8_t px1 = rotXr(x, r / 3, degrees - 0.2);
    uint8_t py1 = rotYr(y, r / 3, degrees - 0.2);

    uint8_t px2 = rotXr(x, r / 3, degrees + 0.2);
    uint8_t py2 = rotYr(y, r / 3, degrees + 0.2);

    u8g2.drawTriangle(px, py, px1, py1, px2, py2);
  }

  if (mode & 2) {
    uint8_t px = rotXr(x, r - r / 8, degrees);
    uint8_t py = rotYr(y, r - r / 8, degrees);

    u8g2.drawLine(x, y, px, py);
  }//u8g2.drawLine(0,y,100,y);
  //u8g2.drawLine(x,100,x,0);

  if (mode & 4) {
    // draw the outer circle segments
    drawArc(x, y, r, a, a1);
    // u8g2.drawCircle(rx, ry, r, U8G2_DRAW_UPPER_LEFT);
    // u8g2.drawCircle(rx, ry, r, U8G2_DRAW_UPPER_RIGHT);
  }if (mode & 8) {
    drawArc(x, y, r - r / 8, a, a1);
    // u8g2.drawCircle(rx, ry, r - (r/8), U8G2_DRAW_UPPER_LEFT);
    // u8g2.drawCircle(rx, ry, r - (r/8), U8G2_DRAW_UPPER_RIGHT);
  }

  if (mode & 16) {
    // draw the inner disc segments
    //u8g2.drawDisc(rx, ry, r/4, U8G2_DRAW_UPPER_RIGHT);
    //u8g2.drawDisc(rx, ry, r/4, U8G2_DRAW_UPPER_LEFT);
    drawDisc(x, y, r / 4, a, a1);
  }

  if (mode & 32) {
    // long ticks
    float d = (a1 - a) / 6;
    if (d > 0) {
      for (float n = a; n <= a1; n += d) {
        float x1 = rotXr(x, r, n);
        float y1 = rotYr(y, r, n);
        float x2 = rotXr(x, r - (r / 4), n);
        float y2 = rotYr(y, r - (r / 4), n);
        u8g2.drawLine(x1, y1, x2, y2);
      }
    }
  }

  if (mode & 64) {
    // short ticks
    float d = (a1 - a) / 26;
    if (d > 0) {
      for (float n = a; n <= a1; n += d) {
        float x1 = rotXr(x, r, n);
        float y1 = rotYr(y, r, n);
        float x2 = rotXr(x, r - 3, n);
        float y2 = rotYr(y, r - 3, n);

        u8g2.drawLine(x1, y1, x2, y2);
      }
    }
  }

  if (mode & 128) {
    for (int i = 1; i < 6; i++) {
      drawArc(x, y, r - i, a, degrees);
    }
  }

  if (mode & 256) {
    drawDisc(x, y, r - 2, a, degrees);
  }
}

void SCREEN::setFont(String name) {
}

void SCREEN::setFont(int size) {
  if (size == 5) {
    u8g2.setFont(u8g2_font_5x8_t_cyrillic);
    return;
  }if (size == 6) {
    u8g2.setFont(u8g2_font_6x12_t_cyrillic);
    return;
  }if (size == 7) {
    u8g2.setFont(u8g2_font_7x13_t_cyrillic);
    return;
  }if (size == 8) {
    u8g2.setFont(u8g2_font_8x13_t_cyrillic);
    return;
  }if (size == 9) {
    u8g2.setFont(u8g2_font_9x15_t_cyrillic);
    return;
  }if (size == 10) {
    u8g2.setFont(u8g2_font_10x20_t_cyrillic);
    return;
  }if (size = 24) {
    u8g2.setFont(u8g2_font_inr24_t_cyrillic);
    return;
  }if (size = 27) {
    u8g2.setFont(u8g2_font_inr27_t_cyrillic);
    return;
  }if (size = 30) {
    u8g2.setFont(u8g2_font_inr30_t_cyrillic);
    return;
  }if (size = 33) {
    u8g2.setFont(u8g2_font_inr33_t_cyrillic);
    return;
  }if (size = 38) {
    u8g2.setFont(u8g2_font_inr38_t_cyrillic);
    return;
  }
}

void SCREEN::drowWIFI(int x, int y) {
  if (!wifiIsConnected)
    return;
#ifdef ETH_PHY_TYPE
  // ETH_ONLY: WiFi radio is disabled, cached RSSI is stale — do not draw it.
  if (config.network_priority == NETWORK_PRIORITY_ETH_ONLY)
    return;
#endif
  u8g2.setDrawColor(1);
  String v = getAddrArhive("lrssi");
  int value = StringToInt(v);
  value += 82;
  if (value < 0)
    value = 0;
  if (value > 48)
    value = 39;
  value = value / 13 + 1;
  y += 6;

  for (byte i = 0; i < value; i++) {
    u8g2.drawCircle(x, y, i * 3, U8G2_DRAW_UPPER_RIGHT);
  }
}

void SCREEN::drawArc(uint8_t x, uint8_t y, uint8_t r, float a, float a1) {
  float d = (float)r / 200;
  if (d == 0)
    return;
  uint8_t x1 = rotXr(x, r, a);
  uint8_t y1 = rotYr(y, r, a);
  uint8_t x2 = x1;
  uint8_t y2 = y1;

  for (a += d; a < a1; a += d) {
    x1 = rotXr(x, r, a);
    y1 = rotYr(y, r, a);
    u8g2.drawLine(x1, y1, x2, y2);
    x2 = x1;
    y2 = y1;
  }x1 = rotXr(x, r, a1);
  y1 = rotYr(y, r, a1);
  u8g2.drawLine(x1, y1, x2, y2);
}

void SCREEN::drawDisc(uint8_t x, uint8_t y, uint8_t r, float a, float a1) {
  float d = (float)r / 80;
  if (d == 0)
    return;
  uint8_t x1 = rotXr(x, r, a);
  uint8_t y1 = rotYr(y, r, a);
  uint8_t x2 = x1;
  uint8_t y2 = y1;
  for (a += d; a < a1; a += d) {
    x1 = rotXr(x, r, a);
    y1 = rotYr(y, r, a);
    u8g2.drawTriangle(x1, y1, x2, y2, x, y);
    x2 = x1;
    y2 = y1;
  }x1 = rotXr(x, r, a1);
  y1 = rotYr(y, r, a1);
  u8g2.drawTriangle(x1, y1, x2, y2, x, y);
}

void SCREEN::drowMenu(JsonVariant& menu, bool isMenu) {
  if (menu.containsKey("font-size")) {
    setFont(StringToInt(menu["font-size"]));
  }
  else {
    u8g2.setFont(u8g2_font_5x8_t_cyrillic);
  }

  u8g2.setDrawColor(1);
  byte lineH = u8g2.getMaxCharHeight();
  byte maxLine = (Height - titleH) / lineH;
  byte maxW = Width;

  JsonVariant array = menu["items"];

  int arraySize = array.size();
  if (pageI < 0)
    pageI = 0;
  if (pageI >= arraySize)
    pageI = arraySize - 1;

  int firstItem = 0;

  if (arraySize > maxLine) {
    maxW = maxW - 5;
    int sh = Height - titleH - 1;
    int w = 3;
    //u8g2.drawFrame(maxW+2,titleH+1,w,sh);
    u8g2.drawHLine(maxW + 2, titleH + 1, w);
    u8g2.drawHLine(maxW + 2, titleH + sh, w);
    u8g2.drawVLine(maxW + 3, titleH + 1, sh);

    if (isMenu) {
      if (maxLine / 2 < pageI) {
        firstItem = pageI - maxLine / 2;
        if (firstItem + maxLine > arraySize) {
          firstItem = arraySize - maxLine;
        }
      }
    }
    else {
      if (pageI >= (arraySize - maxLine)) {
        pageI = arraySize - maxLine;
      }    firstItem = pageI;
    }

    int h = sh * maxLine / arraySize;
    if (h < 4)
      h = 4;

    sh -= h;
    sh = sh * firstItem / (arraySize - maxLine) + titleH + 1;

    u8g2.drawBox(maxW + 2, sh, w, h);

    arraySize = maxLine;
  };
  u8g2.setDrawColor(1);
  byte y = titleH + lineH;

  for (int j = 0; j < maxLine; j++) {
    int i = firstItem + j;
    JsonObject item = array[i];
    if (item.isNull())
      continue;
    //Serial.println("item:");
    //serializeJsonPretty(item,Serial);
    //Serial.println();

    u8g2.drawUTF8(isMenu ? 10 : 3, y, item["title"]);

    int selEl = 0;
    if (item.containsKey("addr")) {

      byte dw = 0;
      byte h = lineH - 1;
      if (item.containsKey("min") && item.containsKey("min")) {
        dw = 10;
        int n = item.containsKey("numAfterDecimal") ? item["numAfterDecimal"] : 2;
        String s = Sfloat(item["max"].as<String>(), n);
        dw += u8g2.getUTF8Width(StringToChar(s));
        u8g2.drawRBox(maxW - h, y - h, h, h, 2);
        u8g2.drawRBox(maxW - h - dw, y - h, h, h, 2);
        u8g2.setDrawColor(0);
        u8g2.drawHLine(maxW - h + 1, y - h / 2 - 1, h - 2);
        u8g2.drawVLine(maxW - h / 2 - 1, y - h + 1, h - 2);

        u8g2.drawHLine(maxW - h - dw + 1, y - h / 2 - 1, h - 2);

        u8g2.setDrawColor(1);
        selEl = 1;
        dw = 10;
      }    String txt = getAddrArhive(item["addr"]);
      if (item.containsKey("numAfterDecimal")) {
        txt = Sfloat(txt, item["numAfterDecimal"]);
      }    if (item.containsKey("type") && item["type"] == "switch") {
        int v = StringToInt(txt);
        switch_(maxW - lineH * 2 - 3, y - h, lineH * 2, h, v != 0);
        txt = "";
        selEl = 4;
      }    addAddr(item["addr"]);
      char* text = StringToCharH(txt);
      int x = maxW - u8g2.getUTF8Width(text) - dw;
      u8g2.drawUTF8(x, y, text);
    }

    if (isMenu) {
      if (item.containsKey("command_addr") || item.containsKey("addres")) {
        selEl = 2;
      }

      if (item.containsKey("screen")) {
        selEl = 3;
      }

      if (pageI == i) {
        u8g2.setFont(u8g2_font_unifont_t_symbols);
        if (selEl == 0)
          u8g2.drawGlyph(0, y + 3, 0x25b7); // стрелка
        if (selEl == 1)
          u8g2.drawGlyph(0, y + 3, 0x25b6); // стрелка заполненная
        if (selEl == 2)
          u8g2.drawGlyph(0, y + 6, 0x21b3); // выбор
        if (selEl == 3)
          u8g2.drawGlyph(0, y + 1, 0x260d); // ссылка
        if (selEl == 4)
          u8g2.drawGlyph(0, y + 1, 0x2194); // ссылка влево/вправо
        if (menu.containsKey("font-size")) {
          setFont(StringToInt(menu["font-size"]));
        }
        else {
          u8g2.setFont(u8g2_font_5x8_t_cyrillic);
        }
      }
    }

    y += lineH;

    if (isMenu and pageI == i and pageI != pageI_last) {
      setParamBtn(0, selEl, item);
    }
  }pageI_last = pageI;
}

void SCREEN::setParamBtn(byte i, byte selEl, JsonObject& item) {
  cmdHere[i] = selEl;
  //item.printTo(Serial);
  //Serial.println("Set cmdHere "+String(cmdHere));
  if (selEl == 0)
    return;

  if (selEl == 1) {
    min[i] = item.containsKey("min") ? StringToFloat(item["min"]) : 0;
    max[i] = item.containsKey("max") ? StringToFloat(item["max"]) : 100;
    step[i] = item.containsKey("step") ? StringToFloat(item["step"]) : 10;
    cmdStr[i] = item.containsKey("addr") ? item["addr"].as<String>() : "";
  }if (selEl == 2) {
    cmdStr[i] = item["command_addr"] | (item["addres"] | "");
    cmdVal[i] = item.containsKey("val") ? item["val"].as<String>() : "";
  }if (selEl == 3) {
    cmdStr[i] = "";
    cmdVal[i] = item.containsKey("screen") ? item["screen"].as<String>() : "";
  }if (selEl == 4) {
    cmdStr[i] = item.containsKey("addr") ? item["addr"].as<String>() : "";
  }
}

static void registerScreenAddresses(JsonVariantConst node) {
  if (node.is<JsonArrayConst>()) {
    for (JsonVariantConst item : node.as<JsonArrayConst>())
      registerScreenAddresses(item);
  } else if (node.is<JsonObjectConst>()) {
    for (JsonPairConst field : node.as<JsonObjectConst>()) {
      if (!strcmp(field.key().c_str(), "addr") && field.value().is<const char*>())
        addAddrArhive(field.value().as<String>());
      else
        registerScreenAddresses(field.value());
    }
  }
}

void SCREEN::initAddrArhive() {
  DynamicJsonDocument screen(2048);
#ifdef ESP32
  File dir = FileFS.open("/screen");
#else
  Dir dir = FileFS.openDir("/screen");
#endif
  while_dir() {
#ifndef ESP32
    File file = dir.openFile("r");
#endif
    if (file && SignalStore::read(screen, file))
      registerScreenAddresses(screen.as<JsonVariantConst>());
    file.close();
#ifdef ESP32
    file = dir.openNextFile();
#endif
  }
}

void SCREEN::init() {
  neadRedraw = 5;
}

void SCREEN::loop() {
  if (screenChangePending) {
    screenChangePending = false;
    neadRedraw = 0;
    loadScreen(std::move(pendingScreen));
    return;
  }
  if (neadRedraw > 0) {
    neadRedraw--;
    if (neadRedraw == 0) {
      loadScreen(lastScreen);
    }
  }

  if (!settingsInvalid && standby_timer > 0 and lastScreen != standby_screen) {
    standby_timer--;
    if (standby_timer == 0) {
      Serial.println("load standby_screen");
      loadScreen(standby_screen);
    }
  }
}

bool SCREEN::settingsResponse(const SignalAddress* buttons, const String& standby, int time,
                              const String& selected, bool update, String& out) {
  DynamicJsonDocument response(1536);
  JsonArray btns = response.createNestedArray("btn");
  for (byte i = 0; i < SCREEN_BTN; i++) {
    String text = buttons[i].text();
    if (text.length() != buttons[i].length() || !btns.add(text)) return false;
  }
  if (!response["lastScreen"].set(selected) || !response["standby_screen"].set(standby)) return false;
  response["standby_time"] = time;
  if (update) response["msg"] = "Data updated.";
  size_t expected = response.overflowed() ? 0 : measureJson(response);
  return expected && serializeJson(response, out) == expected && out.length() == expected;
}

bool SCREEN::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored SCREEN settings\"}");
    return true;
  }

  String out;
  bool update = server.method() == HTTP_POST &&
    (server.hasArg("standby_screen") || server.hasArg("standby_time") ||
     server.hasArg("btn") || server.hasArg("btn[]") || server.hasArg("lastScreen"));
  if (update) {
    DynamicJsonDocument root(1024);
    root.to<JsonObject>();
    int btn_cnt = 0;
    bool screenSeen = false;
    String nextScreen;
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      bool button = key == "btn" || key == "btn[]";
      if (!button && key != "standby_screen" && key != "standby_time" && key != "lastScreen")
        continue;
      String text = server.arg(i);
      if (text.length() != strlen(text.c_str()) || (button && btn_cnt >= SCREEN_BTN) ||
          (key == "lastScreen" && screenSeen)) {
        server.send(400, "application/json", "{\"err\":\"Invalid field\"}");
        return true;
      }
      if (key == "lastScreen") {
        screenSeen = true;
        nextScreen = std::move(text);
        continue;
      }
      if (button) key = "btn_" + String(btn_cnt++);
      if (root.containsKey(key)) {
        server.send(400, "application/json", "{\"err\":\"Duplicate field\"}");
        return true;
      }
      if (!root[key].set(text)) {
        server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
        return true;
      }
    }
    if (btn_cnt)
      for (int i = btn_cnt; i < SCREEN_BTN; i++) root["btn_" + String(i)] = "";
    const String& selected = screenSeen ? nextScreen : screenChangePending ? pendingScreen : lastScreen;
    int status = 500;
    if (!root.overflowed()) {
      if (root.size()) status = applySettings(root, true, &selected, &out);
      else if (settingsResponse(btn, standby_screen, standby_time, selected, true, out)) status = 200;
    }
    if (status != 200) {
      server.send(status, "application/json", "{\"err\":\"Data update failed\"}");
      return true;
    }
    if (screenSeen && (screenChangePending || !screenReady || nextScreen != lastScreen)) {
      pendingScreen = std::move(nextScreen);
      screenChangePending = true;
    }
  } else if (!settingsResponse(btn, standby_screen, standby_time,
                               screenChangePending ? pendingScreen : lastScreen, false, out)) {
    server.send(500, "application/json", "{\"err\":\"Data read failed\"}");
    return true;
  }

  server.send(200, "text/html", out);
  return true;
}

void SCREEN::val(JsonDocument& root) {
  /*JsonArray& array = root;
  JsonObject& data = array.createNestedObject();
  data["title"]=name;
  data["href"]="/#"+url;
  data["code"]=url+".color";
  data["type"]="out.color";
  data["val"]=15;*/
  //data["mqtt"]=addr;
}

void SCREEN::dataIn(const String &addr, const String &val) {
  if (screenChangePending || !screenReady) return;
  for (byte i = 0; i < SCREEN_BTN; i++) {
    if (!settingsInvalid && !btn[i].empty() && btn[i] == addr) {
      int v = StringToInt(val);
      if (v != 0 and cmd[i] != "") {
        if (cmdHere[i] < 1 && isMenu) {
          runCMD(cmd[i]);
        }
        else {
          runCMD(cmd[i], i);
        }
      }    standby_timer = standby_time * T_PERIOD;
      return;
    };
  }

  if (!screenReady || addr.length() < 3)
    return;
  for (int i = 0; i < addr_count; i++) {
    if (screen_addr[i] == addr) {
      neadRedraw = 2;
      return;
    }
  }
}

void SCREEN_Model_init() {
#ifdef SCREEN_NAME
  addModel(new SCREEN(SCREEN_NAME));
#else
  addModel(new SCREEN());
#endif
}
