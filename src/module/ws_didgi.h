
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
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    out.add(addr_val);
    out.add(addr_br);
    out.add(msg_addr);
    out.add(addr_color);
    out.add(addr_dot);
    if (color_mode) {
      String colorTopic = addr_color.text();
      if (SignalAddress::route(colorTopic) == SignalAddress::Route::Mqtt)
        for (byte i = 0; i < (color_mode == 4 ? max_color_count : 5); ++i)
          out.add(colorTopic + "." + String(i));
    }
  }
#endif
  WS_DIDGI(String _name = "ws didgi");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &);
  void dataIn(const String &, const String &, const String &, byte);
  void render();

private:
  void dotUpdate();
  // CRGB leds[PixelCount];


  void configJson();
  void load();
  void init();
  static bool migrateSettings(JsonDocument& root);
  void applySettings(JsonDocument& root);
  void settings(JsonDocument& root);
  bool save(JsonDocument& root);
  bool save();
  bool recovered = false;
  bool migrationPending = false;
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

  SignalAddress addr_val = "lclock.time_sh";
  SignalAddress addr_color_mode;
  SignalAddress addr_color;
  SignalAddress addr_dot;
  SignalAddress addr_br;
  SignalAddress msg_addr;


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
  DynamicJsonDocument root(1024);
  if (!loadJsonFile("/config/" + url + ".json", root, &recovered)) {
    to_debug(3, "Failed to load WS-DIDGI config");
    return;
  }
  const bool migrated = migrateSettings(root);
  applySettings(root);
  if (migrated && !save(root)) {
    migrationPending = true;
    to_debug(3, "Failed to migrate WS-DIDGI settings");
  }
}

bool WS_DIDGI::migrateSettings(JsonDocument& root) {
  static const char *const topics[] = {
    "/ws_didgi/msg_in", "/ws_didgi/color", "/ws_didgi/dot", "/ws_didgi/br", "/ws_didgi/color_mode"
  };
  bool changed = root.containsKey("legacy_mqtt_mask");
  root.remove("legacy_mqtt_mask");
  // Старую тему могли записать в другое поле или сохранить с индексом цвета.
  static const char *const fields[] = {
    "val_addr", "msg_addr", "color_addr", "dot_addr", "addr_br", "addr_color_mode"
  };
  for (const char *field : fields) {
    const char *addr = root[field].as<const char*>();
    if (!addr || !*addr) continue;
    if (addr[0] == 'm') ++addr;
    if (strncmp(addr, "/ws_didgi/", 10)) continue;
    const char *command = addr + 10;
    bool legacy = false;
    for (const char *topic : topics) {
      if (!strcmp(addr, topic)) {
        legacy = true;
        break;
      }
    }
    if (!strncmp(command, "color.", 6) || !strncmp(command, "color/", 6)) {
      const char *index = command + 6;
      if (*index && strspn(index, "0123456789") == strlen(index)) legacy = true;
    }
    if (legacy) {
      root[field] = field == fields[0] ? "lclock.time_sh" : "";
      changed = true;
    }
  }
  return changed;
}

void WS_DIDGI::applySettings(JsonDocument& root) {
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

void WS_DIDGI::settings(JsonDocument& root) {
  varToDict(addr_val, "val_addr", root);
  varToDict(addr_color, "color_addr", root);
  varToDict(addr_color_mode, "addr_color_mode", root);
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
}

bool WS_DIDGI::save(JsonDocument& root) {
  if (!saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered))
    return false;
  recovered = false;
  migrationPending = false;
  return true;
}

bool WS_DIDGI::save() {
  if (migrationPending) return false;
  DynamicJsonDocument root(1024);
  settings(root);
  if (!save(root)) return false;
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
  mqttRequestTopics();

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
      save();
    }
  }
}

