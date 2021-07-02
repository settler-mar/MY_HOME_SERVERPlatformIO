#include <FastLED.h>
#include "Ticker.h"

class WS_DIDGI : public BaseModule
{
public:
  WS_DIDGI(String _name = "ws didgi");
  void loop();
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);
  String get_name() { return url; };

private:
  void dotUpdate();

#define WS_DIDGI_LESD 7 * 4 + 2
  CRGB leds[WS_DIDGI_LESD];

  void configJson();
  void load();
  void init();
  boolean save(boolean nead_init = true);
  void redraw();

  void displaySegments(int startindex, int number);

  String url = "ws-didgi";
  String name;

  int color = 0;
  String value = "----";
  byte dot = 11;
  byte br = 200;
  byte pos = 0;
  byte dot_time;

  boolean dot_stat = false;

  String addr_val = "lclock.time_sh";
  String addr_color = "m/ws_didgi/color";
  String addr_dot = "m/ws_didgi/dot";
  String addr_br = "m/ws_didgi/br";

  uint32_t colorRGB = 0x1111FF; // Change this if you want another default color, for example CRGB::Blue
  uint32_t colorOFF = 0x000000; // Color of the segments that are 'disabled'. You can also set it to CRGB::Black
};

WS_DIDGI::WS_DIDGI(String _name)
{
  name = _name;

  configJson();
  load();
  init();

  redraw();
}

void WS_DIDGI::configJson()
{
  File configFile = FileFS.open("/pages_base/ws_didgi.json", "r");
  if (!configFile)
  {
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
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

void WS_DIDGI::dotUpdate()
{
  if (dot < 4)
  {
    dot_stat = false;
    ModelSetLocalStart(url + ".dot_st", dot > 0);
    leds[14] = dot % 2 ? colorRGB : 0;
    leds[15] = dot > 1 ? colorRGB : 0;
    FastLED.show();
    return;
  }

  byte t = dot;
  t = (t - (t % 4)) / 4;
  dot_time = T_PERIOD * t / 4;

  t = dot % 4;

  if (dot_stat)
  {
    if (t == 3)
    {
      leds[14] = colorRGB;
      leds[15] = 0;
    }
    else
    {
      leds[14] = 0;
      leds[15] = 0;
    }
  }
  else
  {
    if (t == 0)
    {
      leds[14] = colorRGB;
      leds[15] = colorRGB;
    }
    else if (t == 1)
    {
      leds[14] = 0;
      leds[15] = colorRGB;
    }
    else if (t == 2)
    {
      leds[14] = colorRGB;
      leds[15] = 0;
    }
    else
    {
      leds[14] = 0;
      leds[15] = colorRGB;
    }
  }

  dot_stat = not dot_stat;
  ModelSetLocalStart(url + ".dot_st", dot_stat);
  FastLED.show();
}

void WS_DIDGI::redraw()
{
  displaySegments(0, 3);
  displaySegments(7, 2);
  displaySegments(16, 1);
  displaySegments(23, 0);
  FastLED.show();
}

void WS_DIDGI::load()
{
  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open WS-DIDGI config file for reding");
    return;
  }

  DynamicJsonDocument root(1024);

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "WS didgi read cofig", "parseObject() failed");
    return;
  }

  loadStr(addr_val, "val_addr", root);
  loadStr(addr_color, "color_addr", root);
  loadStr(addr_dot, "dot_addr", root);
  loadStr(addr_br, "addr_br", root);
  loadInt(color, "color", root);
  if (color > 257)
    color = 256;
  loadInt(dot, "dot", root);
  loadInt(br, "br", root);
  loadInt(pos, "pos", root);
}

bool WS_DIDGI::save(boolean nead_init)
{
  DynamicJsonDocument root(1024);

  //генерируем массив
  varToDict(addr_val, "val_addr", root);
  varToDict(addr_color, "color_addr", root);
  varToDict(addr_dot, "dot_addr", root);
  varToDict(addr_br, "addr_br", root);
  varToDict(color, "color", root);
  varToDict(dot, "dot", root);
  varToDict(br, "br", root);
  varToDict(pos, "pos", root);

  File configFile = FileFS.open("/config/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open config file for writing");
    return false;
  }
  else
  {
    serializeJson(root, configFile);
    configFile.close();
  }

  if (nead_init)
  {
    init();
  }
  redraw();
  return true;
}

