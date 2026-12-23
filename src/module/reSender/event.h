class RSEventModel : public ReSenderMod
{
public:
  RSEventModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "event";
  }
  void resetPending() { pending = output = false; previous = unknown; }
  void loop() override;
  void _dataIn(String val_s) override;
  void _loadParams(const String &, JsonDocument &r) override;
  String _getParams() override;
  bool _isIntParam(String key) override { return key == "operation" || key == "interval_ms"; }
  bool _isFloatParam(String key) override { return key == "low" || key == "high"; }

private:
  enum Operation : byte { Hysteresis, Ton, Tof, Pulse, Rising, Falling, Timeout, Debounce, RateLimit };
  static const byte unknown = 2;
  uint32_t started = 0;
  uint32_t interval_ms = 1000;
  float low = 0;
  float high = 1;
  byte operation = Hysteresis;
  byte previous = unknown;
  bool output = false;
  bool pending = false;

  void expire(uint32_t now);
  void change(bool value);
};

void RSEventModel::_loadParams(const String &, JsonDocument &r)
{
  operation = r["operation"] | 0;
  interval_ms = r["interval_ms"] | 1000;
  low = r["low"] | 0.0f;
  high = r["high"] | 1.0f;
  previous = unknown;
  pending = output = false;
}

String RSEventModel::_getParams()
{
  StaticJsonDocument<JSON_OBJECT_SIZE(4)> r;
  varToDict(operation, "operation", r);
  varToDict(interval_ms, "interval_ms", r);
  varToDict(low, "low", r);
  varToDict(high, "high", r);
  String out;
  serializeJson(r, out);
  return out;
}

void RSEventModel::change(bool value)
{
  if (value == output)
    return;
  output = value;
  send(addr_out, value ? "255" : "0");
}

void RSEventModel::expire(uint32_t now)
{
  if (!pending || now - started < interval_ms)
    return;
  pending = false;
  if (operation == RateLimit)
    return;
  change(operation == Timeout || (operation != Pulse && previous));
}

void RSEventModel::loop()
{
  if (pending)
    expire(millis());
}

void RSEventModel::_dataIn(String val_s)
{
  const uint32_t now = millis();
  expire(now);

  char *end;
  float value = strtof(val_s.c_str(), &end);
  if (end == val_s.c_str() || *end || !isfinite(value))
    return;

  if (operation == RateLimit)
  {
    if (!pending)
    {
      started = now;
      pending = interval_ms > 0;
      send(addr_out, val_s);
    }
    return;
  }

  if (operation == Hysteresis)
  {
    if (value >= high)
      change(true);
    else if (value <= low)
      change(false);
    return;
  }

  if (operation == Timeout)
  {
    started = now;
    pending = interval_ms > 0;
    change(!pending);
    return;
  }

  const bool input = value != 0;
  if (input == previous)
    return;
  const bool first = previous == unknown;
  previous = input;
  if (operation == Rising || operation == Falling)
  {
    if (!first && input == (operation == Rising))
      send(addr_out, "255");
    return;
  }
  if (operation == Pulse)
  {
    if (input && !pending && interval_ms)
    {
      started = now;
      pending = true;
      change(true);
    }
    return;
  }

  pending = input != output && interval_ms &&
            (operation == Debounce || (operation == Ton && input) || (operation == Tof && !input));
  if (pending)
    started = now;
  else
    change(input);
}
