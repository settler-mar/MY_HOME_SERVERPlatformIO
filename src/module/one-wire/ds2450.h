class ds2450 : public OWModule
{
public:
  ds2450(OneWire ds_, byte *addr_, JsonVariant &conf) : OWModule(ds_, addr_, conf)
  {
    if (conf.containsKey("mqtt"))
    {
      mqtt = conf["mqtt"].as<String>();
    }

    local_name = "ds_analog." + String(getAddr(1)) + ":" + String(getAddr(6)) + ":" + String(getAddr(7));

    selectThis();
    ds_write(0x55); //DS2450_WRITE_COMMAND
    ds_write(0x1c); //DS2450_VCC_CONTROL_BYTE_ADDR_LO
    ds_write(0x00); //DS2450_VCC_CONTROL_BYTE_ADDR_HI
    ds_write(0x40); //DS2450_VCC_POWERED
    ds_read();
    ds_read();
    ds_read();

    selectThis();
    ds_write(0x55); //DS2450_WRITE_COMMAND
    ds_write(0x08); //DS2450_CONTROL_STATUS_DATA_ADDR_LO
    ds_write(0x00); //DS2450_CONTROL_STATUS_DATA_ADDR_HI
    for (byte i = 0; i < 4; i++)
    {
      ds_write(0x08, 0); //DS2450_8_BIT_RESOLUTION
      ds_read();         // crc
      ds_read();
      ds_read();         // verify data
      ds_write(0x01, 0); //DS2450_POR_OFF_NO_ALARMS_5V_RANGE
      ds_read();         // crc
      ds_read();
      ds_read(); // verify data
    }
  }

  virtual void setParamsServer();
  virtual void configParams(JsonVariant &, byte is_local = 255);
  virtual void saveParams(File);
  virtual void loop();
  virtual void val(JsonVariant & /*,JsonDocument&*/);

private:
  void getAnalog();
  void convertAnalog();
  float value[4];
  int interval;

  String mqtt;
  String local_name;
};

void ds2450::setParamsServer()
{
  mqtt = server.arg("mqtt");

  interval = StringToInt(server.arg("interval"));
  if (interval < MIN_INTERVAL)
    interval = 3;
}

void ds2450::configParams(JsonVariant &c, byte is_local)
{
  c["mqtt"] = mqtt;

  if (is_local)
  {
    c["local_name"] = local_name;

    JsonArray data = c.createNestedArray("val");
    for (byte i = 0; i < 4; i++)
    {
      data.add(value[i]);
    }
  }
}

void ds2450::saveParams(File configFile)
{
  DynamicJsonDocument root_(1024);
  JsonVariant root = root_.createNestedObject("t");

  JsonArray data = root.createNestedArray("addr");
  getAddr(data);

  configParams(root, 0);

  serializeJson(root, configFile);
  configFile.println();
}

void ds2450::convertAnalog()
{
  selectThis();
  ds_write(0x3c, 1); //DS2450_BEGIN_VOLTAGE_CONVERSION
  ds_write(0x0f, 1); //DS2450_REGISTER_4CHANNEL
  ds_write(0xaa, 1); //DS2450_READOUT_CONTROL
  ds_read();         // crc
  ds_read();
}

void ds2450::getAnalog()
{
  byte data[12];

  // Serial.println("read ds2450");
  selectThis();
  ds_write(0xaa); //DS2450_MEMORY_READ_COMMAND
  ds_write(0x00); //DS2450_AD_CHANNELS_ADDR_LO
  ds_write(0x00); //DS2450_AD_CHANNELS_ADDR_HI
  for (byte j = 0; j < 10; j++)
  { // we need 9 bytes, last one for CRC
    data[j] = ds_read();
  }
  for (byte i = 0; i < 4; i++)
  {
    value[i] = (float)data[1 + i * 2] / 50.0;
  }

  return;
}

void ds2450::loop()
{
  byte temp_period = (t_sec % (interval * T_PERIOD));

  if (temp_period == 0)
  {
    convertAnalog();
  }

  if (temp_period != T_PERIOD)
    return;
  getAnalog();

  for (byte i = 0; i < 4; i++)
  {
    pub_value(mqtt + "." + String(i), String(value[i]));
    ModelSetLocalStart(local_name + "." + String(i), value[i]);
  }
}

void ds2450::val(JsonVariant &root)
{
  JsonObject data = root;
  JsonArray array = data.createNestedArray("data");

  for (byte i = 0; i < 4; i++)
  {
    JsonObject data = array.createNestedObject();
    data["code"] = local_name + "." + String(i);
    data["type"] = "in.analog";
    data["val"] = value[i];
    data["min"] = 0;
    data["max"] = 5.1;
    data["units"] = "V";
    data["mqtt"] = mqtt + "." + String(i);
  }
}