class RSFadeModel : public ReSenderMod
{
public:
  RSFadeModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "fade";
  }
  void _dataIn(String val_s);
  void _loadParams(const String &, JsonDocument &r) override;
  String _getParams();

  bool _isIntParam(String name);
  bool _isFloatParam(String name);

  void resetPending() { active = false; }
  void loop();
  void getVal(JsonDocument &root);

private:
  byte mode = 0;
  float delta = 0;
  bool active = false;

  long values_z = 0;     // для храннения заданного знаения
  long values_t = 0;     // для храннения промежуточного знаения
  long values_param = 0; // для храннения параметров длярасчетов знаения
};

bool RSFadeModel::_isIntParam(String name)
{
  if (name == "mode")
    return true;
  return false;
}

bool RSFadeModel::_isFloatParam(String name)
{
  if (name == "param")
    return true;
  return false;
}

void RSFadeModel::_loadParams(const String &, JsonDocument &r)
{
  loadInt(mode, "mode", r);
  loadFloat(delta, "param", r);
}

String RSFadeModel::_getParams()
{
  DynamicJsonDocument r(2048);
  varToDict(mode, "mode", r);
  varToDict(delta, "param", r);

  String out;
  serializeJson(r, out);
  return out;
}

void RSFadeModel::_dataIn(String val_s)
{
  if (delta == 0)
    return;
  long values_z_new = StringToWord(val_s);
  if (values_z == values_z_new)
    return;
  values_z = values_z_new;
  if (mode == 0)
  { // fade time
    values_param = (values_z - values_t) / (delta * T_PERIOD);
  }
  if (mode == 1)
  { // fade step
    if (values_z < values_t)
    {
      values_param = -delta;
    }
    else
    {
      values_param = delta;
    }
  }
  active = true;
}

void RSFadeModel::loop()
{
  if (!active)
    return;

  if (values_t != values_z)
  {
    values_t += values_param;

    if (values_param > 0)
    {
      if (values_t > values_z)
      {
        values_t = values_z;
        active = false;
      }
    }
    else
    {
      if (values_t < values_z)
      {
        values_t = values_z;
        active = false;
      }
    }

    const String target = addr_out.text();
    const String value = String(values_t);
    if (SignalAddress::localCode(target, url))
      sendOutput(addr_out, value);
    else
    {
      pub_value_t(target, value);
      ModelSetLocalStart(url, value);
    }
  }
}

void RSFadeModel::getVal(JsonDocument &root)
{
  JsonObject data = valueGroup(root);
  data["type"] = "in.analog";
  data["val"] = values_t;
  valueRoute(data, url, addr_out);
}