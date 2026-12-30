class RSTDSModel : public ReSenderMod
{
public:
  RSTDSModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "TDS";
  }
  void _dataIn(String val_s);
  void getVal(JsonDocument &root);
  void getPars(JsonDocument &root);
  void _loadParams(const String &, JsonDocument &r) override;
  String _getParams();
  void _dataInAll(const String &addr, const String &val_s) override;

private:
  bool portsReady(JsonVariantConst r) const override {
    return temp_addr.copied(r["temp_addr"]);
  }
  float tds = 0;
  float temperture = 19.0f;
  SignalAddress temp_addr;
};

void RSTDSModel::_loadParams(const String &, JsonDocument &r)
{
  temp_addr.load(r, "temp_addr");
}

String RSTDSModel::_getParams()
{
  DynamicJsonDocument r(2048);
  varToDict(temp_addr.text(), "temp_addr", r);

  String out;
  serializeJson(r, out);
  return out;
}

void RSTDSModel::_dataInAll(const String &addr, const String &val_s)
{
  if (temp_addr.matches(addr))
  {
    temperture = StringToFloat(val_s);
  }
}

void RSTDSModel::_dataIn(String val_s)
{
  float val_u = StringToFloat(val_s);

  // Compensate the probe voltage before applying the standard TDS curve.
  // Use the configured safe temperature for an invalid sensor channel.
  float safe_temperature = (isfinite(temperture) && temperture >= 0 && temperture <= 60) ? temperture : 19.0f;
  val_u /= 1.0 + 0.02 * (safe_temperature - 25.0);
  tds = 66.71 * pow(val_u, 3) - 127.93 * pow(val_u, 2) + 428.7 * val_u;
  send(addr_out, String(tds));
}

void RSTDSModel::getVal(JsonDocument &root)
{
  JsonObject data = valueGroup(root);

  data["type"] = "in.analog";
  data["val"] = tds;
  valueRoute(data, url + ".u", addr_out);
}