void WS_DIDGI::displaySegments(int startindex, int number)
{
  number = value.charAt(number);
  if (number == 32)
  {
    number = 12;
  }
  else if (number == 95)
  {
    number = 13;
  }
  else if (number == 45)
  {
    number = 14;
  }
  else if (number > 96)
  {
    number = 15 + number - 97;
  }
  else if (number > 64)
  {
    number = 15 + number - 65;
  }
  else
  {
    number = number - 48;
  }
  if (number > 20)
  {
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

  if (pos == 1)
  {
    startindex = WS_DIDGI_LESD - startindex - 7;
  }

  for (int i = 0; i < 7; i++)
  {
    byte k = i;
    if (pos == 1)
    {
      if (k < 6)
      {
        k = (k + 3) % 6;
      }
    }
    leds[k + startindex] = ((numbers[number] & 1 << i) == 1 << i) ? colorRGB : 0;
  }
}

void WS_DIDGI::init()
{
  subscribe_value(addr_val);
  subscribe_value(addr_br);
  subscribe_value(addr_color);
  subscribe_value(addr_dot);

  FastLED.addLeds<WS_CHIPSET, WS_DIDGI_PINS, WS_COLOR_ORDER>(leds, WS_DIDGI_LESD).setCorrection(TypicalLEDStrip);
  //pixels.setPin(WS_DIDGI_PINS);
  //pixels.updateLength(WS_DIDGI_LESD);
  //pixels.updateType(NEO_GRB + NEO_KHZ800);
  //pixels.setPin(pin);
  //pixels.begin();
  FastLED.setBrightness(255);

  colorRGB = color_wheel_br(color, br);
  dotUpdate();
}

void WS_DIDGI::loop()
{
  if (dot > 0)
  {
    dot_time--;
    if (dot_time == 0)
    {
      dotUpdate();
    }
  }
}

void WS_DIDGI::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

bool WS_DIDGI::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("val_addr"))
  {
    value = server.arg("value");
    addr_val = server.arg("val_addr");
    addr_color = server.arg("color_addr");
    addr_dot = server.arg("dot_addr");
    addr_br = server.arg("addr_br");
    color = StringToInt(server.arg("color"));
    if (color > 257)
      color = 256;
    dot = StringToInt(server.arg("dot"));
    br = StringToInt(server.arg("br"));
    pos = StringToInt(server.arg("pos"));
  }

  root["color"] = color;
  root["value"] = value;
  root["dot"] = dot;
  root["val_addr"] = addr_val;
  root["color_addr"] = addr_color;
  root["dot_addr"] = addr_dot;
  root["br"] = br;
  root["addr_br"] = addr_br;
  root["pos"] = pos;

  if (server.hasArg("val_addr"))
  {
    if (save(true))
    {
      root["msg"] = "Data updated.";
    }
    else
    {
      root["err"] = "Data updated error.";
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void WS_DIDGI::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;

  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".color";
    data["type"] = "out.color";
    data["val"] = color;
    data["mqtt"] = addr_color;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".br";
    data["type"] = "out.analog";
    data["val"] = br;
    data["min"] = 0;
    data["max"] = 255;
    data["mqtt"] = addr_br;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".txt";
    data["type"] = "in.text";
    data["val"] = value;
    data["mqtt"] = addr_val;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".dot_st";
    data["type"] = "in.didgi";
    data["val"] = dot_stat;
  }
}

void WS_DIDGI::dataIn(String addr, String val)
{
  if (addr == "l" + url + ".color" or addr == addr_color)
  {
    color = StringToInt(val);
    colorRGB = color_wheel_br(color, br);
    //redraw();
    save(false);
    return;
  }

  if (addr == "l" + url + ".br" or addr == addr_br)
  {
    br = StringToInt(val);
    colorRGB = color_wheel_br(color, br);
    //redraw();
    save(false);
    return;
  }

  if (addr == "l" + url + ".dot" or addr == addr_dot)
  {
    dot = StringToInt(val);
    dotUpdate();
    //redraw();
    save(false);
    return;
  }

  if (addr == "l" + url + ".txt" or addr == addr_val)
  {
    val.replace(":", "");
    val.replace(".", "");
    val.replace(",", "");
    value = val.substring(0, 4);
    redraw();
    return;
  }
}

void WS_DIDGI_Model_init()
{
#ifdef WS_DIDGI_NAME
  addModel(new WS_DIDGI(WS_DIDGI_NAME));
#else
  addModel(new WS_DIDGI());
#endif
}