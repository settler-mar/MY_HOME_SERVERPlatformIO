class ds2450 : public OWModule {
public:
  ds2450(OneWire ds_, byte* addr_, JsonVariant& conf) : OWModule(ds_, addr_, conf) {
    if (conf.containsKey("mqtt")) {
      JsonString text = conf["mqtt"].as<JsonString>();
      valid = text.c_str() && text.size() == strlen(text.c_str()) && mqtt.set(text.c_str());
    }

    uint32_t period;
    if (conf.containsKey("interval")) {
      if (owNumber(conf["interval"], INT_MAX / T_PERIOD, period))
        interval = period < MIN_INTERVAL ? 3 : period;
      else valid = false;
    }
    local_name = "lds_analog." + String(getAddr(1)) + ":" + String(getAddr(6)) + ":" + String(getAddr(7));
  }

  uint32_t portId() const override { return local_name.localId(); }

  void startDevice() override {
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
    for (byte i = 0; i < 4; i++) {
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

  bool stageParams(JsonVariant&, JsonVariant&, bool&) override;
  void applyParams(JsonVariantConst row) override { interval = row["interval"].as<int>(); }
  bool configParams(JsonVariant&, byte is_local = 255) override;
  bool saveParams(File) override;
  virtual void loop();
  virtual void val(JsonVariant& /*,JsonDocument&*/);

private:
  void getAnalog();
  void convertAnalog();
  float value[4] = {};
  int interval = 3;

  SignalAddress mqtt;
  SignalAddress local_name;
};

bool ds2450::stageParams(JsonVariant& row, JsonVariant& response, bool& changed) {
  return owStageInterval(row, response, changed, interval);
}

bool ds2450::configParams(JsonVariant& c, byte is_local) {
  c["interval"] = interval;

  if (is_local) {
    String code = local_name.code();
    if (!code.length() || !c["local_name"].set(code)) return false;

    JsonArray data = c.createNestedArray("val");
    for (byte i = 0; i < 4; i++) {
      data.add(value[i]);
    }  
}
  return writeRoute(c, mqtt);
}

bool ds2450::saveParams(File configFile) {
  DynamicJsonDocument root_(1024);
  root_.to<JsonObject>();
  JsonVariant root = root_.as<JsonVariant>();

  getAddr(root);

  if (!configParams(root, 0)) return false;

  if (!SignalStore::write(root_, configFile) || configFile.println() != 2)
    return false;
  return true;
}

void ds2450::convertAnalog() {
  selectThis();
  ds_write(0x3c, 1); //DS2450_BEGIN_VOLTAGE_CONVERSION
  ds_write(0x0f, 1); //DS2450_REGISTER_4CHANNEL
  ds_write(0xaa, 1); //DS2450_READOUT_CONTROL
  ds_read();         // crc
  ds_read();
}

void ds2450::getAnalog() {
  byte data[12];

  // Serial.println("read ds2450");
  selectThis();
  ds_write(0xaa); //DS2450_MEMORY_READ_COMMAND
  ds_write(0x00); //DS2450_AD_CHANNELS_ADDR_LO
  ds_write(0x00); //DS2450_AD_CHANNELS_ADDR_HI
  for (byte j = 0; j < 10; j++) { // we need 9 bytes, last one for CRC
    data[j] = ds_read();
  }for (byte i = 0; i < 4; i++) {
    value[i] = (float)data[1 + i * 2] / 50.0;
  }

  return;
}

void ds2450::loop() {
  const uint32_t temp_period = t_sec % (uint32_t(interval) * T_PERIOD);

  if (temp_period == 0) {
    convertAnalog();
  }

  if (temp_period != T_PERIOD)
    return;
  getAnalog();

  for (byte i = 0; i < 4; i++) {
    pub_value(mqtt.text() + "." + String(i), String(value[i]));
    ModelSetLocalStart(local_name.code() + "." + String(i), value[i]);
  }
}

void ds2450::val(JsonVariant& root) {
  JsonObject data = root;
  JsonArray array = data.createNestedArray("data");

  for (byte i = 0; i < 4; i++) {
    JsonObject data = array.createNestedObject();
    data["code"] = local_name.code() + "." + String(i);
    data["type"] = "in.analog";
    data["val"] = value[i];
    data["min"] = 0;
    data["max"] = 5.1;
    data["units"] = "V";
    data["mqtt"] = mqtt.text() + "." + String(i);
    JsonObject port = data.createNestedObject("port");
    port["direction"] = "in";
    port["kind"] = "numeric";
  }
}
