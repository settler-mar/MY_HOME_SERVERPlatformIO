class ds2408 : public OWModule {
public:
  ds2408(OneWire ds_, byte* addr_, JsonVariant& conf) : OWModule(ds_, addr_, conf) {
    local_name = "lds_d." + String(getAddr(1)) + ":" + String(getAddr(6)) + ":" + String(getAddr(7));

    a0 = addr_[0];
    const char* keys[] = {"role", "invert_", "start", "mode"};
    byte* masks[] = {&role, &invert_, &start, &mode};
    for (byte i = 0; i < 4; i++) {
      uint32_t mask;
      if (!conf.containsKey(keys[i])) continue;
      if (owNumber(conf[keys[i]], 255, mask)) *masks[i] = mask;
      else valid = false;
    }
    last_out = start & role;
    for (byte i = 0; i < 8; i++) timer[i] = pulse_perion;
    if (conf.containsKey("mqtt")) {
      JsonString text = conf["mqtt"].as<JsonString>();
      valid = valid && text.c_str() && text.size() == strlen(text.c_str()) && mqtt.set(text.c_str());
      if (mqtt == "m/home/room1/ds_didgi") mqtt.clear();
    }
  }

  uint32_t portId() const override { return local_name.localId(); }

  void startDevice() override {
    setPortVal(start ^ invert_);
  }
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override {
    if (role != 255)
      out.add(mqtt, "/#");
  }
#endif

  bool stageParams(JsonVariant&, JsonVariant&, bool&) override;
  void applyParams(JsonVariantConst) override;
  bool configParams(JsonVariant&, byte is_local = 255) override;
  bool saveParams(File) override;
  virtual void loop();
  virtual void val(JsonVariant&);

  virtual void dataIn(const String &, const String &, const String &, byte);

private:
  void updateOutPin(byte, String, byte inv = 0);
  void setPortVal(byte);
  void showMask(JsonVariant&, const char*, byte);
#ifdef UN_drebizg
  byte last_satate_dreb[UN_drebizg] = {};
#endif

  SignalAddress mqtt;

  byte a0 = 0;
  SignalAddress local_name;

  byte last_out = 0;
  byte last_satate = 0;
  byte role = 0;
  byte invert_ = 0;
  byte start = 0;
  byte mode = 0;

  word timer[8];
};

void ds2408::showMask(JsonVariant& c, const char* key, byte value) {
  if (a0 != 0x29) {
    c[key] = value;
    return;
  }
  JsonArray data = c.createNestedArray(key);
  for (unsigned bit = 1; bit <= 128; bit <<= 1)
    if (value & bit) data.add(bit);
}

bool ds2408::stageParams(JsonVariant& row, JsonVariant& response, bool& changed) {
  String text;
  bool full;
  if (!owArg("mask_form", text, full) || (full && (a0 != 0x29 || text != "1")))
    return false;
  const char* keys[] = {"role", "invert_", "start", "mode"};
  const byte current[] = {role, invert_, start, mode};
  for (byte i = 0; i < 4; i++) {
    bool scalar;
    if (!owArg(keys[i], text, scalar)) return false;
    uint32_t value = 0;
    if (scalar && !owNumber(text.c_str(), text.length(), 255, value)) return false;
    bool list = false;
    String arrayKey = String(keys[i]) + "[]";
    for (int j = 0; j < server.args(); j++) {
      if (server.argName(j) != arrayKey) continue;
      text = server.arg(j);
      uint32_t bit;
      if (scalar || !owNumber(text.c_str(), text.length(), 128, bit) ||
          !bit || (bit & (bit - 1)) || (value & bit)) return false;
      value |= bit;
      list = true;
    }
    if (!scalar && !list && !full) continue;
    changed = changed || value != current[i];
    row[keys[i]] = value;
    showMask(response, keys[i], value);
  }
  return true;
}

