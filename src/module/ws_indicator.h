
/**
 * ws_indicator module.  Status indicator on WS2812 strip.
 *
 * #include <FastLED.h>
 *
 * Parameters:
 *   WS_INDICATOR_NAME            — enables this module (required)
 *
 * Dependencies: ESP32
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include <NeoPixelBus.h>
#ifdef ESP32
NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> pixels(WS_INDICATOR_LESD, WS_INDICATOR_PINS);
#else
NeoPixelBus<NeoGrbFeature, NeoEsp8266BitBang800KbpsMethod> pixels(WS_INDICATOR_LESD, WS_INDICATOR_PINS);
// NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> pixels(WS_INDICATOR_LESD, WS_INDICATOR_PINS);
#endif

class WS_INDICATOR : public BaseModule {
public:
  WS_INDICATOR(String _name = "ws didgi");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(String, String, String, byte);

private:
  // Adafruit_NeoPixel pixels = Adafruit_NeoPixel(WS_INDICATOR_LESD, 0, NEO_GRB + NEO_KHZ400);

  void configJson();
  void load();
  void init();
  boolean save(boolean nead_init = true);
  void redraw();

  int color[WS_INDICATOR_LESD];
  byte br[WS_INDICATOR_LESD];
  byte pos = 0;

  // CRGB leds[WS_INDICATOR_LESD];

  String addr_color = "m/ws_indicator/color";
  String addr_br = "m/ws_indicator/br";

  byte nead_redraw = 0;
};

WS_INDICATOR::WS_INDICATOR(String _name) {
  name = _name;
  url = "ws-indication";

  configJson();
  load();
  for (byte i = 0; i < WS_INDICATOR_LESD; i++) {
    color[i] = 0;
    br[i] = 0;
  }init();

  redraw();
}

void WS_INDICATOR::configJson() {
  File configFile = FileFS.open("/pages_base/ws_indicator.json", "r");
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

void WS_INDICATOR::redraw() {
  for (byte i = 0; i < WS_INDICATOR_LESD; i++) {
    uint32_t c = color_wheel_br(color[i], br[i]);
    pixels.SetPixelColor(i, RgbColor((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff));
    // pixels.SetPixelColor(i, 0xff00ff);
  };
  Serial.println("WS render");
  pixels.Show();
}

void WS_INDICATOR::load() {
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

  loadStr(addr_color, "color_addr", root);
  loadStr(addr_br, "addr_br", root);
}

bool WS_INDICATOR::save(boolean nead_init) {
  DynamicJsonDocument root(1024);

  //генерируем массив
  varToDict(addr_color, "color_addr", root);
  varToDict(addr_br, "addr_br", root);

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
  }redraw();
  return true;
}

void WS_INDICATOR::init() {
  subscribe_value(addr_br);
  subscribe_value(addr_color);

  // FastLED.addLeds<WS_CHIPSET, WS_INDICATOR_PINS, WS_COLOR_ORDER>(leds, WS_INDICATOR_LESD).setCorrection(TypicalLEDStrip);

  // pixels.setPin(WS_INDICATOR_PINS);
  // pixels.updateLength(WS_INDICATOR_LESD);
  //pixels.updateType(NEO_GRB + NEO_KHZ800);
  //pixels.setPin(pin);
  pixels.Begin();
  // FastLED.setBrightness(255);
}

void WS_INDICATOR::loop() {
  if (nead_redraw) {
    nead_redraw--;
    if (nead_redraw == 0)
      redraw();
  }
}

bool WS_INDICATOR::config_http(String url_) {
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("color_addr")) {
    addr_color = server.arg("color_addr");
    addr_br = server.arg("addr_br");
  }

  //root["color"] = color;
  root["color_addr"] = addr_color;
  root["addr_br"] = addr_br;

  if (server.hasArg("color_addr")) {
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

void WS_INDICATOR::val(JsonDocument& root) {
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;

  JsonArray array2 = data.createNestedArray("data");

  for (byte i = 0; i < WS_INDICATOR_LESD; i++) {
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".color." + String(i);
      data["type"] = "out.color";
      data["val"] = color[i];
      data["mqtt"] = addr_color + "." + String(i);
    }
  }for (byte i = 0; i < WS_INDICATOR_LESD; i++) {
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".br." + String(i);
      data["type"] = "out.analog";
      data["val"] = br[i];
      data["min"] = 0;
      data["max"] = 255;
      data["mqtt"] = addr_br + "." + String(i);
    }
  }
}

void WS_INDICATOR::dataIn(String addr, String val, String addr08, byte j) {
  if (j > WS_INDICATOR_LESD)
    return;

  if (addr08 == "l" + url + ".color" or addr08 == addr_color) {
    color[j] = StringToInt(val);
    if (!nead_redraw)
      nead_redraw = 3;
    return;
  }

  if (addr08 == "l" + url + ".br" or addr08 == addr_br) {
    br[j] = StringToInt(val);
    if (!nead_redraw)
      nead_redraw = 3;
    return;
  }
}

void WS_INDICATOR_Model_init() {
#ifdef WS_INDICATOR_NAME
  addModel(new WS_INDICATOR(WS_INDICATOR_NAME));
#else
  addModel(new WS_INDICATOR());
#endif
}