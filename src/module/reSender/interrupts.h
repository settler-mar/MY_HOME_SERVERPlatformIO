class RSInterruptsModel : public ReSenderMod
{
public:
  RSInterruptsModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "interrupts";
    for (byte i = 0; i < maxLineCount; i++)
    {
      values_method[i] = 0;
      values_method_fix_value[i] = 0;
      values_mode[i] = 0;
      data_in[i] = 0;
      data_in_prev[i] = 0;
      data_in_has_update[i] = false;
      last_ch_out[i] = "";
    }
  }
  void _dataIn(String val_s);
  void _dataInAll(const String &addr, const String &val_s) override;
  bool _isIntParam(String name);
  bool _isArrParam(String name);
  void _loadParams(const String &, JsonDocument &r) override;
  String _getParams();
  void resetPending() { status = 0; for (byte i = 0; i < chenal_count; i++) data_in_has_update[i] = false; }
  void loop();
  void getVal(JsonDocument &root);
  bool appendValPage(JsonDocument &root, size_t &page) override;

#ifdef LOCAL_ADDRESS_ID
  struct Channels {
    byte next = 0;
    byte count = 0;
    byte ids[maxLineCount] = {};

    bool add(const RSInterruptsModel *old, const String &input, const String &output,
             byte method, byte mode, byte fixed, bool duplicate, bool uniqueInput) {
      if (count >= maxLineCount) return false;
      if (old) {
        int match = -1;
        byte candidates = 0;
        for (byte i = 0; i < old->chenal_count; i++) {
          if (!old->values_in[i].matches(input) || !old->values_out[i].matches(output)) continue;
          if (match >= 0) duplicate = true;
          const byte slot = old->channels.ids[i];
          if (memchr(ids, slot, count)) {
            duplicate = true;
            continue;
          }
          ++candidates;
          match = slot;
          if (method == old->values_method[i] && mode == old->values_mode[i] &&
              fixed == old->values_method_fix_value[i]) {
            ids[count++] = slot;
            return true;
          }
        }
        if (candidates > 1) return false;
        // A route edit preserves the channel only for an unambiguous input.
        if (!candidates && uniqueInput) {
          for (byte i = 0; i < old->chenal_count; i++) {
            if (!old->values_in[i].matches(input)) continue;
            if (match >= 0) return false;
            match = old->channels.ids[i];
          }
        }
        if (match >= 0 && !duplicate) {
          ids[count++] = match;
          return true;
        }
      }
      if (next >= 64) return false;
      ids[count++] = next++;
      return true;
    }
  } channels;

  bool prepareChannels(const RSInterruptsModel *old, JsonArrayConst saved) {
    if (!saved.isNull()) {
      if (saved.size() != size_t(chenal_count) + 2 || !saved[1].is<byte>() || saved[1] > 64)
        return false;
      channels.next = saved[1];
      for (byte i = 0; i < chenal_count; i++) {
        JsonVariantConst key = saved[i + 2];
        if (!key.is<byte>() || key >= channels.next || memchr(channels.ids, key.as<byte>(), i))
          return false;
        channels.ids[i] = key;
      }
      channels.count = chenal_count;
      return true;
    }
    if (old) channels.next = old->channels.next;
    for (byte i = 0; i < chenal_count; i++) {
      bool duplicate = false;
      for (byte j = i + 1; j < chenal_count && !duplicate; j++)
        duplicate = values_in[i].matches(values_in[j]) && values_out[i].matches(values_out[j]);
      bool uniqueInput = true;
      for (byte j = 0; j < chenal_count && uniqueInput; j++)
        if (i != j && values_in[i].matches(values_in[j])) uniqueInput = false;
      if (!channels.add(old, values_in[i].text(), values_out[i].text(), values_method[i], values_mode[i],
                        values_method_fix_value[i], duplicate, uniqueInput)) return false;
    }
    return true;
  }

  bool validChannelRoute(const String &output, byte slot) const {
    return validRoute(output, ".ch_" + String(slot));
  }

  bool validChannelRoutes() const {
    for (byte i = 0; i < chenal_count; i++)
      if (!validChannelRoute(values_out[i].text(), channels.ids[i])) return false;
    return true;
  }

  bool editChannels(JsonVariantConst params, Channels &edited) const {
    edited.next = channels.next;
    for (size_t i = 0; i < params["values_out"].size(); i++) {
      JsonVariantConst out = params["values_out"][i];
      if (out == "") continue;
      String input = params["values"][i].as<String>();
      String output = out.as<String>();
      bool duplicate = false;
      for (size_t j = i + 1; j < params["values_out"].size() && !duplicate; j++)
        duplicate = params["values"][j] == input && params["values_out"][j] == output;
      bool uniqueInput = true;
      for (size_t j = 0; j < params["values_out"].size() && uniqueInput; j++)
        if (i != j && params["values_out"][j] != "" && params["values"][j] == input) uniqueInput = false;
      if (!copied(params["values"][i], input) || !copied(out, output) ||
          !edited.add(this, input, output, params["values_method"][i].as<byte>(),
                      params["values_mode"][i].as<byte>(), params["values_method_fix_value"][i].as<byte>(),
                      duplicate, uniqueInput) ||
          !validChannelRoute(output, edited.ids[edited.count - 1])) return false;
    }
    return true;
  }
