class ds2408 : public OWModule
{
public:
  ds2408(OneWire ds_, byte *addr_, JsonVariant &conf) : OWModule(ds_, addr_, conf)
  {
    local_name = "ds_d." + String(getAddr(1)) + ":" + String(getAddr(6)) + ":" + String(getAddr(7));

    a0 = addr_[0];
    if (conf.containsKey("role"))
    {
      role = StringToInt(conf["role"].as<String>());
    }
    if (conf.containsKey("invert_"))
    {
      invert_ = StringToInt(conf["invert_"].as<String>());
    }
    if (conf.containsKey("start"))
    {
      start = StringToInt(conf["start"].as<String>());
      last_out = start & role;
    }
    if (conf.containsKey("mode"))
    {
      mode = StringToInt(conf["mode"].as<String>());
    }

    if (conf.containsKey("mqtt"))
    {
      mqtt = conf["mqtt"].as<String>();
    }
    if (role != 255)
    {
      subscribe_value(mqtt + "/#");
    }
    setPortVal(start ^ invert_);
  }

  virtual void setParamsServer();
  virtual void configParams(JsonVariant &, byte is_local = 255);
  virtual void saveParams(File);
  virtual void loop();
  virtual void val(JsonVariant &);

  virtual void dataIn(String, String, String, byte);

private:
  void updateOutPin(byte, String, byte inv = 0);
  void setPortVal(byte);
#ifdef UN_drebizg
  byte last_satate_dreb[UN_drebizg];
#endif

  String mqtt = "m/home/room1/ds_didgi";

  byte a0 = 0;
  String local_name;

  byte last_out = 0;
  byte last_satate = 0;
  byte role = 0;
  byte invert_ = 0;
  byte start = 0;
  byte mode = 0;

  word timer[8];
};

void ds2408::setParamsServer()
{
  role = 0;
  invert_ = 0;
  start = 0;
  mode = 0;

  if (server.hasArg("role"))
  {
    role = StringToInt(server.arg("role"));
  }
  if (server.hasArg("invert_"))
  {
    invert_ = StringToInt(server.arg("invert_"));
  }
  if (server.hasArg("start"))
  {
    start = StringToInt(server.arg("start"));
  }
  if (server.hasArg("mode"))
  {
    start = StringToInt(server.arg("mode"));
  }
  for (uint8_t i = 0; i < server.args(); i++)
  {
    if (server.argName(i) == "role[]")
    {
      role = role + StringToInt(server.arg(i));
    }
    if (server.argName(i) == "invert_[]")
    {
      invert_ = invert_ + StringToInt(server.arg(i));
    }
    if (server.argName(i) == "start[]")
    {
      start = start + StringToInt(server.arg(i));
    }
    if (server.argName(i) == "mode[]")
    {
      mode = mode + StringToInt(server.arg(i));
    }
  }

  mqtt = server.arg("mqtt");
}

void ds2408::configParams(JsonVariant &c, byte is_local)
{

  byte val = 1;
  if (is_local)
  {
    byte val_ = (last_satate | last_out);

    JsonArray data = c.createNestedArray("role");
    JsonArray data2 = c.createNestedArray("invert_");
    JsonArray data3 = c.createNestedArray("start");
    JsonArray data4 = c.createNestedArray("mode");
    JsonArray data5 = c.createNestedArray("val");
    for (int j = 0; j < 8; j++)
    {
      if (val & role)
      {
        data.add(val);
      }
      if (val & invert_)
      {
        data2.add(val);
      }
      if (val & start)
      {
        data3.add(val);
      }
      if (val & mode)
      {
        data4.add(val);
      }
      if (val & val_)
      {
        data5.add(val);
      }
      val = val * 2;
    }
  }
  else
  {
    c["role"] = role;
    c["invert_"] = invert_;
    c["start"] = start;
    c["mode"] = mode;
  }

  c["mqtt"] = mqtt;

  if (is_local)
  {
    c["local_name"] = local_name;
  }
}

void ds2408::saveParams(File configFile)
{
  DynamicJsonDocument root_(2048);
  JsonVariant root = root_.createNestedObject("t");

  JsonArray data = root.createNestedArray("addr");
  getAddr(data);

  configParams(root, 0);

  serializeJson(root, configFile);
  configFile.println();

  if (role != 255)
  {
    subscribe_value(mqtt + "/#");
  }
}

