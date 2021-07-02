#include <TM1637Display.h>

class TM1637 : public BaseModule
{
public:
  TM1637(uint8_t pinClk, uint8_t pinDIO, String name_ = "tm1637");
  void menuItem(JsonDocument &root);
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);
  String get_name() { return url; };

private:
  TM1637Display tm1637 = TM1637Display();

  void load();
  void init();
  void configJson();
  String url;
  String name;

  String addr;
  byte br;
  float level;
};

void TM1637::configJson()
{
  File configFile = FileFS.open("/pages_base/tm1637.json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open json file");
    return;
  }

  size_t size = configFile.size();
  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  DynamicJsonDocument JSON(1024);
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

void TM1637::load()
{
  br = 0x2F;
  addr = 'ltest';
  level = 0;

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    File configFile = FileFS.open("/analog.json", "r");
    if (!configFile)
    {
      to_debug(3, "Failed to open ANALOG config file for reding");
      return;
    }
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "Analog read cofig", "parseObject() failed");
  }
  else
  {
    addr = root["addr"].as<String>();
    br = StringToInt(root["br"].as<String>());
  }
}

void TM1637::init()
{
  subscribe_value(addr);
  tm1637.setBrightness(br);
  tm1637.showNumberDec(level, false);
}

TM1637::TM1637(uint8_t pinClk, uint8_t pinDIO, String name_)
{
  tm1637.begin(pinClk, pinDIO);
  name = name_;
  url = "tm1637-" + String(pinClk);

  configJson();
  load();
  init();
}

void TM1637::menuItem(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["url"] = "/#" + url;
}

bool TM1637::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("addr"))
  {
    addr = server.arg("addr");
    br = StringToInt(server.arg("br"));
  }

  root["addr"] = addr;
  root["br"] = br;

  if (server.hasArg("addr"))
  {
    File configFile = FileFS.open("/config/" + url + ".json", "w");
    if (!configFile)
    {
      to_debug(3, "Failed to open config file for writing");
      root["err"] = "Data updated error.";
    }
    else
    {
      serializeJson(root, configFile);
      configFile.close();
      root["msg"] = "Data updated.";
    }
    init();
  }

  root["val"] = level;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void TM1637::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  data["code"] = url;
  data["type"] = "out.analog";
  data["val"] = level;
  data["mqtt"] = addr;
}

void TM1637::dataIn(String addr_, String val)
{
  if (addr_ != addr && addr_ != "l" + url)
    return;
  float val_ = StringToFloat(val);
  tm1637.showNumberDec(val_, false);
  ModelSetLocalStart(url, val);
}

void TM1637_Model_init()
{
  constexpr uint8_t PINS_[][2] = TM1637_PINS;
#ifdef TM1637_NAME
  const String NAME_[] = TM1637_NAME;
#endif

  int cnt = COUNT(PINS_);
  for (int i = 0; i < cnt; i++)
  {
#ifdef TM1637_NAME
    addModel(new TM1637(PINS_[i][0], PINS_[i][1], NAME_[i]));
#else
    addModel(new TM1637(PINS_[i][0], PINS_[i][1]));
#endif
  }
}