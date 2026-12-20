
/**
 * gpio_exp module.  I2C GPIO expanders (PCF8574 / MCP23017 / PCA9555).
 *
 * Parameters:
 *   GPIO_EXP                     — {addr, type, name[, role, invert, mode]} entries
 *   DIDGI_URL                    — local address for direct GPIO group (optional)
 *   DIDGI_CONFIG_ADDR            — persistent-config suffix for direct GPIO group (optional)
 *   DIDGI_DEFAULT_ROLE           — direct GPIO role mask: 1=input, 0=output (optional)
 *   DIDGI_DEFAULT_INVERT         — direct GPIO inversion mask (optional)
 *   DIDGI_DEFAULT_MODE           — direct GPIO pulse-mode mask (optional)
 *
 * Dependencies: DIDGI_NAME, DIDGI_PINS, UN_
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#define TYPE_DIDGI 0
#define TYPE_PCF8574 1
#define TYPE_MCP23017 2
#define TYPE_PCA9555 3

struct GPIO_EXP_STRUCT
{
  uint8_t addr;
  byte type;
  String name;
  uint32_t default_role = 0x10000UL;
  word default_invert = 0;
  word default_mode = 0;
};

class GPIO_EXP_Model : public BaseModule
{
public:
  GPIO_EXP_Model(GPIO_EXP_STRUCT);
#ifdef DIDGI_PINS
  GPIO_EXP_Model();
#endif
  void loop();
  bool config_http(String url);
  String valStr();

  void dataIn(String, String, String, byte);
  bool canGetLocalValue() { return true; };
  String getLocalValue(String addr);

private:
  void startupInit();
  void configJson();
  void init();
  void save();
  void load();
  void update_role();
  void update_status();
  void updateOutPin(byte, String, byte, byte);

  uint16_t readGPIO();
  void writeByte(byte, byte);
  void writeWord(byte, uint16_t);
  void writeWordA(byte, uint16_t);
  void write(uint16_t);

  byte type;
  String baseJson = "/pages_base/gpio.json";
  uint8_t addr;

  byte pin_cnt;
  word role = 255;
  word invert = 0;
  word mode = 0;
  word timer[16] = {};

  uint32_t default_role = 0x10000UL;
  word default_invert = 0;
  word default_mode = 0;

  word last_satate = 0;
  String mqtt;

#ifdef UN_drebizg
  word last_satate_dreb[UN_drebizg];
  byte last_satate_dreb_cnt = 0;
#endif

#ifdef DIDGI_PINS
  byte pins_list[10];
#endif
};

void GPIO_EXP_Model::configJson()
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

  DynamicJsonDocument JSON(4096);
  deserializeJson(JSON, buf.get());

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  for (byte i = 0; i < JSON["data"].size(); i++)
  {
    if (JSON["data"][i]["type"] == "checkbox")
    {
      JsonObject d = JSON["data"][i].createNestedObject("value");
      uint32_t b = 1;
      for (byte i = 0; i < pin_cnt; i++)
      {
        d[String(b)] = "";
        b = b * 2;
      }
    }
  }

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return;
  }
  serializeJson(JSON, configFile);
  return;
}

void GPIO_EXP_Model::init()
{

  if ((~role) != 0)
  {
    subscribe_value(mqtt + "/#");
  }
  update_role();
#ifdef DIDGI_PINS
  if (type == TYPE_DIDGI)
  {
    // Direct outputs must never retain an ON level across a watchdog reboot.
    last_satate = 0;
    write(last_satate ^ invert);
  }
#endif
  update_status();
}

void GPIO_EXP_Model::update_role()
{
  if (type == TYPE_MCP23017)
  {
    writeWordA(0x00, role);
  }

  if (type == TYPE_PCA9555)
  {
    writeWordA(0x06, role); // role
    writeWordA(0x04, 0);    // invert
  }
#ifdef DIDGI_PINS
  if (type == TYPE_DIDGI)
  {
    word j = 1;
    for (byte i = 0; i < pin_cnt; i++)
    {
      pinMode(pins_list[i], (role & j) ? INPUT : OUTPUT);
      j = j * 2;
    }
  }
#endif
}

void GPIO_EXP_Model::update_status()
{
  uint16_t buf = role & readGPIO();

#ifdef UN_drebizg
  for (int j = 0; j < UN_drebizg; j++)
  {
    last_satate_dreb[j] = buf;
  }
#endif
  last_satate = (role & buf) | ((0xFFFF ^ role) & last_satate);

  write(last_satate ^ invert);
}

void GPIO_EXP_Model::save()
{
  File configFile = FileFS.open("/config/gpio" + PrintBytes(addr) + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open GPIO_EXP_ config file for writing");
    return;
  }

  DynamicJsonDocument root(1024);

  root["mqtt"] = mqtt;
  root["invert"] = invert;
  root["role"] = role;
  root["mode"] = mode;

  serializeJson(root, configFile);
  configFile.close();

  init();
}

GPIO_EXP_Model::GPIO_EXP_Model(GPIO_EXP_STRUCT data)
{
  url = "gpio-" + PrintBytes(data.addr);

  mqtt = "/didgital/" + url;

  addr = data.addr;
  name = data.name;
  type = data.type;

  pin_cnt = 16;

  default_role = data.default_role;
  default_invert = data.default_invert;
  default_mode = data.default_mode;

  if (type == TYPE_PCF8574)
  {
    pin_cnt = 8;
  }

  // TYPE_MCP23017 - 16
  // TYPE_PCA9555  - 16

  if (data.type == TYPE_PCA9555)
  {
    writeWord(0x02, 0); // clear bits
  }

  startupInit();
}

#ifdef DIDGI_PINS
GPIO_EXP_Model::GPIO_EXP_Model()
{
#ifdef DIDGI_URL
  url = DIDGI_URL;
#else
  url = "gpio";
#endif

  mqtt = "/didgital/" + url;

#ifdef DIDGI_CONFIG_ADDR
  addr = DIDGI_CONFIG_ADDR;
#else
  addr = 0;
#endif

#ifdef DIDGI_DEFAULT_ROLE
  default_role = DIDGI_DEFAULT_ROLE;
#endif
#ifdef DIDGI_DEFAULT_INVERT
  default_invert = DIDGI_DEFAULT_INVERT;
#endif
#ifdef DIDGI_DEFAULT_MODE
  default_mode = DIDGI_DEFAULT_MODE;
#endif

#ifdef DIDGI_NAME
  name = DIDGI_NAME;
#else
  name = "didgi pin";
#endif

  type = TYPE_DIDGI;

  constexpr byte PINS[] = DIDGI_PINS;
  pin_cnt = COUNT(PINS);
  for (byte i = 0; i < pin_cnt; i++)
  {
    pins_list[i] = PINS[i];
  }

  startupInit();
}
#endif

void GPIO_EXP_Model::startupInit()
{
  if (default_role <= 0xFFFFUL)
  {
    role = (word)default_role;
  }
  else
  {
    role = 0;
    word val = 1;
    for (int j = 0; j < pin_cnt / 2; j++)
    {
      role += val;
      val = val * 2;
    }
  }
  invert = default_invert;
  mode = default_mode;

  configJson();
  load();
  init();

  // last_satate=mcp.readGPIOAB();
}

void GPIO_EXP_Model::load()
{
  DynamicJsonDocument root(1024);

  File configFile = FileFS.open("/config/gpio" + PrintBytes(addr) + ".json", "r");
  if (!configFile)
  {
    Serial.println("Failed to open gpio config file for reding");
    return;
  }

  String line = configFile.readStringUntil('\n');
  // Serial.println(line);
  deserializeJson(root, line);
  if (root.isNull())
  {
    Serial.println("parseObject() failed");
    return;
  }

  mqtt = root["mqtt"].as<String>();

  role = StringToWord(root["role"].as<String>());
  invert = StringToWord(root["invert"].as<String>());
  mode = StringToWord(root["mode"].as<String>());
}

bool GPIO_EXP_Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.hasArg("id"))
  {

    mqtt = server.arg("mqtt");
    if (role != 65535)
    {
      subscribe_value(mqtt + "/#");
    }

    role = 0;
    invert = 0;
    mode = 0;
    if (server.hasArg("role"))
    {
      role = StringToInt(server.arg("role"));
    }
    if (server.hasArg("mode"))
    {
      mode = StringToInt(server.arg("mode"));
    }
    if (server.hasArg("invert_"))
    {
      invert = StringToInt(server.arg("invert_"));
    }

    for (uint8_t i = 0; i < server.args(); i++)
    {
      if (server.argName(i) == "role[]")
      {
        role = role + StringToInt(server.arg(i));
      }
      if (server.argName(i) == "invert_[]")
      {
        invert = invert + StringToInt(server.arg(i));
      }
      if (server.argName(i) == "mode[]")
      {
        mode = mode + StringToInt(server.arg(i));
      }
    }
  }

  JsonArray data = root.createNestedArray("role");
  JsonArray data_v = root.createNestedArray("val");
  word val = 1;
  for (int j = 0; j < pin_cnt; j++)
  {
    if (val & role)
    {
      data.add(val);
    }
    if (val & last_satate)
    {
      data_v.add(val);
    }
    val = val * 2;
  }

  JsonArray data2 = root.createNestedArray("invert_");
  val = 1;
  for (int j = 0; j < pin_cnt; j++)
  {
    if (val & invert)
    {
      data2.add(val);
    }
    val = val * 2;
  }

  JsonArray data3 = root.createNestedArray("mode");
  val = 1;
  for (int j = 0; j < pin_cnt; j++)
  {
    if (val & mode)
    {
      data3.add(val);
    }
    val = val * 2;
  }

  root["mqtt"] = mqtt;
  root["id"] = "gpio";
  root["local_name"] = url;

  if (server.hasArg("id"))
  {
    save();
    root["msg"] = "Data updated.";
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void GPIO_EXP_Model::loop()
{
  word val = 1;

  // update_role();

  if (mode > 0)
  {
    word t = mode & (65535 ^ role);
    for (int j = 0; j < pin_cnt; j++)
    {
      if (val & t)
      {
        timer[j]++;
        if (timer[j] >= pulse_perion)
        {
          timer[j] = 0;
          // mcp.digitalWrite(j, LOW);
          write(last_satate ^ invert);
          ModelSetLocalStart(url + "." + String(j), 0);
          if (j > 0)
          {
            last_satate = last_satate & (65535 - (1 << j));
          }
          else
          {
            last_satate = last_satate & (65534);
          };
        }
      }
      val = val * 2;
    }
  }

  if (role == 0)
    return;

  uint16_t buf = readGPIO();
  uint16_t t_buf;
  // to_debug(3,"buf",buf);
  buf = role & buf;
  // to_debug(3,"buf+role",buf);

#ifdef UN_drebizg
  t_buf = buf;
  uint16_t t_buf_n = buf;
  for (int j = 0; j < UN_drebizg; j++)
  {
    t_buf = t_buf & last_satate_dreb[j];
    t_buf_n = t_buf_n | last_satate_dreb[j];
  }
  last_satate_dreb[last_satate_dreb_cnt] = buf;
  last_satate_dreb_cnt++;
  if (last_satate_dreb_cnt >= UN_drebizg)
    last_satate_dreb_cnt = 0;

  buf = t_buf ^ t_buf_n;
  // t_buf=255^buf;
  t_buf = 0xFFFF;
  buf = (last_satate & buf) | (t_buf & t_buf_n);
#endif

  t_buf = buf ^ (last_satate & role);
  if (t_buf == 0)
    return;

  last_satate = (role & buf) | ((0xFFFF ^ role) & last_satate);
  // to_debug(3,"last_satate",last_satate);
  // last_satate = buf;

  val = 1;
  byte out;
  for (int j = 0; j < pin_cnt; j++)
  {
    if (role & val)
    {
      if (val & t_buf)
      {
        out = (val & last_satate) ? 255 : 0;
        // to_debug(3,"Send "+String(j),out);
        pub_value(mqtt + "/" + String(j), String(out));

        ModelSetLocalStart(url + "." + String(j), out);
      }
    }
    val = val * 2;
  }
}

void GPIO_EXP_Model::updateOutPin(byte j, String val_s, byte inv, byte is_local)
{
  word role_t = role;
  if (j < 127)
  {
    role_t = role_t >> j;
  }
  if (role_t & 1)
    return;

  byte val = StringToInt(val_s);
  val = val ? 1 : 0;
  if (j < 127)
  {
    last_satate = last_satate & (65535 - (1 << j));
    if (val == 1)
    {
      last_satate = last_satate + (1 << j);
    }
  }
  else
  {
    last_satate = last_satate & 65534;
    if (val == 1)
    {
      last_satate = last_satate + 1;
    }
  };

  val = val ^ inv;
  write(last_satate ^ invert);
  if (!is_local)
  {
    ModelSetLocalStart(url + "." + String(j), (val & 1) == 0 ? 0 : 255);
  }

  val = ((val & 1) == 0 ? LOW : HIGH);
  // Serial.println(val);
  // Serial.println(" ");
  // mcp.digitalWrite(j, val);

  if (val)
  {
    timer[j] = 0;
    // mcp_status=mcp_status|(1<<j);
  }
  else
  {
    // mcp_status=(mcp_status|(1<<j))^(1<<j);
  }
}

void GPIO_EXP_Model::dataIn(String addr, String val, String addr08, byte j)
{
  if (addr08 != "l" + url && addr08 != mqtt)
    return;
  // Serial.print("dataIn didgi: ");
  // Serial.print(addr);
  // Serial.print(" ");
  // Serial.print(val);
  // Serial.print(" ");
  // Serial.print(addr08);
  // Serial.print(" ");
  // Serial.println(j);

  byte local = (addr08 != "l" + url ? 1 : 0);

  word inv = invert;
  if (local)
  {
    if (j < 127)
    {
      inv = inv >> j;
    }
    inv = inv & 1;
  }
  else
  {
    inv = 0;
  }

  updateOutPin(j, val, (inv == 1 ? 1 : 0), local);
}

String GPIO_EXP_Model::getLocalValue(String addr)
{
  if (!addr.startsWith(url))
  {
    return "";
  }
  byte index = StringToInt(addr.substring(url.length() + 1));
  if (index < 0 || index >= pin_cnt)
  {
    return "";
  }
  return String((last_satate & (1 << index)) ? 255 : 0);
}

String GPIO_EXP_Model::valStr()
{
  String out = "{\"href\":\"/#" + url + "\",\"title\":\"" + name + "\",\"data\":[";
  word val = 1;
  for (int j = 0; j < pin_cnt; j++)
  {
    out += "{\"code\":\"" + url + "." + String(j) + "\",\"type\":\"" + ((val & role) ? "in" : "out") + ".didgi\",\"val\":\"" + ((last_satate & val) ? 255 : 0) + "\",\"mqtt\":\"" + mqtt + "/" + String(j) + "\"}";
    val = val * 2;
    if (j < pin_cnt - 1)
    {
      out += ",";
    }
  }
  out += "]}";
  return out;
}
/*void GPIO_EXP_Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["href"] = "/#" + url;
  data["title"] = name;
  JsonArray array2 = data.createNestedArray("data");

  word val = 1;
  for (int j = 0; j < pin_cnt; j++)
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + "." + String(j);
    if (val & role)
    {
      data["type"] = "in.didgi";
    }
    else
    {
      data["type"] = "out.didgi";
    }
    if (val & last_satate)
    {
      data["val"] = 255;
    }
    else
    {
      data["val"] = 0;
    }
    data["mqtt"] = mqtt + "/" + String(j);

    val = val * 2;
  }
}*/