#endif

private:
  byte channelId(byte row) const {
#ifdef LOCAL_ADDRESS_ID
    return channels.ids[row];
#else
    return row;
#endif
  }
  bool extraOutput(const char *input, const char *suffix, JsonVariantConst params, const byte *ids) const override {
    if (suffix && (!strcmp(suffix, ".st") || !strcmp(suffix, ".val"))) return true;
    int channel = -1;
    if (suffix && !strncmp(suffix, ".ch_", 4)) {
      const char *number = suffix + 4;
      if (number[0] >= '0' && number[0] <= '9') {
        if (!number[1]) channel = number[0] - '0';
        else if (number[0] != '0' && number[1] >= '0' && number[1] <= '9' && !number[2])
          channel = 10 * (number[0] - '0') + number[1] - '0';
      }
    }
    if (params.isNull()) {
      for (byte i = 0; i < chenal_count; i++)
        if (values_out[i].matches(input) || channelId(i) == channel) return true;
    } else {
      byte row = 0;
      for (JsonVariantConst out : params["values_out"].as<JsonArrayConst>()) {
        if (out == "") continue;
        if (out == input || (ids ? ids[row] : row) == channel) return true;
        ++row;
      }
    }
    return false;
  }
  void writeValues(JsonDocument &root, byte first, byte end);
  bool portsReady(JsonVariantConst r) const override {
    size_t channel = 0;
    const size_t count = min(r["values"].size(), r["values_out"].size());
    for (size_t i = 0; i < count; i++) {
      if (r["values_out"][i] == "")
        continue;
      if (channel >= chenal_count || !values_in[channel].copied(r["values"][i]) ||
          !values_out[channel].copied(r["values_out"][i]))
        return false;
      channel++;
    }
    return channel == chenal_count && copied(r["mehod_fix_value"], mehod_fix_value);
  }
  void change_status(byte new_status);
  int interval = 100;
  byte interval_type = 0;
  int interval_cnt = 0;
  byte mehod = 0;
  String mehod_fix_value = "255";
  byte mode = 0;
  String last_out = "";
  SignalAddress values_in[maxLineCount];
  SignalAddress values_out[maxLineCount];
  byte values_mode[maxLineCount];
  byte values_method[maxLineCount];
  byte values_method_fix_value[maxLineCount];
  String last_ch_out[maxLineCount];
  byte chenal_count = 0;

  float data_in[maxLineCount];
  float data_in_prev[maxLineCount];
  bool data_in_has_update[maxLineCount];

  float val = 0;
  float val_prev = 0;

  unsigned long prev_time = 0;

  byte status = 0; // 1 - change, 0 - no change
};

