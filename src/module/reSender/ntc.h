class RSNTCModel : public ReSenderMod
{
public:
  RSNTCModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "NTC";
  }
  void _dataIn(String val_s);
  bool _isFloatParam(String name);
  bool _isIntParam(String name);
  void _setParams(String param);
  String _getParams();
  void getVal(JsonDocument &root);

private:
  byte connect = 0;
  float calc_r = 0;
  float calc_t = 0;

#ifdef ANALOG_TO_TEMPERATURE_A
  float a = ANALOG_TO_TEMPERATURE_A;
#else
  float a = 2.108508173;
#endif
#ifdef ANALOG_TO_TEMPERATURE_B
  float b = ANALOG_TO_TEMPERATURE_B;
#else
  float b = 0.7979204727;
#endif
#ifdef ANALOG_TO_TEMPERATURE_C
  float c = ANALOG_TO_TEMPERATURE_C;
#else
  float c = 6.535076315;
#endif
#ifdef ANALOG_TO_TEMPERATURE_R_balast
  float r_bals = ANALOG_TO_TEMPERATURE_R_balast;
#else
  float r_bals = 4700;
#endif
  float vcc = VCC;
};

bool RSNTCModel::_isFloatParam(String name)
{
  if (name == "vcc")
    return true;
  if (name == "val_a")
    return true;
  if (name == "val_b")
    return true;
  if (name == "val_c")
    return true;
  if (name == "r_bals")
    return true;

  return false;
}

bool RSNTCModel::_isIntParam(String name)
{
  if (name == "connect")
    return true;
  if (name == "preset")
    return true;

  return false;
}

void RSNTCModel::_dataIn(String val_s)
{
  float val_u = StringToFloat(val_s);
  if (connect == 1)
  {
    val_u = vcc - val_u;
  }
  calc_r = r_bals * (vcc / val_u - 1);
  ModelSetLocalStart(url + ".r", calc_r);

  float logR2 = log(calc_r);
  calc_t = (1.0 / (a * 0.001 + b * 0.0001 * logR2 + c * 0.0000001 * logR2 * logR2 * logR2)); // Steinhart and Hart Equation. T  = 1 / {A + B[ln(R)] + C[ln(R)]^3}
  calc_t = calc_t - 273.15;
  send(addr_out, String(calc_t));
  ModelSetLocalStart(url, calc_t);
}

void RSNTCModel::_setParams(String param)
{
  DynamicJsonDocument r(2048);
  deserializeJson(r, param);
  loadFloat(vcc, "vcc", r);
  byte preset = 0;
  loadInt(preset, "preset", r);
  if (preset == 1) // 50k
  {
    a = -1.97;
    b = 6.36;
    c = -12.3;
  }
  elif (preset == 2) // 10k
  {
    a = 2.108508173;
    b = 0.7979204727;
    c = 6.535076315;
  }
  else
  {
    loadFloat(a, "val_a", r);
    loadFloat(b, "val_b", r);
    loadFloat(c, "val_c", r);
  }
  loadFloat(r_bals, "r_bals", r);
  loadInt(connect, "connect", r);
}

String RSNTCModel::_getParams()
{
  DynamicJsonDocument r(2048);
  varToDict(vcc, "vcc", r);
  varToDict(a, "val_a", r);
  varToDict(b, "val_b", r);
  varToDict(c, "val_c", r);
  varToDict(r_bals, "r_bals", r);
  varToDict(connect, "connect", r);
  String out;
  serializeJson(r, out);
  return out;
}

void RSNTCModel::getVal(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name + " " + String(index);
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data2 = array2.createNestedObject();
    data2["type"] = "in.analog";
    data2["title"] = "R";
    data2["val"] = calc_r;
    data2["unit"] = "Ohm";
    data2["code"] = url + ".u";
  }
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["title"] = "temperature";
    data["val"] = calc_t;
    data["code"] = url;
    data["mqtt"] = addr_out;
  }
}
