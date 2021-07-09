class RSFadeModel : public ReSenderMod
{
public:
  RSFadeModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode) {
    name = "fade";
  }
  void _dataIn(String val_s);
  void _setParams(String param);
  String _getParams();

  bool _isIntParam(String name);
  bool _isFloatParam(String name);

  void loop();

private:
  byte mode = 0;
  long param = 0;
  bool active = false;

  long values_byte;  //для храннения прошллого знаения
  long values_t;     //для храннения промежуточного знаения
  long values_param; //для храннения параметров длярасчетов знаения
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

void RSFadeModel::_setParams(String param)
{
  DynamicJsonDocument r(2048);
  deserializeJson(r, param);
  varToDict(mode, "mode", r);
  varToDict(param, "param", r);
}

String RSFadeModel::_getParams()
{
  DynamicJsonDocument r(2048);
  loadInt(mode, "mode", r);
  loadFloat(param, "param", r);

  String out;
  serializeJson(r, out);
  return out;
}

void RSFadeModel::_dataIn(String val_s)
{
  values_byte = StringToWord(val_s);
  if (mode == 0)
  { // fade time
    values_param = (values_byte - values_t) / (param * T_PERIOD);
  }
  if (mode == 1)
  { // fade step
    if (values_byte < values_t)
    {
      values_param = -param;
    }
    else
    {
      values_param = param;
    }
  }
  active = true;
}

void RSFadeModel::loop()
{
  if (!active)
    return;

  if (values_t != values_byte)
  {
    values_t += values_param;

    if (values_param > 0)
      if (values_t > values_byte)
      {
        values_t = values_byte;
        active = false;
      }
    elif (values_t < values_byte)
    {
      values_t = values_byte;
      active = false;
    }

    pub_value_t(addr_out, String(values_t));
  }
}