
/**
 * servo module.  Servo motor output (ServoSmooth).
 *
 * https://alexgyver.ru/servosmooth/
 *
 * Parameters:
 *   SERVO_NAME                   — enables this module (required)
 *
 * Dependencies: MQTT_CLIENT, UN_
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "ServoSmooth.h"

class ServoModel : public BaseModule
{
public:
  ServoModel(uint8_t p, String name_ = "Servo pin");
  void loop();
  bool config_http(String url);
  void val(JsonDocument &root);
  void dataIn(String, String);

private:
  void configJson();
  void set(String);

  void updateOutPin(String);
  void updateOut();
  void updateOutSt(String);

  String baseJson = "/pages_base/servo.json";
  uint8_t pin;
  int value = 0;
  int st = 0;

  String mqtt_analog = "";
  String mqtt_d = "";
  byte mode = 0;
  byte invert = 0;
  byte min_val = 0;
  byte max_val = 180;

  word timer = 0;

  Servo servo;

  String mqtt;

#ifdef UN_drebizg
  word last_satate_dreb[UN_drebizg];
  byte last_satate_dreb_cnt = 0;
#endif
};

void ServoModel::configJson()
{
  File configFile = FileFS.open(baseJson, "r");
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

#ifndef MQTT_CLIENT
  removeItemByName(JSON["data"], "mqtt_analog");
  removeItemByName(JSON["data"], "mqtt_d");
#endif

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

ServoModel::ServoModel(uint8_t p, String name_)
{
  name = name_;
  pin = p;
  url = "servo-" + String(pin);

  mode = 0;
  invert = 0;
  min_val = 0;
  max_val = 180;

  mqtt_analog = "/servo_test/analog-" + String(pin);
  mqtt_d = "/servo_test/didgital-" + String(pin);
  configJson();

  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/" + url + ".json", "r");
  if (!configFile)
  {
    to_debug(3, "Failed to open Servo config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  deserializeJson(root, line);
  if (root.isNull())
  {
    to_debug(3, "Servo read cofig", "parseObject() failed");
  }
  else
  {
    mqtt_analog = root["mqtt_analog"].as<String>();
    mqtt_d = root["mqtt_d"].as<String>();
    mode = StringToInt(root["mode"].as<String>());
    invert = StringToInt(root["invert"].as<String>());
    min_val = StringToInt(root["min_val"].as<String>());
    max_val = StringToInt(root["max_val"].as<String>());

    subscribe_value(mqtt_analog);
    subscribe_value(mqtt_d);
  }

  servo.attach(pin);

  to_debug(2, "Servo init", name_);
}

void ServoModel::updateOutPin(String val_s)
{
  value = StringToWord(val_s);
  st = 1;
  updateOut();
}

void ServoModel::updateOutSt(String val_s)
{
  st = isTrue(val_s);
  updateOut();
}

void ServoModel::updateOut()
{
  if (!st)
  {
    servo.detach();
    ModelSetLocalStart(url + ".d", 0);
  }
  else
  {
    servo.attach(pin);
    ModelSetLocalStart(url + ".analog", value);
    ModelSetLocalStart(url + ".d", 255);
    timer = 0;
    if (value < min_val)
    {
      value = min_val;
    }
    if (value > max_val)
    {
      value = max_val;
    }
    if (invert)
    {
      servo.write(180 - value);
    }
    else
    {
      servo.write(value);
    }
  }
}

bool ServoModel::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id"))
  {
    mqtt_analog = server.arg("mqtt_analog");
    mqtt_d = server.arg("mqtt_d");

    mode = 0;
    if (server.hasArg("mode"))
    {
      mode = StringToInt(server.arg("mode"));
    }

    invert = 0;
    if (server.hasArg("invert"))
    {
      invert = StringToInt(server.arg("mode"));
    }

    min_val = 0;
    if (server.hasArg("min_val"))
    {
      min_val = StringToInt(server.arg("min_val"));
    }

    max_val = 180;
    if (server.hasArg("max_val"))
    {
      max_val = StringToInt(server.arg("max_val"));
    }
  }

  root["mqtt_analog"] = mqtt_analog;
  root["mqtt_d"] = mqtt_d;

  root["invert"] = invert;
  root["min_val"] = min_val;
  root["max_val"] = max_val;
  root["mode"] = mode;

  if (server.hasArg("id"))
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

    subscribe_value(mqtt_analog);
    subscribe_value(mqtt_d);
  }

  // root["val"]=value;
  root["addr_analog"] = url + ".analog";
  root["addr_d"] = url + ".d";
  root["id"] = "pin";

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void ServoModel::loop()
{
  if (mode == 1)
  {
    timer++;
    if (timer >= pulse_perion)
    {
      timer = 0;
      updateOutSt("0");
      ModelSetLocalStart(url + ".d", 0);
    }
  }
}

void ServoModel::dataIn(String addr, String val_s)
{
  if (addr == "l" + url + ".analog")
    updateOutPin(val_s);
  if (addr == "l" + url + ".d")
    updateOutSt(val_s);

  if (addr != mqtt_analog && addr != mqtt_d)
    return;
  to_debug(3, "Set servo val " + addr, val_s);
  if (addr == mqtt_analog)
  {
    updateOutPin(val_s);
  }
  else
  {
    updateOutSt(val_s);
  }
}

void ServoModel::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".d";
    data["type"] = "out.didgi";

    if (st)
    {
      data["val"] = 255;
    }
    else
    {
      data["val"] = 0;
    }
    data["mqtt"] = mqtt_d;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".analog";
    data["type"] = "out.analog";
    data["val"] = value;
    data["min"] = min_val;
    data["max"] = max_val;
    data["mqtt"] = mqtt_analog;
  }
}

void ServoModel_init()
{
  constexpr uint8_t PINS[] = SERVO_PINS;
#ifdef SERVO_NAME
  const String NAME_[] = SERVO_NAME;
#endif

  int cnt = COUNT(PINS);
  for (int i = 0; i < cnt; i++)
  {
#ifdef SERVO_NAME
    addModel(new ServoModel(PINS[i], NAME_[i]));
#else
    addModel(new ServoModel(PINS[i]));
#endif
  }
}