void GPIO_EXP_Model::write(uint16_t data)
{
  data = data | role; // Без этого глючит PCF8574 на вход.
#ifdef DIDGI_PINS
  if (type == TYPE_DIDGI)
  {
    word j = 1;
    for (byte i = 0; i < pin_cnt; i++)
    {
      if (not(role & j))
      {
        digitalWrite(pins_list[i], (data & j) ? HIGH : LOW);
        Serial.print(pins_list[i]);
        Serial.print(" ");
        Serial.println((data & j) ? "HIGH" : "LOW");
      }
      j = j * 2;
    }
    return;
  }
#endif
  // data = data & (0xffff ^ role);

  // to_debug(3,"set to mcp",data);
  // to_debug(3,"type ",type);
  // to_debug(3,"addr ",addr);
  if (type == TYPE_MCP23017)
  {
    writeWordA(0x00, role);
  }

  Wire.beginTransmission(addr);
  if (pin_cnt == 16)
  {
    if (type == TYPE_PCA9555)
    {
      Wire.write(0x02);
    }

    if (type == TYPE_MCP23017)
    {
      Wire.write(0x12);
    }

    Wire.write(data & 0xFF);
    data = data >> 8;
  }
  Wire.write(data & 0xFF);
  Wire.endTransmission();
  // Serial.print("Write: ");
  // Serial.println(data, HEX);
}

