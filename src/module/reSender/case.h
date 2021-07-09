class RSCaseModel : public ReSenderMod
{
public:
  RSCaseModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode) {
    name = "case";
  }
  void _dataIn(String val_s);
  void _setParams(String param);
  String _getParams();

  bool _isIntParam(String name);
  bool _isArrParam(String name);
  bool _isFloatParam(String name);

private:
  byte type = 0;
  byte case_cnt = 0;
  String case_out[20];
  float case_[20];
  String val = "";
};

bool RSCaseModel::_isArrParam(String name)
{
  if (name == "case")
    return true;
  if (name == "case_out")
    return true;
  return false;
}

bool RSCaseModel::_isFloatParam(String name)
{
  if (name == "case")
    return true;

  return false;
}

bool RSCaseModel::_isIntParam(String name)
{
  if (name == "mode")
    return true;
  return false;
}

void RSCaseModel::_setParams(String param)
{
  DynamicJsonDocument r(2048);
  deserializeJson(r, param);
  loadInt(type, "mode", r);
  loadStr(val, "def", r);

  case_cnt = 0;
  if (r.containsKey("case_out") && r.containsKey("case"))
  {
    case_cnt = min(r["case_out"].size(), r["case"].size());
    DynamicJsonDocument j_(2048);
    JsonArray json = j_.createNestedArray("json");

    for (byte i = 0; i < case_cnt; i++)
    {
      JsonObject p = json.createNestedObject();
      p["case_out"] = r["case_out"][i].as<String>();
      p["case"] = r["case"][i].as<float>();
    }
    jsonSort(json, case_cnt, "case");
    for (byte i = 0; i < case_cnt; i++)
    {
      case_out[i] = json[i]["case_out"].as<String>();
      case_[i] = json[i]["case"].as<double>();
    }
  }
}

String RSCaseModel::_getParams()
{
  DynamicJsonDocument r(2048);
  varToDict(type, "mode", r);
  varToDict(val, "def", r);

  r.createNestedArray("case");
  r.createNestedArray("case_out");

  for (byte i = 0; i < case_cnt; i++)
  {
    r["case"].add(case_[i]);
    r["case_out"].add(case_out[i]);
  }

  String out;
  serializeJson(r, out);
  return out;
}

void RSCaseModel::_dataIn(String val_s)
{
  float v = StringToFloat(val_s);

  //case else ignore
  //case else default
  if (type == 0 || type == 1)
    for (byte i = 0; i < case_cnt; i++)
      if (case_[i] == v)
        return send(addr_out, case_out[i]);
  elif (type == 2) //case min
      for (byte i = case_cnt - 1; i >= 0; i--) if (case_[i] < v) return send(addr_out, case_out[i]);
  elif (type == 3) //case max
      for (byte i = 0; i < case_cnt; i++) if (case_[i] > v) return send(addr_out, case_out[i]);
  else return;

  if (type == 0)
    return;
  send(addr_out, val);
}
