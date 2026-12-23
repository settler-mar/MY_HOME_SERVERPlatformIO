class RSLogicModel : public ReSenderMod
{
public:
  RSLogicModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "logic";
  }
  void resetPending() { known_a = known_b = output = false; }
  void loop() {
    if (!fresh) return;
    uint32_t now = millis();
    if (known_a && now - seenA >= fresh) known_a = false;
    if (known_b && now - seenB >= fresh) known_b = false;
    if (output && (!known_a || !known_b)) {
      output = false;
      send(addr_out, "0");
    }
  }
  bool _acceptInput(const String &source, const String &) override;
  void _applyInput(const String &source, const String &value) override;
  void _loadParams(const String &, JsonDocument &r) override;
  String _getParams() override;
  bool _isIntParam(String key) override { return key == "operation"; }

private:
  bool portsReady(JsonVariantConst r) const {
    JsonString second = r["input2"].as<JsonString>();
    return !second.c_str() || (input2.length() == second.size() && input2 == second.c_str());
  }
  void subscribeSecond() {
    if (input2 != addr && input2.length() && input2[0] == 'm')
      subscribe_value(input2);
  }
  uint32_t fresh = 0, seenA = 0, seenB = 0;
  String input2;
  float a = 0;
  float b = 0;
  byte operation = 0;
  bool known_a = false;
  bool known_b = false;
  bool output = false;
};

void RSLogicModel::_loadParams(const String &, JsonDocument &r)
{
  String second = r["input2"] | "";
  if (second != input2 && second != addr && second.length() && second[0] == 'm')
    subscribe_value(second);
  input2 = std::move(second);
  fresh = r["fresh_ms"] | 0;
  operation = r["operation"] | 0;
  known_a = known_b = output = false;
}

String RSLogicModel::_getParams()
{
  DynamicJsonDocument r(JSON_OBJECT_SIZE(3) + input2.length() + 1);
  if (fresh) r["fresh_ms"] = fresh;
  varToDict(operation, "operation", r);
  varToDict(input2, "input2", r);
  String out;
  serializeJson(r, out);
  return out;
}

bool RSLogicModel::_acceptInput(const String &source, const String &)
{
  return input2 != "" && addr != "" && (source == addr || source == input2);
}

void RSLogicModel::_applyInput(const String &source, const String &value)
{
  if (fresh) loop();
  char *end;
  float number = strtof(value.c_str(), &end);
  if (end == value.c_str() || *end || !isfinite(number))
    return;
  if (source == addr)
  {
    if (fresh) seenA = millis();
    a = number;
    known_a = true;
  }
  if (source == input2)
  {
    if (fresh) seenB = millis();
    b = number;
    known_b = true;
  }
  if (!known_a || !known_b)
    return;

  const bool set = a != 0;
  const bool reset = b != 0;
  bool result;
  switch (operation)
  {
  case 0: result = set && reset; break;
  case 1: result = set || reset; break;
  case 2: result = set != reset; break;
  case 3: result = !reset && (set || output); break;
  case 4: result = set || (!reset && output); break;
  case 5: result = a > b; break;
  case 6: result = a < b; break;
  case 7: result = a == b; break;
  default: return;
  }
  if (output == result)
    return;
  output = result;
  send(addr_out, result ? "255" : "0");
}