void GPIO_EXP_Model::writeByte(byte _addr, byte data)
{
  Wire.beginTransmission(addr);
  Wire.write(_addr); // witch register?
  Wire.write(data);
  Wire.endTransmission();
}

void GPIO_EXP_Model::writeWord(byte _addr, uint16_t data)
{
  Wire.beginTransmission(addr);
  Wire.write(_addr);
  Wire.write(data >> 8);
  Wire.write(data & 0xFF);
  Wire.endTransmission();
}

void GPIO_EXP_Model::writeWordA(byte _addr, uint16_t data)
{
  Wire.beginTransmission(addr);
  Wire.write(_addr);
  Wire.write(data & 0xFF);
  Wire.write(data >> 8);
  Wire.endTransmission();
}

uint16_t GPIO_EXP_Model::readGPIO()
{
  uint16_t d = 0;

  if (type == TYPE_MCP23017)
  {
    Wire.beginTransmission(addr);
    Wire.write(0x12);
    Wire.endTransmission();
  }

  if (type == TYPE_PCA9555)
  {
    Wire.beginTransmission(addr);
    Wire.write(0x0);
    Wire.endTransmission();
  }

#ifdef DIDGI_PINS
  if (type == TYPE_DIDGI)
  {
    word j = 1;
    for (byte i = 0; i < pin_cnt; i++)
    {
      if ((role & j) and digitalRead(pins_list[i]))
      {
        d += j;
      }
      j = j * 2;
    }
  }
  else
  {
#endif
    if (pin_cnt == 16)
    { // тут было 8???!!!
      Wire.requestFrom(addr, 2);
      byte low_byte = 0;
      byte high_byte = 0;

      if (type == TYPE_PCA9555)
      {
        low_byte = Wire.read();

        /*Wire.beginTransmission(addr);
          Wire.write(0x01);
          Wire.endTransmission();
          Wire.requestFrom(addr,1);*/

        high_byte = Wire.read();
        // low_byte = Wire.read();
        // write(last_satate & (role ^ 0xffff));
      }

      if (type == TYPE_MCP23017)
      {
        low_byte = Wire.read();
        high_byte = Wire.read();
      }

      d = byte2word(high_byte, low_byte);
    }
    else
    {
      Wire.requestFrom(addr, (uint8_t)1);
      d = Wire.read();
      // Serial.println(d);
    }
#ifdef DIDGI_PINS
  }
#endif

  // d = d & role;
  d = d ^ invert;

  if (pin_cnt == 8)
  {
    d = d & 255;
  } // to_debug(3,"GPIO-"+String(pin_cnt),String(d));
  return d;
}

void GPIO_EXP_Model_init()
{

#ifdef GPIO_EXP
  GPIO_EXP_STRUCT data[] = GPIO_EXP;

  int cnt = COUNT(data);
  for (int i = 0; i < cnt; i++)
  {
    addModel(new GPIO_EXP_Model(data[i]));
  }
#endif

#ifdef DIDGI_PINS
  addModel(new GPIO_EXP_Model());
#endif
}
