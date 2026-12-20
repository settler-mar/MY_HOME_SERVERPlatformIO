class RSMinMaxModel : public ReSenderMod
{
public:
  RSMinMaxModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "min_max";
  }
  void _dataIn(String val_s);
  void _setParams(String param);
  String _getParams();
  void getVal(JsonDocument &root);

private:
  byte mode = 0;
  String pr_val = "";
  float v_out = 0;

  float in_min, out_min, in_max, out_max;
};

void RSMinMaxModel::_setParams(String param)
{
  DynamicJsonDocument r(2048);
  deserializeJson(r, param);
  mode = 0;
  if (r.containsKey("in_min") && r.containsKey("in_max") && (r["in_min"].as<String>() != "") && (r["in_max"].as<String>() != ""))
  {
    mode += 1;
    in_min = StringToFloat(r["in_min"].as<String>());
    in_max = StringToFloat(r["in_max"].as<String>());
  }
  if (r.containsKey("out_min") && r.containsKey("out_max") && (r["out_min"].as<String>() != "") && (r["out_max"].as<String>() != ""))
  {
    mode += 2;
    out_min = StringToFloat(r["out_min"].as<String>());
    out_max = StringToFloat(r["out_max"].as<String>());
  }
}

String RSMinMaxModel::_getParams()
{
  DynamicJsonDocument r(2048);
  if (mode & 1)
  {
    varToDict(String(in_min, 6), "in_min", r);
    varToDict(String(in_max, 6), "in_max", r);
  }
  if (mode & 2)
  {
    varToDict(String(out_min, 6), "out_min", r);
    varToDict(String(out_max, 6), "out_max", r);
  }

  String out;
  serializeJson(r, out);
  return out;
}

void RSMinMaxModel::_dataIn(String val_s)
{
  if (pr_val == val_s)
    return;
  pr_val = val_s;
  v_out = StringToFloat(val_s);
  if (mode & 1)
  {
    if (v_out > in_max)
      v_out = in_max;
    if (v_out < in_min)
      v_out = in_min;
  }
  if (mode == 3)
  {
    v_out = out_min + (out_max - out_min) * (v_out - in_min) / (in_max - in_min);
  }
  if (mode & 2)
  {
    if (v_out > out_max)
      v_out = out_max;
    if (v_out < out_min)
      v_out = out_min;
  }
  send(addr_out, String(v_out));
  ModelSetLocalStart(url, String(v_out));
}

void RSMinMaxModel::getVal(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name + " " + String(index);
  data["href"] = "/#" + url;
  data["type"] = "in.analog";
  data["val"] = v_out;
  data["code"] = url;
  data["mqtt"] = addr_out;
}
