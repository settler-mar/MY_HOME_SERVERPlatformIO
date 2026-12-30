class RSDiferent : public ReSenderMod
{
public:
  RSDiferent(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "diferent";
  }
  bool _isIntParam(String name);
  void _dataIn(String val_s);
  void _dataInAll(const String &addr, const String &val_s) override;
  void _loadParams(const String &, JsonDocument &r) override;
  String _getParams();

  void getVal(JsonDocument &root);

private:
  bool extraOutput(const char *input, const char *suffix, JsonVariantConst params, const byte *) const override {
    if (suffix && (!strcmp(suffix, ".val") || !strcmp(suffix, ".left") || !strcmp(suffix, ".right"))) return true;
    return (params.containsKey("out_left") ? params["out_left"] == input : out_left.matches(input)) ||
           (params.containsKey("out_right") ? params["out_right"] == input : out_right.matches(input));
  }
#ifdef LOCAL_ADDRESS_ID
  bool validRoutes(JsonVariantConst params) const override {
    return ReSenderMod::validRoutes(params) &&
           validRoute(params.isNull() ? out_left.text() : params["out_left"].as<String>(), ".left") &&
           validRoute(params.isNull() ? out_right.text() : params["out_right"].as<String>(), ".right");
  }
#endif
  bool portsReady(JsonVariantConst r) const override {
    return input2.copied(r["input2"]) && out_left.copied(r["out_left"]) && out_right.copied(r["out_right"]);
  }
  SignalAddress input2;
  float val = 0;
  float val2 = 0;
  float val_left = 0;
  float val_right = 0;
  byte mode = 0;
  byte mode_v1 = 0;
  byte mode_v2 = 0;
  SignalAddress out_left;
  SignalAddress out_right;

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
  input2.load(r, "input2");
  out_left.load(r, "out_left");
  out_right.load(r, "out_right");
}

String RSDiferent::_getParams()
{
  DynamicJsonDocument params(2048);

  varToDict(mode, "mode", params);
  varToDict(mode_v1, "mode_v1", params);
  varToDict(mode_v2, "mode_v2", params);
  varToDict(input2.text(), "input2", params);
  varToDict(out_left.text(), "out_left", params);
  varToDict(out_right.text(), "out_right", params);

  String out;
  serializeJson(params, out);
  return out;
}

void RSDiferent::_dataInAll(const String &addr, const String &val_s)
{
  if (input2.matches(addr))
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
  else if (mode == 1 && val_right != 0)
    result = String(val_left / val_right);

  sendOutput(addr_out, result, url + ".val");
  sendOutput(out_left, String(val_left), url + ".left");
  sendOutput(out_right, String(val_right), url + ".right");
}

void RSDiferent::getVal(JsonDocument &root)
{
  JsonObject data = valueGroup(root);
  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = result;
    valueRoute(data, url + ".val", addr_out);
  }
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = val_left;
    valueRoute(data, url + ".left", out_left);
  }
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = val_right;
    valueRoute(data, url + ".right", out_right);
  }
}
