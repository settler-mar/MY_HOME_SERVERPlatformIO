class RSDiferent : public ReSenderMod
{
public:
  RSDiferent(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "diferent";
  }
  bool _isIntParam(String name);
  void _dataIn(String val_s);
  void _dataInAll(String addr, String val_s);
  void _loadParams(const String &, JsonDocument &r) override;
  String _getParams();

  void getVal(JsonDocument &root);

private:
  bool portsReady(JsonVariantConst r) const override {
    return copied(r["input2"], input2) && copied(r["out_left"], out_left) && copied(r["out_right"], out_right);
  }
  String input2 = "";
  float val = 0;
  float val2 = 0;
  float val_left = 0;
  float val_right = 0;
  byte mode = 0;
  byte mode_v1 = 0;
  byte mode_v2 = 0;
  String out_left = "";
  String out_right = "";

  String result = "";
};

bool RSDiferent::_isIntParam(String name)
{
  if (name == "mode")
    return true;
  if (name == "mode_v1")
    return true;
  if (name == "mode_v2")
    return true;
  return false;
}

void RSDiferent::_loadParams(const String &, JsonDocument &r)
{

  loadInt(mode, "mode", r);
  loadInt(mode_v1, "mode_v1", r);
  loadInt(mode_v2, "mode_v2", r);
  loadStr(input2, "input2", r);
  loadStr(out_left, "out_left", r);
  loadStr(out_right, "out_right", r);
}

String RSDiferent::_getParams()
{
  DynamicJsonDocument params(2048);

  varToDict(mode, "mode", params);
  varToDict(mode_v1, "mode_v1", params);
  varToDict(mode_v2, "mode_v2", params);
  varToDict(input2, "input2", params);
  varToDict(out_left, "out_left", params);
  varToDict(out_right, "out_right", params);

  String out;
  serializeJson(params, out);
  return out;
}

void RSDiferent::_dataInAll(String addr, String val_s)
{
  if (addr == input2)
  {
    val2 = StringToFloat(val_s);
  }
}

void RSDiferent::_dataIn(String val_s)
{
  val = StringToFloat(val_s);

  if (mode_v1 == 0)
    val_left = val;
  if (mode_v1 == 1)
    val_left = val2;
  if (mode_v1 == 2)
    val_left = val - val2;
  if (mode_v1 == 3)
    val_left = val2 - val;
  if (mode_v1 == 4)
    val_left = val + val2;
  if (mode_v2 == 0)
    val_right = val;
  if (mode_v2 == 1)
    val_right = val2;
  if (mode_v2 == 2)
    val_right = val - val2;
  if (mode_v2 == 3)
    val_right = val2 - val;
  if (mode_v2 == 4)
    val_right = val + val2;

  if (mode == 1 and val_right == 0)
    result = "-";
  if (mode == 0)
    result = String(val_left - val_right);
  if (mode == 1)
    result = String(val_left / val_right);

  send(addr_out, result);
  send(out_left, String(val_left));
  send(out_right, String(val_right));
  ModelSetLocalStart(url + ".val", result);
  ModelSetLocalStart(url + ".left", val_left);
  ModelSetLocalStart(url + ".right", val_right);
}

void RSDiferent::getVal(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name + " " + String(index);
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = result;
    data["code"] = url + ".val";
    data["mqtt"] = addr_out;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = val_left;
    data["code"] = url + ".left";
    data["mqtt"] = out_left;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = val_right;
    data["code"] = url + ".right";
    data["mqtt"] = out_right;
  }
}