void ds2408::applyParams(JsonVariantConst row) {
  role = row["role"].as<byte>();
  invert_ = row["invert_"].as<byte>();
  start = row["start"].as<byte>();
  mode = row["mode"].as<byte>();
  for (byte i = 0; i < 8; i++) timer[i] = pulse_perion;
}

bool ds2408::configParams(JsonVariant& c, byte is_local) {
  if (is_local) {
    showMask(c, "role", role);
    showMask(c, "invert_", invert_);
    showMask(c, "start", start);
    showMask(c, "mode", mode);
    showMask(c, "val", last_satate | last_out);
    if (a0 == 0x29) c["mask_form"] = 1;
    String code = local_name.code();
    if (!code.length() || !c["local_name"].set(code)) return false;
  }
  else {
    c["role"] = role;
    c["invert_"] = invert_;
    c["start"] = start;
    c["mode"] = mode;
  }
  return writeRoute(c, mqtt);
}

bool ds2408::saveParams(File configFile) {
  DynamicJsonDocument root_(2048);
  root_.to<JsonObject>();
  JsonVariant root = root_.as<JsonVariant>();

  getAddr(root);

  if (!configParams(root, 0)) return false;

  if (!SignalStore::write(root_, configFile) || configFile.println() != 2)
    return false;

  return true;
}

void ds2408::loop() {
  if (mode > 0) {
    byte val = 1;
    byte t = mode & (~role);
    for (int j = 0; j < 8; j++) {
      if (val & t) {
        if (timer[j] < pulse_perion) {
          timer[j]++;

          if (timer[j] == pulse_perion) {
            updateOutPin(j, "0");
          }
        }
      }    val = val * 2;
    }  
}

  if (role == 0)
    return; //если нет выключателей то сразу выходим

  //Чтение данных выключателя
  selectThis();
  ds_write(0xF5);
  ds_write(0x44); //ALR=0;IM=1;TOG=0;IC=0;CHS1=0;CHS0=1;CRC1=0;CRC0=0
  ds_write(0xFF);
  ds_write(0x44); //ALR=0;IM=1;TOG=0;IC=0;CHS1=0;CHS0=1;CRC1=0;CRC0=0
  ds_write(0xFF);
  byte buf = ds_read();

  if (a0 == 0x29 || a0 == 0x85) {
    buf = buf & role;
  }

#ifdef UN_drebizg
  byte t_buf = buf;
  byte t_buf_n = buf;
  for (int j = 0; j < UN_drebizg - 1; j++) {
    t_buf = t_buf & last_satate_dreb[j];
    t_buf_n = t_buf_n | last_satate_dreb[j];
    last_satate_dreb[j] = last_satate_dreb[j + 1];
  }last_satate_dreb[UN_drebizg - 1] = buf;

  buf = t_buf ^ t_buf_n;
  t_buf = 255 ^ buf;
  buf = (last_satate & buf) | (t_buf & t_buf_n);
#endif

  if (last_satate != buf) {
    if (a0 == 0x12) {
      if (invert_ == 1) {
        buf = !buf;
      }    if (buf) {
        pub_value(mqtt, "255"); //значение выкл
        ModelSetLocalStart(local_name.code(), 255);
      }
      else {
        pub_value(mqtt, "0"); //значение вкл
        ModelSetLocalStart(local_name.code(), 0);
      };
    };
    if (a0 == 0x29 || a0 == 0x85) {
      byte j = last_satate ^ buf;
      byte inv = buf ^ invert_;
      if (j) {
        byte q = 0;
        for (; q < 8; q++) {
          byte mask = 1 << q;
          if (mask & j) {
            byte val = mask & inv;
            if (val) {
              if (!mqtt.empty()) pub_value(mqtt.text() + "/" + String(q), "255");
              ModelSetLocalStart(local_name.code() + "." + String(q), 255);
            }
            else {
              if (!mqtt.empty()) pub_value(mqtt.text() + "/" + String(q), "0");
              ModelSetLocalStart(local_name.code() + "." + String(q), 0);
            }
          }
        }
      }
    }  last_satate = buf;
  }
}

