class RSMinMaxModel : public ReSenderMod {
public:
  RSMinMaxModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode) {
    name = "min_max";
  }
  void _dataIn(String val_s);
  void _setParams(String param);
  String _getParams();

private:
  byte mode = 0;
  String pr_val = "";

  float in_min, out_min, in_max, out_max;
};

void RSMinMaxModel::_setParams(String param) {
  DynamicJsonDocument r(2048);
  deserializeJson(r, param);
  mode = 0;
  if (r.containsKey("in_min") && r.containsKey("in_max") && (r["in_min"].as<String>() != "") && (r["in_max"].as<String>() != "")) {
    mode += 1;
    in_min = StringToWord(r["in_min"]);
    in_max = StringToWord(r["in_max"]);
  }if (r.containsKey("out_min") && r.containsKey("out_max") && (r["out_min"].as<String>() != "") && (r["out_max"].as<String>() != "")) {
    mode += 2;
    out_min = StringToWord(r["out_min"]);
    out_max = StringToWord(r["out_max"]);
  }
}

String RSMinMaxModel::_getParams() {
  DynamicJsonDocument r(2048);
  if (mode & 1) {
    varToDict(String(in_min), "in_min", r);
    varToDict(String(in_max), "in_max", r);
  }if (mode & 2) {
    varToDict(String(out_min), "out_min", r);
    varToDict(String(out_max), "out_max", r);
  }

  String out;
  serializeJson(r, out);
  return out;
}

void RSMinMaxModel::_dataIn(String val_s) {
  if (pr_val == val_s) return;
  pr_val = val_s;
  double v = StringToWord(val_s);
  if (mode & 1) {
    if (v > in_max)
      v = in_max;
    if (v < in_min)
      v = in_min;
  }if (mode == 3) {
    v = out_min + (out_max - out_min) * (v - in_min) / (in_max - in_min);
  }if (mode & 2) {
    if (v > out_max)
      v = out_max;
    if (v < out_min)
      v = out_min;
  }send(addr_out, String(v));
}