void RSInterruptsModel::_loadParams(const String &, JsonDocument &r)
{
  loadInt(interval, "interval", r);
  loadInt(interval_type, "interval_type", r);
  loadInt(mehod, "mehod", r);
  loadStr(mehod_fix_value, "mehod_fix_value", r);
  loadInt(mode, "mode", r);

  chenal_count = 0;
  if (r.containsKey("values") && r.containsKey("values_out"))
  {
    const size_t in_cnt = min(r["values"].size(), r["values_out"].size());
    for (size_t i = 0; i < in_cnt && chenal_count < maxLineCount; i++)
    {
      if (r["values_out"][i].as<String>() == "")
        continue;
#ifdef LOCAL_ADDRESS_ID
      data_in[chenal_count] = data_in_prev[chenal_count] = 0;
      last_ch_out[chenal_count] = "";
#endif
      values_in[chenal_count].set(r["values"][i].as<String>());
      values_out[chenal_count].set(r["values_out"][i].as<String>());
      values_method[chenal_count] = r["values_method"][i].as<byte>();
      values_method_fix_value[chenal_count] = r["values_method_fix_value"][i].as<byte>();
      values_mode[chenal_count] = r["values_mode"][i].as<byte>();
      chenal_count++;
    }
  }
}

String RSInterruptsModel::_getParams()
{
  DynamicJsonDocument r(2048);
  varToDict(interval, "interval", r);
  varToDict(interval_type, "interval_type", r);
  varToDict(mehod, "mehod", r);
  varToDict(mehod_fix_value, "mehod_fix_value", r);
  varToDict(mode, "mode", r);

  r.createNestedArray("values");
  r.createNestedArray("values_out");
  r.createNestedArray("values_method");
  r.createNestedArray("values_method_fix_value");
  r.createNestedArray("values_mode");
  for (byte i = 0; i < chenal_count; i++)
  {
    r["values"].add(values_in[i].text());
    r["values_out"].add(values_out[i].text());
    r["values_method"].add(values_method[i]);
    r["values_method_fix_value"].add(values_method_fix_value[i]);
    r["values_mode"].add(values_mode[i]);
  }
  if (chenal_count < maxLineCount)
  {
    r["values"].add("");
    r["values_out"].add("");
    r["values_method"].add(0);
    r["values_method_fix_value"].add(0);
    r["values_mode"].add(0);
  }

  if (r.overflowed()) return "";
  String out;
  serializeJson(r, out);
  return out.length() == measureJson(r) ? out : String();
}

void RSInterruptsModel::_dataIn(String val_s)
{
  // Serial.print("status: ");
  // Serial.println(status);
  // Serial.print("RSInterruptsModel::_dataIn: ");
  float value = StringToFloat(val_s);
  if (value == val)
  { // no change
    // Serial.println("no change");
    if (status == 0)
      return;
    if (interval_type == 0)
      return;
    interval_cnt++;
    if (interval_type == 1 && interval_cnt >= interval)
      change_status(0);
  }
  val = value;
  // Serial.println("change");
  prev_time = millis();
  interval_cnt = 0;
  if (status == 0)
    change_status(1);
}

void RSInterruptsModel::_dataInAll(const String &addr, const String &val_s)
{
  for (byte i = 0; i < chenal_count; i++)
  {
    if (values_in[i].matches(addr))
    {
      data_in[i] = StringToFloat(val_s);
      data_in_has_update[i] = true;
    }
  }
}

void RSInterruptsModel::loop()
{
  if (status == 0 or interval_type == 1)
    return;
  if (millis() - prev_time > interval * 1000)
    change_status(0);
}