void ds2408::setPortVal(byte val) {
  //to_debug(3,String(val));
  selectThis();
  if (a0 == 0x12) {
    ds_write(0xf5);
    ds_write(0x04);
    ds_write(0x00);
    ds_read();
  }if (a0 == 0x29 || a0 == 0x85) {
    ds_write(0x5A);
  }ds_write(~val);
  ds_write(val);
}

void ds2408::updateOutPin(byte j, String val_s, byte inv) {
  byte val;
  val = StringToInt(val_s);

  if (a0 == 0x12 && role == 2) {
    if (val ^ invert_) {
      if (inv) {
        ModelSetLocalStart(local_name.code(), 255);
      }    setPortVal(0xFF); //значение выкл
    }
    else {
      if (inv) {
        ModelSetLocalStart(local_name.code(), 0);
      }    setPortVal(0x00); //значение вкл
      timer[0] = 0;
    }  return;
  }

  byte v = 0;
  byte n = 1 << j;

  if ((~role) & n) {
    if (val) {
      last_out = (last_out | n); //зажечь
      ModelSetLocalStart(local_name.code() + "." + String(j), 255);
      timer[j] = 0;
    }
    else {
      n = ~n;
      last_out = (last_out & n); //погасить
      ModelSetLocalStart(local_name.code() + "." + String(j), 0);
    }  val = last_out ^ invert_;
    val = val & (~role);

    val = val | (role ^ start);
    setPortVal(val);
  }
}

void ds2408::dataIn(const String &addr, const String &val, const String &addr08, byte j) {
  if (!available() || j >= 8) return;
  if (a0 == 0x12 && !local_name.matches(addr))
    return;
  if (a0 != 0x12 && !local_name.matches(addr08))
    return;
  updateOutPin(j, val, 0);
}

void ds2408::val(JsonVariant& root /*,JsonDocument& base_*/) {
  JsonObject data = root;

  /*JsonArray array = root;

  JsonObject base=base_;*/

  if (a0 == 0x12) { //для однопортового ds2406
    //JsonObject data = array.createNestedObject();

    //data["title"]=base["type"].as<String>()+" ("+base["code"].as<String>()+")";
    //data["url"]=base["href"];
    data["code"] = local_name.code();

    if (role) {
      data["type"] = "in.didgi";
    }
    else {
      data["type"] = "out.didgi";
    }  data["val"] = last_satate;
    if (!mqtt.empty()) data["mqtt"] = mqtt;
    data.createNestedObject("port")["available"] = false;
    return;
  }

  JsonArray array = data.createNestedArray("data");
  byte val = 1;
  int j = 0;

  if (a0 == 0x85) {
    j = 1;
  }byte val_ = (last_satate | last_out);
  for (; j < 8;) {
    JsonObject data = array.createNestedObject();
    //data["title"]=base["type"].as<String>()+" ("+base["code_sm"].as<String>()+")"+" ["+String(j)+"]";
    //data["url"]=base["href"];
    data["code"] = local_name.code() + "." + String(j);
    if (val & role) {
      data["type"] = "in.didgi";
    }
    else {
      data["type"] = "out.didgi";
    }  if (val & (val_)) {
      data["val"] = 255;
    }
    else {
      data["val"] = 0;
    }
    if (!mqtt.empty()) data["mqtt"] = mqtt.text() + "/" + String(j);
    JsonObject port = data.createNestedObject("port");
    if (a0 == 0x29 && (val & role)) {
      port["direction"] = "in";
      port["kind"] = "event";
    } else {
      port["available"] = false;
    }

    val = val * 2;
    if (a0 == 0x85) { //для 2-х портов
      j = j + 3;
      if (j > 4)
        return;
    }
    else {
      j++;
    }  
} /**/
}
