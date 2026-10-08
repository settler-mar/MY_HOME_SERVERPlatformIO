
/**
 * ws_didgi module.  7-segment digit renderer on WS2812 strip.
 *
 * #include <FastLED.h>
 *
 * Parameters:
 *   WS_DIDGI_NAME                — enables this module (required)
 *
 * Dependencies: ESP32
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <NeoPixelBus.h>
#include "Ticker.h"
#define max_color_count 7
//7 * 4 + 2 = 30
const uint16_t PixelCount = 30;
#ifdef ESP32
NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> pixels(PixelCount, WS_DIDGI_PINS);
#else
NeoPixelBus<NeoGrbFeature, NeoEsp8266BitBang800KbpsMethod> pixels(PixelCount, WS_DIDGI_PINS);
// NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> pixels(PixelCount, WS_DIDGI_PINS);
#endif

class WS_DIDGI : public BaseModule {
public:
  WS_DIDGI(String _name = "ws didgi");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(String, String);
  void dataIn(String, String, String, byte);
  void render();

private:
  void dotUpdate();
  // CRGB leds[PixelCount];


  void configJson();
  void load();
  void init();
  boolean save(boolean nead_init = true);
  void redraw();

  void setColorPixel(byte, bool);
  void setColor(int = -1, int = -1);
  byte getIndexForPos(byte);

  void displaySegments(int startindex, int number);

  int color[max_color_count];
  String value = "----";
  String msg = "----";
  byte dot = 11;
  byte br = 200;
  byte pos = 0;
  byte dot_time;
  byte color_mode = 0;
  byte msg_time = 10;
  uint64_t msg_timer = 0;

  boolean dot_stat = false;

  String addr_val = "lclock.time_sh";
  String addr_color_mode = "m/ws_didgi/color_mode";
  String addr_color = "m/ws_didgi/color";
  String addr_dot = "m/ws_didgi/dot";
  String addr_br = "m/ws_didgi/br";
  String msg_addr = "m/ws_didgi/msg_in";

  RgbColor colorRGB[max_color_count]; // Change this if you want another default color, for example CRGB::Blue
  RgbColor colorOFF = 0x000000; // Color of the segments that are 'disabled'. You can also set it to CRGB::Black

  bool neadRender = false;
  byte save_timer = 0;
};

WS_DIDGI::WS_DIDGI(String _name) {
  name = _name;
  url = "ws-didgi";

  for (byte i = 0; i < max_color_count; i++){
    color[i] = 0;
  }
  
  configJson();
  load();
  init();

  redraw();
  render();
}

void WS_DIDGI::render() {
  pixels.Show();
  neadRender = false;
}

void WS_DIDGI::configJson() {
  File configFile = FileFS.open("/pages_base/ws_didgi.json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(2048);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }serializeJson(JSON, configFile);
  return;
}

void WS_DIDGI::setColor(int index, int val) {
  if (index == -1) {
    for (byte i = 0;i < max_color_count;i++) {
      setColor(i, val);
    }
    return;
  }
  if (val >= 0) {
    if (val > 257) val = 256;
    color[index] = val;
  }
  uint32_t c = color_wheel_br(color[index], br);
  colorRGB[index] = RgbColor((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
}

byte WS_DIDGI::getIndexForPos(byte index) {
  if (pos == 0) return index;
  if (pos == 1) {
    if (index == 14 or index == 15) {
      return 29 - index;
    }
    if (index > 14)index -= 2;
    byte k = index % 7;
    index = index - k;
    if (index > 13)index += 2;

    index = PixelCount - index - 7;
    if (k < 6) {
      k = (k + 3) % 6;
    }
    return index + k;
  }
  return index;
}

void WS_DIDGI::setColorPixel(byte index, bool st) {
  // leds[inxec] = st ? colorRGB : 0;
  byte k = getIndexForPos(index);

  if (!st) {
    pixels.SetPixelColor(k, 0);
    return;
  }
  if (color_mode == 0) {
    pixels.SetPixelColor(k, colorRGB[0]);
    return;
  }
  if (color_mode == 1) {
    byte c = 2;
    if (index != 14 and index != 15) {
      if (index > 14)index -= 2;
      c = index % 7;
      c = (index - c) / 7;
      if (c > 1)c++;
    }
    pixels.SetPixelColor(k, colorRGB[5 - c]);
    return;
  }
  if (color_mode == 2) {
    //   0      0           0      0
    // 1   1  1   1  1    1   1  1   1
    //   2      2           2      2
    // 3   3  3   3  3    3   3  3   3
    //   4      4           4      4
    byte c = 0;
    if (index == 14) {
      c = 3;
    } elif(index == 15) {
      c = 1;
    }
    else {
      if (index > 14)index -= 2;
      index = index % 7;
      switch (index) {
      case 1:
      case 5:
        c = 1;
        break;
      case 2:
      case 4:
        c = 3;
        break;
      case 3:
        c = 4;
        break;
      case 6:
        c = 2;
        break;
      }

    }
    pixels.SetPixelColor(k, colorRGB[c]);
    return;
  }
  if (color_mode == 3) {
    pixels.SetPixelColor(k, colorRGB[index % 5]);
    return;
  }
  if (color_mode == 4) {
    byte c = 0;
    if (index == 14) {
      c = 1;
    } elif(index == 15) {
      c = 2;
    }
    else {
      if (index > 14)index -= 2;
      c=c % 7;
    }
    pixels.SetPixelColor(k, colorRGB[c]);
    return;
  }
}

void WS_DIDGI::dotUpdate() {
   if (dot < 4) {
    dot_stat = false;
    ModelSetLocalStart(url + ".dot_st", dot > 0);
    setColorPixel(14, dot % 2);
    setColorPixel(15, dot > 1);
    // FastLED.show();
    neadRender = true;
    return;
  }

  byte t = dot;
  t = (t - (t % 4)) / 4;
  dot_time = T_PERIOD * t / 4;

  t = dot % 4;

  if (dot_stat) {
    if (t == 3) {
      setColorPixel(14, 1);
      setColorPixel(15, 0);
    }
    else {
      setColorPixel(14, 0);
      setColorPixel(15, 0);
    }
  }
  else {
    if (t == 0) {
      setColorPixel(14, 1);
      setColorPixel(15, 1);
    } elif(t == 1) {
      setColorPixel(14, 0);
      setColorPixel(15, 1);
    } elif(t == 2) {
      setColorPixel(14, 1);
      setColorPixel(15, 0);
    }
    else {
      setColorPixel(14, 0);
      setColorPixel(15, 1);
    }
  }

  dot_stat = not dot_stat;
  ModelSetLocalStart(url + ".dot_st", dot_stat);
  // FastLED.show();
  neadRender = true;
}

void WS_DIDGI::redraw() {
  displaySegments(0, 3);
  displaySegments(7, 2);
  displaySegments(16, 1);
  displaySegments(23, 0);
  // FastLED.show();
  neadRender = true;
}

void WS_DIDGI::load() {
  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile) {
    to_debug(3, "Failed to open WS-DIDGI config file for reding");
    return;
  }

  DynamicJsonDocument root(1024);

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull()) {
    to_debug(3, "WS didgi read cofig", "parseObject() failed");
    return;
  }

  loadStr(addr_val, "val_addr", root);
  loadStr(addr_color, "color_addr", root);
  loadStr(addr_color_mode, "addr_color_mode", root);
  loadStr(addr_dot, "dot_addr", root);
  loadStr(addr_br, "addr_br", root);
  loadStr(msg_addr,"msg_addr", root);
  loadInt(msg_time,"msg_time", root);
  for (byte i = 0;i < max_color_count;i++) {
    if (root.containsKey(i > 0 ? "color" + String(i) : "color")) setColor(i, root[i > 0 ? "color" + String(i) : "color"].as<int>());
  }
  loadInt(dot, "dot", root);
  loadInt(br, "br", root);
  loadInt(pos, "pos", root);
  loadInt(color_mode, "color_mode", root);
}

bool WS_DIDGI::save(boolean nead_init) {
  DynamicJsonDocument root(1024);

  //генерируем массив
  varToDict(addr_val, "val_addr", root);
  varToDict(addr_color, "color_addr", root);
  varToDict(addr_color, "addr_color_mode", root);
  varToDict(addr_dot, "dot_addr", root);
  varToDict(addr_br, "addr_br", root);
  varToDict(msg_addr,"msg_addr", root);
  varToDict(msg_time,"msg_time", root);
  for (byte i = 0;i < max_color_count;i++) {
    varToDict(color[i], i > 0 ? "color" + String(i) : "color", root);
  }
  varToDict(dot, "dot", root);
  varToDict(br, "br", root);
  varToDict(pos, "pos", root);
  varToDict(color_mode, "color_mode", root);

  File configFile = FileFS.open("/config/" + url + ".json", "w");
  if (!configFile) {
    to_debug(3, "Failed to open config file for writing");
    return false;
  }
  else {
    serializeJson(root, configFile);
    configFile.close();
  }

  if (nead_init) {
    init();
  };
  redraw();
  return true;
}

void WS_DIDGI::displaySegments(int startindex, int number) {
  if (msg_timer){
    number = msg.charAt(number);
  }else{
    number = value.charAt(number);
  }

  if (number == 32) {
    number = 12;
  } elif(number == 95) {
    number = 13;
  } elif(number == 45) {
    number = 14;
  } elif(number > 96) {
    number = 15 + number - 97;
  } elif(number > 64) {
    number = 15 + number - 65;
  }
  else {
    number = number - 48;
  }if (number > 20) {
    number = 12;
  }

  byte numbers[] = {
      0b00111111, // 0
      0b00000110, // 1
      0b01011011, // 2
      0b01001111, // 3
      0b01100110, // 4
      0b01101101, // 5
      0b01111101, // 6
      0b00000111, // 7
      0b01111111, // 8
      0b01101111, // 9
      0b01100011, // º              10
      0b01011100, // º lower        11
      0b00000000, // Empty          12
      0b00001000, // _   13
      0b01000000, // -   14
      0b01110111, // a 15
      0b01111100, // b 16
      0b00111001, // C(elcius)      17
      0b01011110, //D 18
      0b01111001, // e 19
      0b01110001, // F(ahrenheit)   20
  };

  for (int i = 0; i < 7; i++) {
    byte k = i;
    setColorPixel(k + startindex, ((numbers[number] & 1 << i) == 1 << i));
  }
}

void WS_DIDGI::init() {
  subscribe_value(addr_val);
  subscribe_value(addr_br);
  subscribe_value(msg_addr);
  subscribe_value(addr_color);
  subscribe_value(addr_dot);

  // FastLED.addLeds<WS_CHIPSET, WS_DIDGI_PINS, WS_COLOR_ORDER>(leds, PixelCount);
  // FastLED.setCorrection(UncorrectedColor);
  // FastLED.setBrightness(255);

  // pixels.setPin(WS_DIDGI_PINS);
  // pixels.updateLength(PixelCount);
  //pixels.updateType(NEO_GRB + NEO_KHZ800);
  //pixels.setPin(pin);
  pixels.Begin();
  pixels.Show();

  setColor();
  dotUpdate();
}

void WS_DIDGI::loop() {
 if (msg_timer){
    if (msg_timer<millis()){
      neadRender = true;
      msg_timer=0;
      redraw();
      dotUpdate();
    }else{
      return;
    }
  }

  if (dot > 0) {
    dot_time--;
    if (dot_time == 0) {
      dotUpdate();
    }
  }

  if (save_timer){
    save_timer--;
    if(save_timer==0){
      save(false);
    }
  }
}

bool WS_DIDGI::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("val_addr")) {
    value = server.arg("value");
    addr_val = server.arg("val_addr");
    addr_color = server.arg("color_addr");
    addr_color = server.arg("addr_color_mode");
    addr_dot = server.arg("dot_addr");
    addr_br = server.arg("addr_br");
    msg_addr = server.arg("msg_addr");
    for (byte i = 0;i < max_color_count;i++) {
      setColor(i, StringToInt(server.arg(i > 0 ? "color" + String(i) : "color")));
    }
    dot = StringToInt(server.arg("dot"));
    br = StringToInt(server.arg("br"));
    pos = StringToInt(server.arg("pos"));
    msg_time = StringToInt(server.arg("msg_time"));
    color_mode = StringToInt(server.arg("color_mode"));
  }

  for (byte i = 0;i < max_color_count;i++) {
    root[i > 0 ? "color" + String(i) : "color"] = color[i];
  }
  root["value"] = value;
  root["dot"] = dot;
  root["val_addr"] = addr_val;
  root["addr_color_mode"] = addr_color;
  root["color_addr"] = addr_color;
  root["dot_addr"] = addr_dot;
  root["br"] = br;
  root["addr_br"] = addr_br;
  root["msg_addr"] = msg_addr;
  root["msg_time"] = msg_time;
  root["pos"] = pos;
  root["color_mode"] = color_mode;

  if (server.hasArg("val_addr")) {
    if (save(true)) {
      root["msg"] = "Data updated.";
    }
    else {
      root["err"] = "Data updated error.";
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void WS_DIDGI::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");

  if (color_mode == 0) {
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".color";
      data["type"] = "out.color";
      data["val"] = color[0];
      data["mqtt"] = addr_color;
    }
  }
  else {
    for (byte i = 0;i < (color_mode ==4?max_color_count:5);i++) {
      {
        JsonObject data = array2.createNestedObject();
        data["code"] = url + ".color." + String(i);;
        data["type"] = "out.color";
        data["val"] = color[i];
        data["mqtt"] = addr_color + "." + String(i);
      }
    }
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".br";
    data["type"] = "out.analog";
    data["val"] = br;
    data["min"] = 0;
    data["max"] = 255;
    data["mqtt"] = addr_br;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".txt";
    data["type"] = "out.text";
    data["val"] = value;
    data["mqtt"] = addr_val;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".msg";
    data["type"] = "out.text";
    data["val"] = msg;
    data["mqtt"] = msg_addr;
  } {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".dot";
    data["type"] = "out.list";
    data["val"] = dot;
    JsonObject list = data.createNestedObject("list");
    list["0"] = "off";
    list["1"] = "up";
    list["2"] = "down";
    list["3"] = "all";
    list["4"] = "2 dot 0.25s";
    list["5"] = "1(up) dot 0.25s";
    list["6"] = "1(down) dot 0.25s";
    list["7"] = "1 jump dot 0.25s";
    list["8"] = "2 dot 0.5s";
    list["9"] = "1(up) dot 0.5s";
    list["10"] = "1(down) dot 0.5s";
    list["11"] = "1 jump dot 0.5s";
    list["12"] = "2 dot 1s";
    list["13"] = "1(up) dot 1s";
    list["14"] = "1(down) dot 1s";
    list["15"] = "1 jump dot 1s";
    data["mqtt"] = addr_dot;
  }{
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".dot_st";
    data["type"] = "in.didgi";
    data["val"] = dot_stat;
  }
}

void WS_DIDGI::dataIn(String addr, String val, String addr08, byte j) {
  if (addr08 == "l" + url + ".color" or addr08 == addr_color) {
    setColor(j, StringToInt(val));
    save(false);
    return;
  }
}

void WS_DIDGI::dataIn(String addr, String val) {
  if (addr == "l" + url + ".color" or addr == addr_color) {
    int i = val.indexOf("|");
    if (i == -1) {
      setColor(-1, StringToInt(val));
    }
    else {
      byte j = 0;
      while (true)
      {
        setColor(j, StringToInt(val.substring(0, i)));
        val = val.substring(i + 1);
        i = val.indexOf("|");
        j++;
        if (j >= 5 or val.length() == 0) break;

        if (i == -1) {
          setColor(j, StringToInt(val));
          break;
        }
      }
    }
    save_timer = T_PERIOD * 3;
    redraw();
    return;
  }

  if (addr == "l" + url + ".br" or addr == addr_br) {
    byte br_ = StringToInt(val);
    if (br == br_) return;
    br = br_;
    setColor(-1);
    save_timer = T_PERIOD * 3;
    redraw();
    return;
  }

  if (addr == "l" + url + ".dot" or addr == addr_dot) {
    byte dot_ = StringToInt(val);
    if (dot == dot_) return;
    dot = dot_;
    dotUpdate();
    save_timer = T_PERIOD * 3;
    redraw();
    return;
  }

  if (addr == "l" + url + ".txt" or addr == addr_val) {
    val.replace(":", "");
    val.replace(".", "");
    val.replace(",", "");
    value = val.substring(0, 4);
    redraw();
    return;
  }
  if (addr == "l" + url + ".msg" or addr == msg_addr) {
    val.replace(":", "");
    val.replace(".", "");
    val.replace(",", "");
    setColorPixel(14, 0);
    setColorPixel(15, 0);
    msg = val.substring(0, 4);
    msg_timer=millis() + msg_time*1000;
    redraw();
    return;
  }
}

void WS_DIDGI_Model_init() {
#ifdef WS_DIDGI_NAME
  addModel(new WS_DIDGI(WS_DIDGI_NAME));
#else
  addModel(new WS_DIDGI());
#endif
}
