class RSInterruptsModel : public ReSenderMod
{
public:
  RSInterruptsModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "interrupts";
    for (byte i = 0; i < maxLineCount; i++)
    {
      values_in[i] = "";
      values_out[i] = "";
      values_method[i] = 0;
      values_method_fix_value[i] = 0;
      values_mode[i] = 0;
      data_in[i] = 0;
      data_in_prev[i] = 0;
      data_in_has_update[i] = false;
      last_ch_out[i] = "";
    }
  }
  void _dataIn(String val_s);
  void _dataInAll(String addr, String val_s);
  bool _isIntParam(String name);
  bool _isArrParam(String name);
  void _loadParams(const String &, JsonDocument &r) override;
  String _getParams();
  void resetPending() { status = 0; for (byte i = 0; i < chenal_count; i++) data_in_has_update[i] = false; }
  void loop();
  void getVal(JsonDocument &root);

private:
  bool portsReady(JsonVariantConst r) const override {
    size_t channel = 0;
    const size_t count = min(r["values"].size(), r["values_out"].size());
    for (size_t i = 0; i < count; i++) {
      if (r["values_out"][i] == "")
        continue;
      if (channel >= chenal_count || !copied(r["values"][i], values_in[channel]) ||
          !copied(r["values_out"][i], values_out[channel]))
        return false;
      channel++;
    }
    return channel == chenal_count && copied(r["mehod_fix_value"], mehod_fix_value);
  }
  void change_status(byte new_status);
  int interval = 100;
  byte interval_type = 0;
  int interval_cnt = 0;
  byte mehod = 0;
  String mehod_fix_value = "255";
  byte mode = 0;
  String last_out = "";
  String values_in[maxLineCount];
  String values_out[maxLineCount];
  byte values_mode[maxLineCount];
  byte values_method[maxLineCount];
  byte values_method_fix_value[maxLineCount];
  String last_ch_out[maxLineCount];
  byte chenal_count = 0;

  float data_in[maxLineCount];
  float data_in_prev[maxLineCount];
  bool data_in_has_update[maxLineCount];

  float val = 0;
  float val_prev = 0;

  unsigned long prev_time = 0;

  byte status = 0; // 1 - change, 0 - no change
};

void RSInterruptsModel::_loadParams(const String &, JsonDocument &r)
{
  loadInt(interval, "interval", r);
  loadInt(interval_type, "interval_type", r);
  loadInt(mehod, "mehod", r);
  loadStr(mehod_fix_value, "mehod_fix_value", r);
  loadInt(mode, "mode", r);

  chenal_count = 0;
  if (r.containsKey("values") && r.containsKey("values_out"))
  {
    byte in_cnt = min(r["values"].size(), r["values_out"].size());
    for (byte i = 0; i < in_cnt; i++)
    {
      if (r["values_out"][i].as<String>() == "")
        continue;
      values_in[chenal_count] = r["values"][i].as<String>();
      values_out[chenal_count] = r["values_out"][i].as<String>();
      values_method[chenal_count] = r["values_method"][i].as<byte>();
      values_method_fix_value[chenal_count] = r["values_method_fix_value"][i].as<byte>();
      values_mode[chenal_count] = r["values_mode"][i].as<byte>();
      chenal_count++;
    }
  }
}

String RSInterruptsModel::_getParams()
{
  DynamicJsonDocument r(2048);
  varToDict(interval, "interval", r);
  varToDict(interval_type, "interval_type", r);
  varToDict(mehod, "mehod", r);
  varToDict(mehod_fix_value, "mehod_fix_value", r);
  varToDict(mode, "mode", r);

  r.createNestedArray("values");
  r.createNestedArray("values_out");
  r.createNestedArray("values_method");
  r.createNestedArray("values_method_fix_value");
  r.createNestedArray("values_mode");
  for (byte i = 0; i < chenal_count; i++)
  {
    r["values"].add(values_in[i]);
    r["values_out"].add(values_out[i]);
    r["values_method"].add(values_method[i]);
    r["values_method_fix_value"].add(values_method_fix_value[i]);
    r["values_mode"].add(values_mode[i]);
  }
  if (chenal_count < maxLineCount)
  {
    r["values"].add("");
    r["values_out"].add("");
    r["values_method"].add(0);
    r["values_method_fix_value"].add(0);
    r["values_mode"].add(0);
  }

  String out;
  serializeJson(r, out);
  return out;
}