bool WS_DIDGI::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  settings(root);
  if (server.method() == HTTP_POST && (server.hasArg("val_addr") ||
      server.hasArg("color_addr") || server.hasArg("addr_color_mode"))) {
    // До успешной записи меняем только копию настроек.
    uint32_t seen = 0;
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      if (key == "legacy_mqtt_mask") {
        server.send(400, "application/json", "{\"err\":\"Invalid field\"}");
        return true;
      }
      if (key != "value" && !root.containsKey(key)) continue;
      uint32_t bit = 1;
      for (JsonPair field : root.as<JsonObject>()) {
        if (key == field.key().c_str()) break;
        bit <<= 1;
      }
      if (key == "value") bit = 1UL << 31;
      if (seen & bit) {
        server.send(400, "application/json", "{\"err\":\"Duplicate field\"}");
        return true;
      }
      seen |= bit;
      if (key == "value") continue;
      if (root[key].is<const char*>()) {
        root[key] = server.arg(i);
      } else {
        String text = server.arg(i);
        int limit = 255;
        if (key == "color_mode") limit = 4;
        else if (key == "pos") limit = 1;
        else if (key == "dot") limit = 15;
        else if (key.startsWith("color")) limit = 256;
        int number = 0;
        for (size_t n = 0; n < text.length(); n++) {
          if (text[n] < '0' || text[n] > '9') {
            number = limit + 1;
            break;
          }
          number = number * 10 + text[n] - '0';
          if (number > limit) break;
        }
        if (!text.length() || number > limit) {
          server.send(400, "application/json", "{\"err\":\"Invalid number\"}");
          return true;
        }
        root[key] = number;
      }
    }
    migrateSettings(root);
    if (!save(root)) {
      server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
      return true;
    }
    applySettings(root);
    if (server.hasArg("value")) value = server.arg("value");
    init();
    redraw();
    root["msg"] = "Data updated.";
  }
  root.remove("addr_color_mode");
  if (migrationPending) root["err"] = "WS-DIDGI migration not saved.";
  root["value"] = value;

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

  const String colorTopic = addr_color.text();
  if (color_mode == 0) {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".color";
    data["type"] = "out.color";
    data["val"] = color[0];
    if (colorTopic.length()) data["mqtt"] = colorTopic;
  }
  else {
    const byte count = color_mode == 4 ? max_color_count : 5;
    String colors;
    colors.reserve(count * 4);
    for (byte i = 0; i < count; ++i) {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".color." + String(i);
      data["type"] = "out.color";
      data["val"] = color[i];
      if (colorTopic.length()) data["mqtt"] = colorTopic + "." + String(i);
      if (i) colors += '|';
      colors += String(color[i]);
    }
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".color";
    data["type"] = "out.text";
    data["val"] = colors;
    if (colorTopic.length()) data["mqtt"] = colorTopic;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".br";
    data["type"] = "out.analog";
    data["val"] = br;
    data["min"] = 0;
    data["max"] = 255;
    data["mqtt"] = addr_br.text();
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
    data["mqtt"] = msg_addr.text();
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
    data["mqtt"] = addr_dot.text();
  }{
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".dot_st";
    data["type"] = "in.didgi";
    data["val"] = dot_stat;
  }
}

void WS_DIDGI::dataIn(const String &addr, const String &val, const String &addr08, byte j) {
  if (addr08 == "l" + url + ".color" or (!addr_color.empty() && addr_color.matches(addr08))) {
    if (j >= max_color_count) return;
    setColor(j, StringToInt(val));
    save();
    return;
  }
}

void WS_DIDGI::dataIn(const String &addr, const String &val) {
  if (addr == "l" + url + ".color" or (!addr_color.empty() && addr == addr_color)) {
    int i = val.indexOf("|");
    if (i == -1) {
      setColor(-1, StringToInt(val));
    }
    else {
      String text = val;
      byte j = 0;
      while (true)
      {
        setColor(j, StringToInt(text.substring(0, i)));
        text = text.substring(i + 1);
        i = text.indexOf("|");
        j++;
        if (j >= (color_mode == 4 ? max_color_count : 5) or text.length() == 0) break;

        if (i == -1) {
          setColor(j, StringToInt(text));
          break;
        }
      }
    }
    save_timer = T_PERIOD * 3;
    redraw();
    return;
  }

  // MQTT splits slash channels. The published indexed color topics use dots.
  if (addr.length() && addr[0] == 'm') {
    String base;
    const byte channel = splitChannel(addr, '.', base);
    if (channel < max_color_count &&
        !addr_color.empty() && addr_color.matches(base)) {
      dataIn(addr, val, base, channel);
      return;
    }
  }

  if (addr == "l" + url + ".br" or (!addr_br.empty() && addr == addr_br)) {
    byte br_ = StringToInt(val);
    if (br == br_) return;
    br = br_;
    setColor(-1);
    save_timer = T_PERIOD * 3;
    redraw();
    return;
  }

  if (addr == "l" + url + ".dot" or (!addr_dot.empty() && addr == addr_dot)) {
    byte dot_ = StringToInt(val);
    if (dot == dot_) return;
    dot = dot_;
    dotUpdate();
    save_timer = T_PERIOD * 3;
    redraw();
    return;
  }

  if (addr == "l" + url + ".txt" or (!addr_val.empty() && addr == addr_val)) {
    String text = val;
    text.replace(":", "");
    text.replace(".", "");
    text.replace(",", "");
    value = text.substring(0, 4);
    redraw();
    return;
  }
  if (addr == "l" + url + ".msg" or (!msg_addr.empty() && addr == msg_addr)) {
    String text = val;
    text.replace(":", "");
    text.replace(".", "");
    text.replace(",", "");
    setColorPixel(14, 0);
    setColorPixel(15, 0);
    msg = text.substring(0, 4);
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
