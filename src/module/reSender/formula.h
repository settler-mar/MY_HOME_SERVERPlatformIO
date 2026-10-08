class RSFormulaModel : public ReSenderMod {
public:
  RSFormulaModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode) {
    name = "formula";
  }
  void _dataIn(String val_s);
  void _setParams(String param);
  String _getParams();

  bool _isIntParam(String name);
  bool _isFloatParam(String name);

private:
  byte mode = 0;
  float a = 0;
  float b = 0;
  float c = 0;
  float d = 0;
};

bool RSFormulaModel::_isIntParam(String name) {
  if (name == "mode")
    return true;
  return false;
}

bool RSFormulaModel::_isFloatParam(String name) {
  if (name == "a")
    return true;
  if (name == "b")
    return true;
  if (name == "c")
    return true;
  if (name == "d")
    return true;
  return false;
}

void RSFormulaModel::_setParams(String param) {
  DynamicJsonDocument r(2048);
  deserializeJson(r, param);
  loadInt(mode, "mode", r);
  loadFloat(a, "var_a", r);
  loadFloat(b, "var_b", r);
  loadFloat(c, "var_c", r);
  loadFloat(d, "var_d", r);
}

String RSFormulaModel::_getParams() {
  DynamicJsonDocument r(2048);
  varToDict(mode, "mode", r);
  varToDict(a, "var_a", r);
  varToDict(b, "var_b", r);
  varToDict(c, "var_c", r);
  varToDict(d, "var_d", r);

  String out;
  serializeJson(r, out);
  return out;
}

void RSFormulaModel::_dataIn(String val_s) {
  double x = StringToFloat(val_s);
  if (mode == 0)
    x = a * x * x * x + b * x * x + c * x + d;
  elif(mode == 1)
    x = a / (b * x + c) + d;

  send(addr_out, String(x));
}