void RSInterruptsModel::_dataIn(String val_s)
{
  // Serial.print("status: ");
  // Serial.println(status);
  // Serial.print("RSInterruptsModel::_dataIn: ");
  float value = StringToFloat(val_s);
  if (value == val)
  { // no change
    // Serial.println("no change");
    if (status == 0)
      return;
    if (interval_type == 0)
      return;
    interval_cnt++;
    if (interval_type == 1 && interval_cnt >= interval)
      change_status(0);
  }
  val = value;
  // Serial.println("change");
  prev_time = millis();
  interval_cnt = 0;
  if (status == 0)
    change_status(1);
}

void RSInterruptsModel::_dataInAll(String addr, String val_s)
{
  for (byte i = 0; i < chenal_count; i++)
  {
    if (values_in[i] == addr)
    {
      data_in[i] = StringToFloat(val_s);
      data_in_has_update[i] = true;
    }
  }
}

void RSInterruptsModel::loop()
{
  if (status == 0 or interval_type == 1)
    return;
  if (millis() - prev_time > interval * 1000)
    change_status(0);
}

bool RSInterruptsModel::_isIntParam(String name)
{
  if (name == "method")
    return true;
  if (name == "values_method")
    return true;
  return false;
}

bool RSInterruptsModel::_isArrParam(String name)
{
  if (name == "values")
    return true;
  if (name == "values_method")
    return true;
  if (name == "values_out")
    return true;
  if (name == "values_method_fix_value")
    return true;
  if (name == "values_mode")
    return true;
  return false;
}

void RSInterruptsModel::change_status(byte new_status)
{
  // Serial.print("change_status: ");
  // Serial.println(new_status);

  if (new_status == status)
    return;
  status = new_status;
  ModelSetLocalStart(url + ".st", status ? 255 : 0);

  if (status == mode or mode == 2)
  {
    if (mehod == 3)
    {
      last_out = mehod_fix_value;
    }
    elif (mehod == 1)
    {
      if (status == 1)
        last_out = String(val_prev);
      else
        last_out = String(val);
    }
    elif (mehod == 2)
    {
      if (status == 1)
        last_out = "0";
      else
        last_out = String(val - val_prev);
    }
    if (mehod){
      send(addr_out, last_out);
      ModelSetLocalStart(url + ".val", last_out);
    }
    // Serial.print("send: ");
    // Serial.println(last_out);
  }

  if (status == 0)
    val_prev = val;

  for (byte i = 0; i < chenal_count; i++)
  {
    if (status == values_mode[i] or values_mode[i] == 2)
    {
      if (values_method[i] == 3)
      {
        last_ch_out[i] = values_method_fix_value[i];
      }
      elif (values_method[i] == 1)
      {
        if (status == 1)
          last_ch_out[i] = String(data_in_prev[i]);
        else
          last_ch_out[i] = String(data_in[i]);
      }
      elif (values_method[i] == 2)
      {
        last_ch_out[i] = String(data_in[i] - data_in_prev[i]);
      }
      send(values_out[i], last_ch_out[i]);
      ModelSetLocalStart(url + ".ch_" + String(i), last_ch_out[i]);
    }
    if (status == 0)
      data_in_prev[i] = data_in[i];
  }
}

void RSInterruptsModel::getVal(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name + " " + String(index);
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.didgi";
    data["val"] = status ? 255 : 0;
    data["code"] = url + ".st";
    // data["mqtt"] = addr_out;
  }
  if (mehod)
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = last_out;
    data["code"] = url + ".val";
    data["mqtt"] = addr_out;
  }

  for (byte i = 0; i < chenal_count; i++)
  {
    if (values_method[i])
    {
      JsonObject data = array2.createNestedObject();
      data["type"] = "in.analog";
      data["val"] = last_ch_out[i];
      data["code"] = url + ".ch_" + String(i);
      data["mqtt"] = values_out[i];
    }
  }
}