void ds2408::loop()
{
  if (mode > 0)
  {
    byte val = 1;
    byte t = mode & (~role);
    for (int j = 0; j < 8; j++)
    {
      if (val & t)
      {
        if (timer[j] < pulse_perion)
        {
          timer[j]++;

          if (timer[j] == pulse_perion)
          {
            updateOutPin(j, "0");
          }
        }
      }
      val = val * 2;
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

  if (a0 == 0x29 || a0 == 0x85)
  {
    buf = buf & role;
  }

#ifdef UN_drebizg
  byte t_buf = buf;
  byte t_buf_n = buf;
  for (int j = 0; j < UN_drebizg - 1; j++)
  {
    t_buf = t_buf & last_satate_dreb[j];
    t_buf_n = t_buf_n | last_satate_dreb[j];
    last_satate_dreb[j] = last_satate_dreb[j + 1];
  }
  last_satate_dreb[UN_drebizg - 1] = buf;

  buf = t_buf ^ t_buf_n;
  t_buf = 255 ^ buf;
  buf = (last_satate & buf) | (t_buf & t_buf_n);
#endif

  if (last_satate != buf)
  {
    if (a0 == 0x12)
    {
      if (invert_ == 1)
      {
        buf = !buf;
      }
      if (buf)
      {
        pub_value(mqtt, "255"); //значение выкл
        ModelSetLocalStart(local_name, 255);
      }
      else
      {
        pub_value(mqtt, "0"); //значение вкл
        ModelSetLocalStart(local_name, 0);
      };
    };
    if (a0 == 0x29 || a0 == 0x85)
    {
      byte j = last_satate ^ buf;
      byte inv = buf ^ invert_;
      if (j)
      {
        byte q = 0;
        for (; q < 8; q++)
        {
          byte mask = 1 << q;
          if (mask & j)
          {
            byte val = mask & inv;
            if (val)
            {
              pub_value(mqtt + "/" + String(q), "255");
              ModelSetLocalStart(local_name + "." + String(q), 255);
            }
            else
            {
              pub_value(mqtt + "/" + String(q), "0");
              ModelSetLocalStart(local_name + "." + String(q), 0);
            }
          }
        }
      }
    }
    last_satate = buf;
  }
}

void ds2408::setPortVal(byte val)
{
  //to_debug(3,String(val));
  selectThis();
  if (a0 == 0x12)
  {
    ds_write(0xf5);
    ds_write(0x04);
    ds_write(0x00);
    ds_read();
  }
  if (a0 == 0x29 || a0 == 0x85)
  {
    ds_write(0x5A);
  }
  ds_write(~val);
  ds_write(val);
}

void ds2408::updateOutPin(byte j, String val_s, byte inv)
{
  byte val;
  val = StringToInt(val_s);

  if (a0 == 0x12 && role == 2)
  {
    if (val ^ invert_)
    {
      if (inv)
      {
        ModelSetLocalStart(local_name, 255);
      }
      setPortVal(0xFF); //значение выкл
    }
    else
    {
      if (inv)
      {
        ModelSetLocalStart(local_name, 0);
      }
      setPortVal(0x00); //значение вкл
      timer[0] = 0;
    }
    return;
  }

  byte v = 0;
  byte n = 1 << j;

  if ((~role) & n)
  {
    if (val)
    {
      last_out = (last_out | n); //зажечь
      ModelSetLocalStart(local_name + "." + String(j), 255);
      timer[j] = 0;
    }
    else
    {
      n = ~n;
      last_out = (last_out & n); //погасить
      ModelSetLocalStart(local_name + "." + String(j), 0);
    }
    val = last_out ^ invert_;
    val = val & (~role);

    val = val | (role ^ start);
    setPortVal(val);
  }
}

void ds2408::dataIn(String addr, String val, String addr08, byte j)
{
  if (a0 == 0x12 && 'l' + local_name != addr)
    return;
  if (a0 != 0x12 && 'l' + local_name != addr08)
    return;
  updateOutPin(j, val, 0);
}

void ds2408::val(JsonVariant &root /*,JsonDocument& base_*/)
{
  JsonObject data = root;

  /*JsonArray array = root;

	JsonObject base=base_;*/

  if (a0 == 0x12)
  { //для однопортового ds2406
    //JsonObject data = array.createNestedObject();

    //data["title"]=base["type"].as<String>()+" ("+base["code"].as<String>()+")";
    //data["url"]=base["href"];
    data["code"] = local_name;

    if (role)
    {
      data["type"] = "in.didgi";
    }
    else
    {
      data["type"] = "out.didgi";
    }
    data["val"] = last_satate;
    data["mqtt"] = mqtt;
    return;
  }

  JsonArray array = data.createNestedArray("data");
  byte val = 1;
  int j = 0;

  if (a0 == 0x85)
  {
    j = 1;
  }
  byte val_ = (last_satate | last_out);
  for (; j < 8;)
  {
    JsonObject data = array.createNestedObject();
    //data["title"]=base["type"].as<String>()+" ("+base["code_sm"].as<String>()+")"+" ["+String(j)+"]";
    //data["url"]=base["href"];
    data["code"] = local_name + "." + String(j);
    if (val & role)
    {
      data["type"] = "in.didgi";
    }
    else
    {
      data["type"] = "out.didgi";
    }
    if (val & (val_))
    {
      data["val"] = 255;
    }
    else
    {
      data["val"] = 0;
    }
    data["mqtt"] = mqtt + "/" + String(j);

    val = val * 2;
    if (a0 == 0x85)
    { //для 2-х портов
      j = j + 3;
      if (j > 4)
        return;
    }
    else
    {
      j++;
    }
  } /**/
}