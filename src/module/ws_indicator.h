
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
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    if (settingsInvalid) return;
    out.add(addr_br);
    out.add(addr_color);
  }
#endif
  WS_INDICATOR(String _name = "ws didgi");
  void loop();
  bool config_http(String url);
  void val(JsonDocument& root);
  void dataIn(const String &, const String &, const String &, byte);

private:
  bool recovered = false;
  bool settingsInvalid = false;
  // Adafruit_NeoPixel pixels = Adafruit_NeoPixel(WS_INDICATOR_LESD, 0, NEO_GRB + NEO_KHZ400);

  void configJson();
  void load();
  void init();
  void redraw();

  int color[WS_INDICATOR_LESD];
  byte br[WS_INDICATOR_LESD];
  byte pos = 0;

  // CRGB leds[WS_INDICATOR_LESD];

  SignalAddress addr_color;
  SignalAddress addr_br;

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
  DynamicJsonDocument root(1024);
  const String path = "/config/" + url + ".json";
  bool fromBackup = false;
  if (loadJsonFile(path, root, &fromBackup) && root.is<JsonObject>()) {
    const char *keys[] = {"color_addr", "addr_br"};
    const SignalAddress *current[] = {&addr_color, &addr_br};
    SignalAddress next[2];
    bool valid = true;
    for (byte i = 0; i < 2 && valid; i++) {
      if (!root.containsKey(keys[i])) {
        valid = next[i].tryCopy(*current[i]);
      } else {
        JsonString value = root[keys[i]].as<JsonString>();
        valid = !value.isNull() && value.size() == strlen(value.c_str()) && next[i].set(value.c_str());
      }
    }
    if (valid) {
      if (next[0] == "m/ws_indicator/color") next[0].clear();
      if (next[1] == "m/ws_indicator/br") next[1].clear();
      addr_color = std::move(next[0]);
      addr_br = std::move(next[1]);
      recovered = fromBackup;
      return;
    }
  }
  settingsInvalid = FileFS.exists(path) || FileFS.exists(path + ".bak");
  if (settingsInvalid) to_debug(3, "Invalid WS indicator settings", "External addresses disabled");
}

void WS_INDICATOR::init() {
  mqttRequestTopics();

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
  if (settingsInvalid) {
    server.send(409, "application/json", "{\"err\":\"Invalid stored WS indicator settings\"}");
    return true;
  }

  DynamicJsonDocument root(1024);

  String color_addr = addr_color.text();
  String br_addr = addr_br.text();
  if (color_addr.length() != addr_color.length() || br_addr.length() != addr_br.length()) {
    server.send(500, "application/json", "{\"err\":\"Data read failed\"}");
    return true;
  }

  bool update = server.method() == HTTP_POST && (server.hasArg("color_addr") || server.hasArg("addr_br"));
  if (update) {
    byte seen = 0;
    for (int i = 0; i < server.args(); i++) {
      String key = server.argName(i);
      byte bit = key == "color_addr" ? 1 : key == "addr_br" ? 2 : 0;
      if (!bit) continue;
      if (seen & bit) {
        server.send(400, "application/json", "{\"err\":\"Duplicate field\"}");
        return true;
      }
      seen |= bit;
      String value = server.arg(i);
      if (value.length() != strlen(value.c_str())) {
        server.send(400, "application/json", "{\"err\":\"Invalid address\"}");
        return true;
      }
      if (bit == 1) color_addr = std::move(value);
      else br_addr = std::move(value);
    }
  }

  if (!root["color_addr"].set(color_addr) || !root["addr_br"].set(br_addr)) {
    server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
    return true;
  }

  if (update) {
    SignalAddress next_color, next_br;
    if (!next_color.set(color_addr) || !next_br.set(br_addr)) {
      server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
      return true;
    }
    const bool changed = addr_color != next_color || addr_br != next_br;
    if ((changed || recovered) &&
        !saveJsonFileAtomic("/config/" + url + ".json", root, StorageOther, recovered)) {
      server.send(500, "application/json", "{\"err\":\"Data update failed\"}");
      return true;
    }
    recovered = false;
    if (changed) {
      addr_color = std::move(next_color);
      addr_br = std::move(next_br);
      init();
      redraw();
    }
    root["msg"] = "Data updated.";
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
      if (!settingsInvalid && !addr_color.empty()) data["mqtt"] = addr_color + "." + String(i);
    }
  }for (byte i = 0; i < WS_INDICATOR_LESD; i++) {
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ".br." + String(i);
      data["type"] = "out.analog";
      data["val"] = br[i];
      data["min"] = 0;
      data["max"] = 255;
      if (!settingsInvalid && !addr_br.empty()) data["mqtt"] = addr_br + "." + String(i);
    }
  }
}

void WS_INDICATOR::dataIn(const String &addr, const String &val, const String &addr08, byte j) {
  if (j >= WS_INDICATOR_LESD)
    return;

  if (addr08 == "l" + url + ".color" or (!settingsInvalid && !addr_color.empty() && addr08 == addr_color)) {
    color[j] = StringToInt(val);
    if (!nead_redraw)
      nead_redraw = 3;
    return;
  }

  if (addr08 == "l" + url + ".br" or (!settingsInvalid && !addr_br.empty() && addr08 == addr_br)) {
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
