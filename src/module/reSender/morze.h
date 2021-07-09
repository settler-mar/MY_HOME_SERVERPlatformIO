class RSMorzeModel : public ReSenderMod
{
public:
  RSMorzeModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "morze";
  }
  void loop();
  void _dataIn(String val_s);
  void _setParams(String param);
  String _getParams();

  bool _isIntParam(String name);
  bool _isArrParam(String name);

private:
  byte getTactCount(bool goNext = true);
  byte codes_cnt = 0;
  byte tact = 10;
  byte pause = 5;
  String case_in[10];
  String codes[10];
  int codes_count[10];
  int codes_pause[10];

  byte active_status = 0; // 0 - off; 1 - symbol; 2 - pause; 2 - pause before
  byte active_code = 0;
  byte active_symbol = 0;
  byte active_cnt = 0;
  byte active_tact = 0;
};

bool RSMorzeModel::_isArrParam(String name)
{
  if (name == "codes")
    return true;
  if (name == "codes_in")
    return true;
  if (name == "codes_count")
    return true;
  if (name == "codes_pause")
    return true;
  return false;
}

bool RSMorzeModel::_isIntParam(String name)
{
  if (name == "tact")
    return true;
  if (name == "pause")
    return true;
  if (name == "codes_count")
    return true;
  if (name == "codes_pause")
    return true;
  return false;
}

void RSMorzeModel::_setParams(String param)
{
  DynamicJsonDocument r(2048);
  deserializeJson(r, param);
  loadInt(tact, "tact", r);
  loadInt(pause, "pause", r);
  if (pause < 3)
    pause = 3;
  if (tact < 3)
    tact = 3;

  codes_cnt = 0;
  if (r.containsKey("codes") && r.containsKey("codes_in") && r.containsKey("codes_count") && r.containsKey("codes_pause"))
  {
    codes_cnt = min(r["codes"].size(), min(r["codes_in"].size(), min(r["codes_count"].size(), r["codes_pause"].size())));
    for (byte i = 0; i < codes_cnt; i++)
    {
      case_in[i] = r["codes_in"][i].as<String>();
      codes[i] = r["codes"][i].as<String>();
      codes_count[i] = r["codes_count"][i].as<int>();
      codes_pause[i] = r["codes_pause"][i].as<int>();
      if (pause * 3 < codes_pause[i])
        codes_pause[i] = pause * 3;
    }
  }
}

String RSMorzeModel::_getParams()
{
  DynamicJsonDocument r(2048);
  varToDict(tact, "tact", r);
  varToDict(val, "pause", r);

  r.createNestedArray("codes");
  r.createNestedArray("codes_in");
  r.createNestedArray("codes_count");
  r.createNestedArray("codes_pause");

  for (byte i = 0; i < codes_cnt; i++)
  {
    r["codes"].add(codes[i]);
    r["codes_in"].add(case_in[i]);
    r["codes_count"].add(codes_count[i]);
    r["codes_pause"].add(codes_pause[i]);
  }

  String out;
  serializeJson(r, out);
  return out;
}

byte RSMorzeModel::getTactCount(bool goNext)
{
  Serial.println("getTactCount");
  if (goNext)
  {
    if (active_status == 1) //symbol
    {
      if (active_symbol <= codes[active_code].length() - 1)
        active_status = 2;
      else
      {
        active_status = 3;
        if (codes_count[active_code] > 0)
        {
          active_cnt++;
          if (codes_count[active_code] <= active_cnt)
            active_status = 0;
        }
      }
    }
    else
    {
      active_status = 1;
      active_symbol++;
    }
  }

  if (active_status == 1)
  { //symbol
    if (active_symbol >= codes[active_code].length())
      active_symbol = 0;

    int v = codes[active_code].charAt(active_symbol) - 48;
    if (v > 48)
      v -= 39;
    v = v * tact;
    if (v == 0)
      return getTactCount();

    pub_value(addr_out, "255");
    return v;
  }
  elif (active_status == 2)
  { // pause
    pub_value(addr_out, "0");
    return pause;
  }
  elif (active_status == 3)
  { // pause before
    pub_value(addr_out, "0");
    return codes_pause[active_code];
  }
}

void RSMorzeModel::_dataIn(String val_s)
{
  for (byte i = 0; i < codes_cnt; i++)
  {
    if (val_s == case_in[i] and codes[i].length() > 0)
    {
      Serial.print("code: ");
      Serial.println(codes[i]);
      active_status = 1; // 1 - symbol
      active_code = i;
      active_symbol = 0;
      active_cnt = 0;
      active_tact = getTactCount(false);
      return;
    }
  }
}

void RSMorzeModel::loop()
{
  if (active_status == 0)
    return;
  active_tact--;
  if (active_tact == 0)
  {
    active_tact = getTactCount();
  }
}