bool RSInterruptsModel::_isIntParam(String name)
{
  if (name == "method")
    return true;
  if (name == "values_method")
    return true;
  return false;
}

bool RSInterruptsModel::_isArrParam(String name)
{
  if (name == "values")
    return true;
  if (name == "values_method")
    return true;
  if (name == "values_out")
    return true;
  if (name == "values_method_fix_value")
    return true;
  if (name == "values_mode")
    return true;
  return false;
}

void RSInterruptsModel::change_status(byte new_status)
{
  // Serial.print("change_status: ");
  // Serial.println(new_status);

  if (new_status == status)
    return;
  status = new_status;
  ModelSetLocalStart(url + ".st", status ? 255 : 0);

  if (status == mode or mode == 2)
  {
    if (mehod == 3)
    {
      last_out = mehod_fix_value;
    }
    elif (mehod == 1)
    {
      if (status == 1)
        last_out = String(val_prev);
      else
        last_out = String(val);
    }
    elif (mehod == 2)
    {
      if (status == 1)
        last_out = "0";
      else
        last_out = String(val - val_prev);
    }
    if (mehod){
      sendOutput(addr_out, last_out, url + ".val");
    }
    // Serial.print("send: ");
    // Serial.println(last_out);
  }

  if (status == 0)
    val_prev = val;

  for (byte i = 0; i < chenal_count; i++)
  {
    if (status == values_mode[i] or values_mode[i] == 2)
    {
      if (values_method[i] == 3)
      {
        last_ch_out[i] = values_method_fix_value[i];
      }
      elif (values_method[i] == 1)
      {
        if (status == 1)
          last_ch_out[i] = String(data_in_prev[i]);
        else
          last_ch_out[i] = String(data_in[i]);
      }
      elif (values_method[i] == 2)
      {
        last_ch_out[i] = String(data_in[i] - data_in_prev[i]);
      }
      sendOutput(values_out[i], last_ch_out[i], url + ".ch_" + String(channelId(i)));
    }
    if (status == 0)
      data_in_prev[i] = data_in[i];
  }
}

bool RSInterruptsModel::appendValPage(JsonDocument &root, size_t &page)
{
  if (!enabled())
    return ReSenderMod::appendValPage(root, page);
  // Reserve space for status, the main value and long channel addresses in 4096 bytes.
  const byte perPage = 12;
  const byte count = chenal_count ? (chenal_count + perPage - 1) / perPage : 1;
  if (page >= count) {
    page -= count;
    return false;
  }
  const byte first = page * perPage;
  const byte end = min(chenal_count, byte(first + perPage));
  if (first) {
    byte i = first;
    while (i < end && !values_method[i]) i++;
    if (i == end) return true;
  }
  writeValues(root, first, end);
  return true;
}

void RSInterruptsModel::getVal(JsonDocument &root)
{
  writeValues(root, 0, chenal_count);
}

void RSInterruptsModel::writeValues(JsonDocument &root, byte first, byte end)
{
  JsonObject data = valueGroup(root);
  JsonArray array2 = data.createNestedArray("data");
  if (!first)
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.didgi";
    data["val"] = status ? 255 : 0;
    data["code"] = url + ".st";
    // data["mqtt"] = addr_out;
  }
  if (!first && mehod)
  {
    JsonObject data = array2.createNestedObject();
    data["type"] = "in.analog";
    data["val"] = last_out;
    valueRoute(data, url + ".val", addr_out);
  }

  for (byte i = first; i < end; i++)
  {
    if (values_method[i])
    {
      JsonObject data = array2.createNestedObject();
      data["type"] = "in.analog";
      data["val"] = last_ch_out[i];
#ifdef LOCAL_ADDRESS_ID
      valueRoute(data, url + ".ch_" + String(channelId(i)), values_out[i]);
#else
      valueRoute(data, url + ".ch_" + String(i), values_out[i]);
#endif
    }
  }
}
