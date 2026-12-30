class ds18b20 : public OWModule {
public:
  ds18b20(OneWire ds_, byte* addr_, JsonVariant& conf) : OWModule(ds_, addr_, conf) {
    if (conf.containsKey("mqtt")) {
      JsonString text = conf["mqtt"].as<JsonString>();
      valid = text.c_str() && text.size() == strlen(text.c_str()) && mqtt.set(text.c_str());
    }
    uint32_t period;
    if (conf.containsKey("interval")) {
      if (owNumber(conf["interval"], INT_MAX / T_PERIOD, period))
        interval = period < MIN_INTERVAL ? MIN_INTERVAL : period;
      else valid = false;
    }

    local_name = "lds_temp." + String(getAddr(1)) + ":" + String(getAddr(6)) + ":" + String(getAddr(7));
  }

  uint32_t portId() const override { return local_name.localId(); }

  void startDevice() override {
    selectThis();
    ds_write(0, 1);
    ds_write(0, 1);
    //ds.write(0x1F, 1); //9 bit - 93ms - 0.5*C
    ds_write(0x3F, 1); //10 bit - 187 ms - 0.25*C
    //ds.write(0x5F, 1); //11 bit - 375 ms - 0.125*C
    //ds.write(0x7F, 1); //12 bit - 750 ms - 0.0625*C

    selectThis();
    ds_write(0x48); // copy scratchpad to EEPROM
    delay(15);      // wait for end of write
  }

  bool stageParams(JsonVariant&, JsonVariant&, bool&) override;
  void applyParams(JsonVariantConst row) override { interval = row["interval"].as<int>(); }
  bool configParams(JsonVariant&, byte is_local = 255) override;
  bool saveParams(File) override;
  virtual void loop();
  virtual void val(JsonVariant&);

private:
  void getTemp();
  float celsius = 0;
  int interval = MIN_INTERVAL;

  SignalAddress mqtt;

  SignalAddress local_name;
};

bool ds18b20::stageParams(JsonVariant& row, JsonVariant& response, bool& changed) {
  return owStageInterval(row, response, changed, interval);
}

bool ds18b20::configParams(JsonVariant& c, byte is_local) {
  c["interval"] = interval;

  if (is_local) {
    String code = local_name.code();
    if (!code.length() || !c["local_name"].set(code)) return false;
    c["val"] = celsius;
  }
  return writeRoute(c, mqtt);
}

bool ds18b20::saveParams(File configFile) {
  DynamicJsonDocument root_(1024);
  root_.to<JsonObject>();
  JsonVariant root = root_.as<JsonVariant>();
  getAddr(root);

  if (!configParams(root, 0)) return false;

  if (!SignalStore::write(root_, configFile) || configFile.println() != 2)
    return false;
  return true;
}

void ds18b20::getTemp() {
  byte type_s;
  byte data[12];

  switch (getAddr(0)) {
  case 0x10:
    //Chip = DS18S20
    type_s = 1;
    break;
  case 0x28:
    //Chip = ds18b20
    type_s = 0;
    break;
  case 0x22:
    //Chip = DS1822;
    type_s = 0;
    break;
  default:
    return;
  }

  //calculate_temp();
  //delay(1000);     // maybe 750ms is enough, maybe not

  selectThis();
  ds_write(0xBE); // Read Scratchpad

  for (byte i = 0; i < 9; i++) { // we need 9 bytes
    data[i] = ds_read();
  }// Convert the data to actual temperature
  // because the result is a 16 bit signed integer, it should
  // be stored to an "int16_t" type, which is always 16 bits
  // even when compiled on a 32 bit processor.
  int16_t raw = (data[1] << 8) | data[0];
  if (type_s) {
    raw = raw << 3; // 9 bit resolution default
    if (data[7] == 0x10) {
      // "count remain" gives full 12 bit resolution
      raw = (raw & 0xFFF0) + 12 - data[6];
    }  
}
  else {
    byte cfg = (data[4] & 0x60);
    // at lower res, the low bits are undefined, so let's zero them
    if (cfg == 0x00)
      raw = raw & ~7; // 9 bit resolution, 93.75 ms
    elif(cfg == 0x20)
      raw = raw & ~3; // 10 bit res, 187.5 ms
    elif(cfg == 0x40)
      raw = raw & ~1; // 11 bit res, 375 ms
    //// default is 12 bit resolution, 750 ms conversion time
  }

  celsius = (float)raw / 16.0;

  return;
}

void ds18b20::loop() {
  const uint32_t temp_period = t_sec % (uint32_t(interval) * T_PERIOD);
  if (temp_period != 0)
    return;
  getTemp();

  if (celsius > 124 || celsius < -54)
    return;

  pub_value(mqtt, celsius);
  ModelSetLocalStart(local_name.code(), celsius);
}

void ds18b20::val(JsonVariant& root) {
  JsonObject data = root;

  data["code"] = local_name.code();
  data["type"] = "in.analog";
  data["val"] = celsius;
  data["units"] = "*C";
  data["min"] = "-85";
  data["max"] = "125";
  data["mqtt"] = mqtt;
  JsonObject port = data.createNestedObject("port");
  port["direction"] = "in";
  port["kind"] = "temperature";
}
