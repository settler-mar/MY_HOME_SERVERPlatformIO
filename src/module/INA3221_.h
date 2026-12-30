
/**
 * INA3221_ module.  INA3221 3-channel voltage/current monitor (I2C).
 *
 * Parameters:
 *   INA3221_NAME                 — enables this module (required)
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class INA3221Model : public BaseModule
{
public:
#ifdef MQTT_CLIENT
  void collectMqtt(MqttTopicSet &out) override
  {
    if (config_valid)
      out.add(power_addr);
  }
#endif
  INA3221Model();
  void loop();
  bool config_http(String url);
  String valStr();
  void dataIn(const String &, const String &);

  bool canGetLocalValue() { return true; };
  String getLocalValue(String addr);

private:
  static_assert(INA3221_COUNT > 0 && INA3221_COUNT <= 4, "INA3221 supports four I2C addresses");
  static constexpr byte channel_count = INA3221_COUNT * 3;
  static constexpr byte row_count = channel_count * 2;
  INA3221 ina3221[INA3221_COUNT];
  bool hardware_valid = true;
  bool config_valid = false;
  bool config_loaded = false;
  byte row_id[row_count] = {};
  uint16_t next_id = 0;

  byte channelId(byte index);
  int channelIndex(unsigned id);
  uint16_t channelMask(uint16_t mask, bool to_id);
  bool validateRows();
  bool validateForm(byte& rows);
  bool validateSetting(const String& value, bool integer, double minimum, double maximum);
  bool validRoute(const String& value);
  bool readRegister(byte address, byte reg, uint16_t& value);
  uint16_t fresh_channels = 0;
  uint32_t sample_ms = 0;
  bool rowFresh(byte row);
  float rowVoltage(byte row);
  bool canCharge();

  boolean configJson();
  boolean load();
  void read();
  void calc_chenal();
  void test_nead_change();
  bool test_balance();
  bool turn_balance(byte index, bool state, bool force = false);
  void update_fast_fan(bool fan_new_state);
  void init();
  boolean save();
  float get_voltage(byte ch, float persent);
  void check_changer(int upd_value);
  void set_changer(byte st, byte send_to = 0);

  byte period_update = 7;
  byte period_turn_on = 30;

  String baseJson = "/pages_base/blank.json";

  int shunt[INA3221_COUNT * 3];
  float voltag_k[INA3221_COUNT * 3];
  float current_k[INA3221_COUNT * 3];
  float current_d[INA3221_COUNT * 3];
  byte filter[INA3221_COUNT * 3];

  byte out_gr_cnt = 1;
  byte gr_div = 2;

  byte con_method = 0;

  SignalAddress addr_out_u;
  SignalAddress addr_level;
  SignalAddress addr_out_i;
  SignalAddress addr_out_w;
  SignalAddress addr_out_con;
  SignalAddress addr_changer;
  SignalAddress addr_fan;

  byte changer = 90;
  byte count_out = 0;

  byte val_plus[INA3221_COUNT * 3 * 2];
  byte val_minus[INA3221_COUNT * 3 * 2];
  uint16_t val_cur[row_count];
  float val_a[INA3221_COUNT * 3 * 2];
  float val_b[INA3221_COUNT * 3 * 2];
  float val_c[INA3221_COUNT * 3 * 2];
  float val_balance[INA3221_COUNT * 3 * 2];
  float val_change;
  float min_val[INA3221_COUNT * 3 * 2];
  float half_val[INA3221_COUNT * 3 * 2];
  float max_val[INA3221_COUNT * 3 * 2];
  float normal_val[INA3221_COUNT * 3 * 2];
  SignalAddress addr_balance[INA3221_COUNT * 3 * 2];

  float ch_current[3 * INA3221_COUNT] = {};
  float ch_voltage[3 * INA3221_COUNT] = {};
  float ch_voltage_shunt[3 * INA3221_COUNT] = {};

  float out_current[INA3221_COUNT * 3 * 2 + 1] = {};
  float out_voltage[INA3221_COUNT * 3 * 2 + 1] = {};
  int out_level[INA3221_COUNT * 3 * 2 + 1] = {};
  float out_power[INA3221_COUNT * 3 * 2 + 1] = {};

  float out_consumption[INA3221_COUNT * 3 * 2 + 1] = {};

  uint16_t out_balance[INA3221_COUNT * 3 * 2 + 1] = {};
  byte min_balance_time = 5;
  byte balance = 8;
  float balance_d = 0.3;
  int min_time_change = 60 * 60;
  float min_balance_current = 0.2;
  uint32_t change_start_at = 0;

  byte timer_upd = 0;
  uint16_t changer_state = 0;
  byte changer_is_on = 0;
  int fan_state = 0;

  SignalAddress power_addr;
  bool power_route_configured = false;
  byte power_state = 0;
  bool power_known = false;
};

INA3221Model::INA3221Model()
{
  to_debug(2, "INA3221 init");
#ifdef INA3221_NAME
  name = INA3221_NAME;
#else
  name = "INA3221";
#endif

  url = "ina3221";
  constexpr uint8_t addr_list[] = INA3221_ADDR;
  static_assert(sizeof(addr_list) == INA3221_COUNT, "INA3221 address count");
  uint8_t used_addresses = 0;
  for (byte i = 0; i < INA3221_COUNT; i++)
  {
    const uint8_t address = addr_list[i] ? addr_list[i] : INA3221_ADDR40_GND;
    if (address < 64 || address > 67 || (used_addresses & (1 << (address - 64))))
    {
      hardware_valid = false;
      to_debug(3, "INA3221 invalid or duplicate I2C address");
      return;
    }
    used_addresses |= 1 << (address - 64);
  }
  for (byte i = 0; i < INA3221_COUNT; i++)
  {
    if (addr_list[i])
    {
      ina3221[i] = INA3221(addr_list[i]);
    }
    else
    {
      ina3221[i] = INA3221(INA3221_ADDR40_GND);
    }
    ina3221[i].begin();
    ina3221[i].reset();
  }

  configJson();

  int k = 0;
  for (byte i = 0; i < INA3221_COUNT; i++)
  {
    for (byte j = 0; j < 3; j++)
    {
      shunt[k] = 10;
      voltag_k[k] = 100;
      current_k[k] = 100;
      current_d[k] = 0;
      filter[k] = 10;
      k++;
    }
  }
  config_valid = load();
  if (config_valid) init();
}

boolean INA3221Model::configJson()
{
  tryLoad("INA3221 page", baseJson, JSON, 8192);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  JsonObject types = JSON.createNestedObject("types");
  {
    JsonArray item_type = types.createNestedArray("ch");
    {
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "text";
        item["title"] = "addr";
        item["name"] = "addr";
        item["width"] = "60px";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "text";
        item["title"] = "channel";
        item["name"] = "ch";
        item["width"] = "100px";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "voltage k";
        item["name"] = "k";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "current k";
        item["name"] = "i_k";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "current d";
        item["name"] = "i_d";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "Shunt res(1mΩ = 0.001Ω)";
        item["name"] = "shunt";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "filter (10**n)";
        item["name"] = "filter";
      }
    }
  }
  {
    JsonArray item_type = types.createNestedArray("ch_out");
    {
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "hidden";
        item["title"] = "id";
        item["name"] = "id";
        item["width"] = "60px";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "select";
        item["title"] = "plus";
        item["name"] = "plus";
        item["width"] = "50";
        JsonObject variant = item.createNestedObject("variant");
        int k = 0;
        for (byte i = 1; i < INA3221_COUNT + 1; i++)
        {
          for (byte j = 1; j < 4; j++)
          {
            variant[String(k)] = String(ina3221[i - 1].getAddr(), HEX) + "." + j;
            k++;
          }
        }
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "select";
        item["title"] = "minus";
        item["name"] = "minus";
        item["width"] = "50";
        JsonObject variant = item.createNestedObject("variant");
        variant["254"] = "-";
        int k = 0;
        for (byte i = 1; i < INA3221_COUNT + 1; i++)
        {
          for (byte j = 1; j < 4; j++)
          {
            variant[String(k)] = String(ina3221[i - 1].getAddr(), HEX) + "." + j;
            k++;
          }
        }
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "bites";
        item["title"] = "current";
        item["name"] = "current";
        // item["width"] = "50";
        JsonArray variant = item.createNestedArray("value");
        for (byte i = 1; i < INA3221_COUNT + 1; i++)
        {
          for (byte j = 1; j < 4; j++)
          {
            variant.add(String(ina3221[i - 1].getAddr(), HEX) + "." + j);
          }
        }
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "min_u";
        item["name"] = "min";
        item["width"] = "50";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "50%";
        item["name"] = "half";
        item["width"] = "50";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "max_u";
        item["name"] = "@parent";
        item["width"] = "50";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "input";
        item["title"] = "normal";
        item["name"] = "normal";
        item["width"] = "50";
      }
      {
        JsonObject item = item_type.createNestedObject();
        item["type"] = "addr_out";
        item["title"] = "balance route";
        item["name"] = "balance";
      }
    }
  }

  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "hidden";
    data["title"] = "";
    data["name"] = "url";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "multiinput";
    data["title"] = "Chenal params";
    data["name"] = "ch";
    data["maxLine"] = INA3221_COUNT * 3;
    data["minLine"] = INA3221_COUNT * 3;
    data["subtype"] = "ch";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "count without group";
    data["name"] = "out_gr";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "count in group";
    data["name"] = "gr";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "multiinput";
    data["title"] = "Chenal params";
    data["name"] = "out";
    data["maxLine"] = INA3221_COUNT * 3 * 2;
    data["subtype"] = "ch_out";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "addr out volt";
    data["name"] = "addr_out_u";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "addr out battery level";
    data["name"] = "addr_level";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "addr out current";
    data["name"] = "addr_out_i";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "addr out power(wat)";
    data["name"] = "addr_out_w";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "select";
    data["title"] = "balance";
    data["name"] = "balance";
    JsonObject variant = data.createNestedObject("variant");
    variant["0"] = "off";
    variant["1"] = "10%";
    variant["2"] = "20%";
    variant["3"] = "30%";
    variant["4"] = "40%";
    variant["5"] = "50%";
    variant["6"] = "60%";
    variant["7"] = "70%";
    variant["8"] = "80%";
    variant["9"] = "90%";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "balance delta";
    data["name"] = "balance_d";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "min time change";
    data["name"] = "min_time_change";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "min balance current";
    data["name"] = "min_balance_current";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "min_balance_time";
    data["name"] = "min_balance_time";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "fan addr";
    data["name"] = "addr_fan";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "select";
    data["title"] = "consumption method";
    data["name"] = "con_method";
    JsonObject variant = data.createNestedObject("variant");
    variant["0"] = "off";
    variant["1"] = "all (sum)";
    variant["2"] = "all (dif)";
    variant["3"] = "only positive";
    variant["4"] = "only negative";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "addr out consumption(wat/h)";
    data["name"] = "addr_out_con";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "select";
    data["title"] = "changer start on out 1 voltage";
    data["name"] = "changer";
    JsonObject variant = data.createNestedObject("variant");
    variant["0"] = "off";
    variant["10"] = "10%";
    variant["20"] = "20%";
    variant["30"] = "30%";
    variant["40"] = "40%";
    variant["50"] = "50%";
    variant["60"] = "60%";
    variant["70"] = "70%";
    variant["80"] = "80%";
    variant["85"] = "85%";
    variant["90"] = "90%";
    variant["95"] = "95%";
    variant["98"] = "98%";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_out";
    data["title"] = "changer addr";
    data["name"] = "addr_changer";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_in";
    data["title"] = "addr power state (if empty - not control)";
    data["name"] = "power_addr";
  }

  /*int k = 0;
  for (byte i = 0; i < INA3221_COUNT; i++){
    JsonObject data = JSON["data"].createNestedObject();
    // data["code"] = url + ".adc." + String(i);
    // data["type"] = "in.analog";
    data["id"] = k;
  }*/

  return saveJsonFileAtomic("/pages/" + url + ".json", JSON);
}

boolean INA3221Model::load()
{
  count_out = 0;
  next_id = 0;
  fresh_channels = 0;
  power_known = false;
  power_route_configured = false;
  config_loaded = false;
  tryLoad("INA3221 load config", "/config/" + url + ".json", root, 4096 + row_count * 200);
  config_loaded = true;
  const bool identified = root.containsKey("next_id");
  if (identified)
  {
    if (!root["next_id"].is<unsigned>() || root["next_id"].as<unsigned>() > 256)
      return false;
    next_id = root["next_id"].as<unsigned>();
  }
  if (root["ch"].size() > channel_count || root["out"].size() > row_count)
    return false;

  const char* integer_keys[] = {"out_gr", "gr", "changer", "con_method", "balance",
                                 "min_time_change", "min_balance_time"};
  const unsigned minimums[] = {0, 1, 0, 0, 0, 0, 1};
  const uint32_t maximums[] = {row_count, 255, 100, 4, 10, (UINT32_MAX / T_PERIOD < INT32_MAX ? UINT32_MAX / T_PERIOD : INT32_MAX), 255};
  for (byte i = 0; i < sizeof(minimums) / sizeof(minimums[0]); i++)
    if (root.containsKey(integer_keys[i]) &&
        (!root[integer_keys[i]].is<long>() ||
         !validateSetting(root[integer_keys[i]].as<String>(), true, minimums[i], maximums[i])))
      return false;
  for (const char* key : {"balance_d", "min_balance_current"})
    if (root.containsKey(key) && (!root[key].is<float>() ||
        !validateSetting(root[key].as<String>(), false, 0, 3.402823466e38))) return false;
  for (const char* key : {"addr_out_u", "addr_level", "addr_out_i", "addr_out_w", "addr_out_con",
                          "addr_changer", "power_addr", "addr_fan"})
    if (root.containsKey(key) && (!root[key].is<const char*>() || !validRoute(root[key].as<String>())))
      return false;

  loadInt(out_gr_cnt, "out_gr", root);
  loadInt(gr_div, "gr", root);
  loadStr(addr_out_u, "addr_out_u", root);
  loadStr(addr_level, "addr_level", root);
  loadStr(addr_out_i, "addr_out_i", root);
  loadStr(addr_out_w, "addr_out_w", root);
  loadStr(addr_out_con, "addr_out_con", root);
  loadStr(addr_changer, "addr_changer", root);
  power_route_configured = root.containsKey("power_addr");
  if (power_route_configured) {
    loadStr(power_addr, "power_addr", root);
  } else {
    power_addr.clear();
  }
  loadStr(addr_fan, "addr_fan", root);
  if (addr_out_u == "m/INA3221Model/voltage") addr_out_u.clear();
  if (addr_level == "m/INA3221Model/level") addr_level.clear();
  if (addr_out_i == "m/INA3221Model/current") addr_out_i.clear();
  if (addr_out_w == "m/INA3221Model/power") addr_out_w.clear();
  if (addr_out_con == "m/INA3221Model/con") addr_out_con.clear();
  if (addr_changer == "m/INA3221Model/changer") addr_changer.clear();
  if (addr_fan == "m/INA3221Model/fan") addr_fan.clear();
  if (power_addr == "m/INA3221Model/power") {
    power_addr.clear();
    power_route_configured = false;
  }
  loadInt(changer, "changer", root);
  loadInt(con_method, "con_method", root);
  loadInt(balance, "balance", root);
  loadFloat(balance_d, "balance_d", root);
  loadFloat(min_balance_current, "min_balance_current", root);
  loadInt(min_time_change, "min_time_change", root);
  loadInt(min_balance_time, "min_balance_time", root);

  uint16_t seen_channels = 0;
  for (byte i = 0; i < root["ch"].size(); i++)
  {
    JsonObject row = root["ch"][i];
    int k = i;
    if (identified)
    {
      if (!row["channel"].is<unsigned>()) return false;
      k = channelIndex(row["channel"].as<unsigned>());
      if (k < 0 || (seen_channels & (1 << k))) return false;
      seen_channels |= 1 << k;
    }
    loadFloat(voltag_k[k], "voltag", row);
    loadFloat(current_k[k], "current", row);
    loadFloat(current_d[k], "current_delta", row);
    loadInt(shunt[k], "shunt", row);
    loadInt(filter[k], "filter", row);
  }

  count_out = root["out"].size();
  if (!identified) next_id = count_out;
  for (byte k = 0; k < count_out; k++)
  {
    JsonObject row = root["out"][k];
    if (!row["plus"].is<unsigned>() || !row["minus"].is<unsigned>() || !row["cur"].is<unsigned>())
      return false;
    const unsigned plus = row["plus"].as<unsigned>();
    const unsigned minus = row["minus"].as<unsigned>();
    const unsigned mask = row["cur"].as<unsigned>();
    int p = identified ? channelIndex(plus) : int(plus);
    int m = minus == 254 ? 254 : (identified ? channelIndex(minus) : int(minus));
    if (p < 0 || p >= channel_count || (m != 254 && (m < 0 || m >= channel_count)) || mask > 4095)
      return false;
    val_plus[k] = p;
    val_minus[k] = m;
    if (!identified && mask >= (1U << channel_count))
    {
      to_debug(3, "INA3221 invalid legacy current mask", String(k));
      return false;
    }
    val_cur[k] = identified ? channelMask(mask, false) : mask;
    if (identified && channelMask(val_cur[k], true) != mask) return false;
    if (identified)
    {
      if (!row["id"].is<unsigned>() || row["id"].as<unsigned>() >= next_id) return false;
      row_id[k] = row["id"].as<unsigned>();
      for (byte j = 0; j < k; j++) if (row_id[j] == row_id[k]) return false;
    }
    else row_id[k] = k;
    if (!row["min_val"].is<float>() || !row["normal_val"].is<float>() || !row["max_val"].is<float>())
      return false;
    loadFloat(min_val[k], "min_val", row);
    half_val[k] = 0;
    loadFloat(half_val[k], "half_val", row);
    loadFloat(normal_val[k], "normal_val", row);
    loadFloat(max_val[k], "max_val", row);
    if (row.containsKey("addr_balance") &&
        (!row["addr_balance"].is<const char*>() || !validRoute(row["addr_balance"].as<String>())))
      return false;
    addr_balance[k] = "";
    loadStr(addr_balance[k], "addr_balance", row);
  }
  return validateRows();
}

byte INA3221Model::channelId(byte index)
{
  return (ina3221[index / 3].getAddr() - 64) * 3 + index % 3;
}

int INA3221Model::channelIndex(unsigned id)
{
  for (byte i = 0; i < channel_count; i++)
    if (channelId(i) == id) return i;
  return -1;
}

uint16_t INA3221Model::channelMask(uint16_t mask, bool to_id)
{
  uint16_t result = 0;
  for (byte i = 0; i < channel_count; i++)
  {
    const byte id = channelId(i);
    if (mask & (1 << (to_id ? i : id)))
      result |= 1 << (to_id ? id : i);
  }
  return result;
}

bool INA3221Model::validateRows()
{
  if ((count_out && out_gr_cnt > count_out) || !gr_div || (count_out && (count_out - out_gr_cnt) % gr_div))
    return false;
  for (byte i = 0; i < channel_count; i++)
    if (!isfinite(voltag_k[i]) || !isfinite(current_k[i]) || !isfinite(current_d[i]) ||
        voltag_k[i] <= 0 || current_k[i] <= 0 || shunt[i] <= 0)
      return false;
  for (byte i = 0; i < count_out; i++)
    if (!isfinite(min_val[i]) || !isfinite(half_val[i]) || !isfinite(normal_val[i]) ||
        !isfinite(max_val[i]) || min_val[i] >= normal_val[i] || normal_val[i] > max_val[i])
      return false;
  return true;
}

float INA3221Model::get_voltage(byte ch, float persent)
{
  persent = persent;
  float start = min_val[ch];
  float end_ = max_val[ch];

  byte k = 0;
  while (true)
  {
    float x = start + (end_ - start) / 1.618;
    float p = val_a[ch] * x * x + val_b[ch] * x + val_c[ch];
    if (abs(p - persent) < 0.01)
      return x;
    if (p < persent)
    {
      start = x;
    }
    else
    {
      end_ = x;
    }
    k++;
    if (k > 100)
      return x;
  }
}

bool INA3221Model::save()
{
  DynamicJsonDocument root(4096 + row_count * 200);
  root["next_id"] = next_id;

  varToDict(out_gr_cnt, "out_gr", root);
  varToDict(gr_div, "gr", root);
  varToDict(addr_out_u, "addr_out_u", root);
  varToDict(addr_level, "addr_level", root);
  varToDict(addr_out_i, "addr_out_i", root);
  varToDict(addr_out_w, "addr_out_w", root);
  varToDict(addr_out_con, "addr_out_con", root);
  varToDict(addr_changer, "addr_changer", root);
  if (power_route_configured) varToDict(power_addr, "power_addr", root);
  varToDict(addr_fan, "addr_fan", root);
  varToDict(changer, "changer", root);
  varToDict(con_method, "con_method", root);
  varToDict(balance, "balance", root);
  varToDict(balance_d, "balance_d", root);
  varToDict(min_time_change, "min_time_change", root);
  varToDict(min_balance_current, "min_balance_current", root);
  varToDict(min_balance_time, "min_balance_time", root);

  JsonArray ch = root.createNestedArray("ch");
  int k = 0;
  for (byte i = 1; i < INA3221_COUNT + 1; i++)
  {
    for (byte j = 1; j < 4; j++)
    {
      JsonObject vals = ch.createNestedObject();
      vals["channel"] = channelId(k);
      varToDict(voltag_k[k], "voltag", vals);
      varToDict(current_k[k], "current", vals);
      varToDict(current_d[k], "current_delta", vals);
      varToDict(shunt[k], "shunt", vals);
      varToDict(filter[k], "filter", vals);
      k++;
    }
  }

  JsonArray out_var = root.createNestedArray("out");
  for (byte i = 0; i < count_out; i++)
  {
    JsonObject vals = out_var.createNestedObject();
    vals["id"] = row_id[i];
    vals["plus"] = channelId(val_plus[i]);
    vals["minus"] = val_minus[i] == 254 ? 254 : channelId(val_minus[i]);
    vals["cur"] = channelMask(val_cur[i], true);
    varToDict(min_val[i], "min_val", vals);
    varToDict(half_val[i], "half_val", vals);
    varToDict(max_val[i], "max_val", vals);
    varToDict(normal_val[i], "normal_val", vals);
    varToDict(addr_balance[i], "addr_balance", vals);
  }

  trySave("INA3221 save config", "/config/" + url + ".json", root);
  return true;
}

void INA3221Model::init()
{
  fresh_channels = 0;
  power_known = false;
  mqttRequestTopics();
  for (byte i = 0; i < INA3221_COUNT; i++)
  {
    ina3221[i].setShuntRes(shunt[i * 3], shunt[i * 3 + 1], shunt[i * 3 + 2]);
    ina3221[i].setFilterRes(filter[i * 3], filter[i * 3 + 1], filter[i * 3 + 2]);
  }
  for (byte i = 0; i < count_out; i++)
  {
    String out = "";
    if (half_val[i] <= min_val[i] || half_val[i] >= normal_val[i])
    {
      half_val[i] = min_val[i] + (normal_val[i] - min_val[i]) / 2;
    }
    float x1 = min_val[i];
    float x2 = half_val[i];
    float x3 = normal_val[i];
    val_a[i] = (-50 * (x2 - x3) + 50 * (x1 - x2)) / ((x1 * x1 - x2 * x2) * (x2 - x3) - (x2 * x2 - x3 * x3) * (x1 - x2));
    val_b[i] = (-50 - val_a[i] * (x1 * x1 - x2 * x2)) / (x1 - x2);
    val_c[i] = -val_a[i] * x1 * x1 - val_b[i] * x1;

    out += String("\ta:") + val_a[i] + "\tb:" + val_b[i] + "\tc:" + val_c[i];
    if (balance > 0)
    {
      val_balance[i] = ((max_val[i] - min_val[i]) * balance / 10) / (normal_val[i] - min_val[i]);
      val_balance[i] = get_voltage(i, val_balance[i] * 100);
      out += String("\tbalance:") + val_balance[i];
    };
  }
  if (changer && count_out)
  {
    val_change = get_voltage(0, changer);
  }
}

void INA3221Model::set_changer(byte st, byte send_to)
{
  if (st && !canCharge()) return;
  if ((st > 0) == (changer_is_on > 0))
    return;

  if (st == 0)
  {
    changer_is_on = 0;
    changer_state = 0;
  }
  else
  {
    change_start_at = uint32_t(min_time_change) * T_PERIOD;
    changer_is_on = 255;
    changer_state = period_turn_on;
  }
  ModelSetLocalStart(url + ".changer_state", changer_state);

  if (send_to != 2)
  {
    ModelSetLocalStart(url + ".changer", changer_is_on);
  }
  if (send_to != 1)
  {
    pub_value(addr_changer, changer_is_on);
  }
  if (changer_is_on == 0)
  {
    for (byte i = 0; i < count_out; i++)
    {
      turn_balance(i, false, true);
    }
  }
}

void INA3221Model::check_changer(int upd_value)
{
  if (change_start_at && (upd_value <= 0))
    return;

  if (!changer_is_on)
    return;

  if (upd_value < 0)
  {
    if (changer_state < -upd_value)
    {
      changer_state = 0;
      set_changer(0);
    }
    else
    {
      changer_state += upd_value;
      ModelSetLocalStart(url + ".changer_state", changer_state);
    }
    return;
  }
  // changer_state += upd_value;
  // if (changer_state > period_turn_on * 10)
  //   changer_state = period_turn_on * 10;
  ModelSetLocalStart(url + ".changer_state", changer_state);
}

// чтение значений с платы INA3221 со всех каналов
bool INA3221Model::readRegister(byte address, byte reg, uint16_t& value)
{
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address, uint8_t(2)) != 2 || Wire.available() < 2)
    return false;
  const uint16_t high = Wire.read();
  value = (high << 8) | uint8_t(Wire.read());
  return true;
}

void INA3221Model::read()
{
  fresh_channels = 0;
  sample_ms = millis();
  for (byte i = 0; i < INA3221_COUNT; i++)
  {
    const byte address = ina3221[i].getAddr();
    uint16_t flags, config;
    // Conversion-ready is cleared by reading the mask register.
    if (!readRegister(address, INA3221_REG_CONF, config) || (config & 7) != 7 ||
        !readRegister(address, INA3221_REG_MASK_ENABLE, flags) || !(flags & 1))
      continue;
    for (byte j = 0; j < 3; j++)
    {
      const byte k = i * 3 + j;
      uint16_t raw_current, raw_voltage;
      if (!(config & (1 << (14 - j))) ||
          !readRegister(address, INA3221_REG_CH1_SHUNTV + j * 2, raw_current) ||
          !readRegister(address, INA3221_REG_CH1_BUSV + j * 2, raw_voltage) ||
          (raw_current & 7) || (raw_voltage & 7))
        continue;
      // Same conversion as INA3221::getCurrent/getVoltage, with checked I2C status.
      float current = int16_t(raw_current) * 5 / shunt[k] / 1000.0f * current_k[k] / 100 - current_d[k];
      float voltage = raw_voltage / 1000.0f * voltag_k[k] / 100;
      float voltage_shunt = current * shunt[k] * voltag_k[k] / (current_k[k] * 1000);
      if (!isfinite(current) || !isfinite(voltage) || !isfinite(voltage_shunt))
        continue;
      if (current != ch_current[k])
      {
        ch_current[k] = current;
        ModelSetLocalStart(url + ".ch" + address + "." + j + ".current", String(current, 3));
      }
      if (voltage != ch_voltage[k])
      {
        ch_voltage[k] = voltage;
        ModelSetLocalStart(url + ".ch" + address + "." + j + ".voltage", String(voltage, 2));
      }
      if (voltage_shunt != ch_voltage_shunt[k])
      {
        ch_voltage_shunt[k] = voltage_shunt;
        ModelSetLocalStart(url + ".ch" + address + "." + j + ".shunt", String(voltage_shunt, 2));
      }
      fresh_channels |= 1 << k;
    }
  }
}

bool INA3221Model::rowFresh(byte row)
{
  if (uint32_t(millis() - sample_ms) > 2000UL / T_PERIOD ||
      row >= count_out || val_plus[row] >= channel_count ||
      (val_minus[row] != 254 && val_minus[row] >= channel_count))
    return false;
  uint16_t required = val_cur[row] | (1 << val_plus[row]);
  if (val_minus[row] != 254) required |= 1 << val_minus[row];
  return (required & fresh_channels) == required;
}

float INA3221Model::rowVoltage(byte row)
{
  float voltage = ch_voltage[val_plus[row]];
  if (val_minus[row] < channel_count)
    voltage -= ch_voltage[val_minus[row]] + ch_voltage_shunt[val_minus[row]];
  return voltage;
}

bool INA3221Model::canCharge()
{
  if (!power_route_configured) return false;
#ifdef MQTT_CLIENT
  if (power_addr.mqtt() && !mqtt_connect) return false;
#else
  if (power_addr.mqtt()) return false;
#endif
  return hardware_valid && config_valid && rowFresh(0) && rowVoltage(0) > 0 &&
         (power_addr.empty() || (power_known && power_state));
}

// расчет значений для каналов
void INA3221Model::calc_chenal()
{
  for (byte k = 0; k < count_out; k++)
  {
    if (!rowFresh(k)) continue;
    float voltage = rowVoltage(k);

    if (val_cur[k] > 0)
    {
      float current = 0;

      int v = 1;
      for (int i = 0; i < INA3221_COUNT * 3; i++)
      {
        if (val_cur[k] & v)
        {
          current += ch_current[i];
        }
        v = v * 2;
      }

      if (timer_upd >= period_update)
      {
        if (current != out_current[k])
        {
          out_current[k] = current;
          ModelSetLocalStart(url + ".out." + row_id[k] + ".current", String(current, 2));
          if (!addr_out_i.empty()) pub_value(addr_out_i + "." + row_id[k], String(current, 2));
        }
      }

      float power = voltage * current;
      if (timer_upd >= period_update)
      {
        if (power != out_power[k])
        {
          out_power[k] = power;
          ModelSetLocalStart(url + ".out." + row_id[k] + ".power", String(power, 2));
          if (!addr_out_w.empty()) pub_value(addr_out_w + "." + row_id[k], String(power, 2));
        }
      }
    }

    if (timer_upd >= period_update)
    {
      if (voltage != out_voltage[k])
      {
        out_voltage[k] = voltage;
        ModelSetLocalStart(url + ".out." + row_id[k] + ".voltage", String(voltage, 2));
        if (!addr_out_u.empty()) pub_value(addr_out_u + "." + row_id[k], String(voltage, 2));

        int level = val_a[k] * voltage * voltage + val_b[k] * voltage + val_c[k];
        if (level < 0)
          level = 0;
        if (level > 100)
          level = 100;
        if (out_level[k] != level)
        {
          out_level[k] = level;
          ModelSetLocalStart(url + ".out." + row_id[k] + ".level", String(level));
          if (!addr_level.empty()) pub_value(addr_level + "." + row_id[k], String(level));
        }
      }
    }
  }
}

// проверка необходимости включения/выключения зарядки и ее старт
void INA3221Model::test_nead_change()
{
  if (!canCharge())
  {
    if (changer_is_on) set_changer(0);
    return;
  }
  if (count_out)
  {
    if (changer)
    {
      if (out_voltage[0] < val_change)
      {
        {
          if (!changer_state)
          {
            set_changer(1);
          }
          else
          {
            check_changer(1);
          }
        }
      }
      elif (out_current[0] < 0)
      {
        check_changer(1);
      }
      elif (out_voltage[0] >= normal_val[0])
      {
        // если напряжение на первом выходе больше нормального или есть ток, то выключаем зарядку
        check_changer(-1);
      }
    }
    // Serial.print("changer");Serial.println(changer_state);
  }
}

// проверка необходимости включения/выключения балансировки. Возвращает true если балансировка включена
bool INA3221Model::test_balance()
{
  if (balance <= 0)
    return false;

  if (gr_div <= 0 || out_gr_cnt > count_out || (count_out - out_gr_cnt) % gr_div)
    return false;

  bool balance_on = false;

  // проверку делаем для каждой группы отдельно
  // алгоритм:
  // 1. Проверяем все группы поочереди
  // 2. Включаем если перевес одного элемента над минимальным больше чем на balance_d % от минимального значения
  // 3. Включаем балансировку если напряжение в єлементе группы привышает максимальное значение
  // 4. Если включили балансировку в группе для всех, то включаем ее для всех элементов группы
  for (byte i = out_gr_cnt; i < count_out; i += gr_div)
  {
    bool group_ready = canCharge();
    for (byte j = 0; j < gr_div; j++)
      group_ready = group_ready && rowFresh(i + j) && rowVoltage(i + j) > 0;
    if (!group_ready)
    {
      for (byte j = 0; j < gr_div; j++) turn_balance(i + j, false, true);
      continue;
    }
    byte new_state_cnt = 0;
    float min_value = 1000;
    float max_value = 0;
    byte min_j = 0;

    for (byte j = 0; j < gr_div; j++)
    {
      if (out_voltage[i + j] > max_value)
        max_value = out_voltage[i + j];
      if (out_voltage[i + j] < min_value)
      {
        min_value = out_voltage[i + j];
        min_j = j;
      }
      new_state_cnt += ((out_balance[i + j] > 0) || (out_voltage[i + j] > max_val[i + j])) ? 1 : 0;
    }

    // если минимальное значение в группе позволяет включить балаансировку
    bool can_balance = (out_voltage[i + min_j] > val_balance[i + min_j]) && changer_is_on && (new_state_cnt < gr_div);

    if ((max_value - min_value > balance_d) && can_balance)
    {
      for (byte j = 0; j < gr_div; j++)
      {
        balance_on = balance_on || turn_balance(i + j, out_voltage[i + j] >= max_value);
      }
      continue;
    }

    if ((new_state_cnt == gr_div) || (!can_balance))
    {
      for (byte j = 0; j < gr_div; j++)
      {
        turn_balance(i + j, false, true);
      }
      continue;
    }

    for (byte j = 0; j < gr_div; j++)
    {
      balance_on = balance_on || turn_balance(i + j, (out_voltage[i + j] > max_value) && can_balance);
    }

    /*byte min_j = 0;
    float sum_val = 0;
    byte start_balsnce = gr_div;

    byte alert_cnt = 0;
    // Поиск минимального и максимального значения в группе. Проверка на привышение максимального значения
    for (byte j = 0; j < gr_div; j++)
    {
      if (out_voltage[i + j] > max_val[i + j])
      {
        alert_cnt++;
        break;
      }

      if (j == 0)
        continue;
      if (out_voltage[i + j] < out_voltage[i + min_j])
        min_j = j;
    }

    // если есть привышение максимального значения, то отмечаем что балансировка включена и переходим к следующей группе
    if (alert_cnt)
    {
      alert_cnt = 0;
      for (byte j = 0; j < gr_div; j++)
      {
        alert_cnt += turn_balance(i + j, out_voltage[i + j] > max_val[i + j]) ? 1 : 0;
      }
      if (alert_cnt == gr_div)
        check_changer(-3);
      balance_on = true;
    }

    // если минимальное значение в группе позволяет включить балаансировку
    bool can_balance = (out_voltage[i + min_j] > val_balance[i + min_j]);
    for (byte j = 0; j < gr_div; j++)
    {
      // если есть общее раздрешение к балансировке и привышение текущего значения над минимальным + дельта
      balance_on = balance_on || turn_balance(i + j, can_balance && (out_voltage[i + j] - out_voltage[i + min_j] > balance_d));
    }
  }

  // если в одной группе все бансеры включенны выключаем их
  if (balance_on)
  {
    for (byte i = out_gr_cnt; i < count_out; i += gr_div)
    {
      byte cnt = 0;
      for (byte j = 0; j < gr_div; j++)
      {
        cnt += out_balance[i + j] ? 1 : 0;
      }
      if (cnt == gr_div)
      {
        for (byte j = 0; j < gr_div; j++)
        {
          turn_balance(i + j, false, true);
        }
      }
    }
  }
  */
  }
  return balance_on;
}

// включение/выключение балансировки
bool INA3221Model::turn_balance(byte index, bool state, bool force)
{
  if (state && (!canCharge() || !rowFresh(index) || rowVoltage(index) <= 0 ||
                abs(out_current[index]) < min_balance_current))
    return false;
  if ((out_balance[index] > 0) == state)
    return state;

  if (state)
  {
    out_balance[index] = uint16_t(min_balance_time) * T_PERIOD;
  }
  else
  {
    if (force)
    {
      out_balance[index] = 0;
    }
    else
    {
      out_balance[index]--;
      if (out_balance[index] != 0)
        return true;
    }
  }

  ModelSetLocalStart(url + ".out." + row_id[index] + ".balance", state ? "255" : "0");
  pub_value(addr_balance[index], state ? "255" : "0");

  return state;
}

// обновление статуса вентилятора
void INA3221Model::update_fast_fan(bool fan_new_state)
{
  if (fan_new_state != (fan_state ? 255 : 0))
  {
    if (fan_new_state)
    {
      fan_state = period_turn_on;
      ModelSetLocalStart(url + ".fan", 255);
      pub_value(addr_fan, 255);
    }
    else
    {
      fan_state--;
      if (fan_state == 0)
      {
        ModelSetLocalStart(url + ".fan", 0);
        pub_value(addr_fan, 0);
      }
    }
  }
  else if (fan_new_state and fan_state)
  {
    fan_state = period_turn_on;
  }
}

void INA3221Model::loop()
{
  if (!hardware_valid || !config_valid) return;
#ifdef MQTT_CLIENT
  if (power_addr.mqtt() && !mqtt_connect) power_known = false;
#endif
  read();
  if (changer_is_on && !canCharge()) set_changer(0);
  for (byte i = 0; i < count_out; i++)
    if (out_balance[i] && (!canCharge() || !rowFresh(i) || rowVoltage(i) <= 0))
      turn_balance(i, false, true);
  calc_chenal();

  // действия с меньшей периодичностью
  if (timer_upd >= period_update)
  {
    test_nead_change();
    bool fan_new_state = test_balance();
    update_fast_fan(fan_new_state);

    timer_upd = 0;
  }
  timer_upd++;

  if (change_start_at)
  {
    change_start_at--;
  }
}

bool INA3221Model::validateSetting(const String& value, bool integer, double minimum, double maximum)
{
  char* end = nullptr;
  const char* begin = value.c_str();
  double number = integer ? double(strtol(begin, &end, 10)) : strtod(begin, &end);
  return end != begin && !*end && isfinite(number) && number >= minimum && number <= maximum;
}

bool INA3221Model::validRoute(const String& value)
{
  if (value.length() && !SignalAddress::valid(value, 192)) return false;
  SignalAddress address;
  return address.set(value) && address.matches(value);
}

bool INA3221Model::validateForm(byte& rows)
{
  // All parallel columns must describe the same rows.
  const char* fields[] = {"ch_k", "ch_i_k", "ch_i_d", "ch_shunt", "ch_filter",
                           "out_id", "out_plus", "out_minus", "out_current",
                           "out_min", "out_half", "out", "out_normal", "out_balance"};
  byte counts[sizeof(fields) / sizeof(fields[0])] = {};
  float minimum[row_count] = {}, normal[row_count] = {}, maximum[row_count] = {};
  int16_t ids[row_count] = {};
  bool blank[row_count] = {};
  for (unsigned i = 0; i < server.args(); i++)
  {
    String key = server.argName(i);
    if (key.endsWith("[]")) key.remove(key.length() - 2);
    byte f = 0;
    while (f < sizeof(counts) && key != fields[f]) f++;
    if (f == sizeof(counts)) continue;
    byte r = counts[f]++;
    if (r >= (f < 5 ? channel_count : row_count)) return false;
    String value = server.arg(i);
    if (f == 13)
    {
      if (!validRoute(value)) return false;
      continue;
    }
    if (!value.length())
    {
      if (f == 5) ids[r] = -1;
      else if (f == 9 || f == 12) blank[r] = true;
      else if (f != 10 && f != 11) return false;
      continue;
    }
    char* end = nullptr;
    const char* begin = value.c_str();
    float number = strtof(begin, &end);
    if (end == begin || *end || !isfinite(number)) return false;
    if (f == 0 || f == 1 || f == 3)
      if (number <= 0) return false;
    if (f == 3 || f == 4 || (f >= 5 && f <= 8))
    {
      long integer = strtol(begin, &end, 10);
      if (end == begin || *end || integer < 0 || integer > 65535) return false;
      number = integer;
    }
    if (f == 4 && number > 255) return false;
    if (f == 5)
    {
      if (number >= next_id || number > 255) return false;
      ids[r] = number;
    }
    if (f == 6 && number >= channel_count) return false;
    if (f == 7 && number != 254 && number >= channel_count) return false;
    if (f == 8 && number >= (1 << channel_count)) return false;
    if (f == 9) minimum[r] = number;
    if (f == 11) maximum[r] = number;
    if (f == 12) normal[r] = number;
  }
  for (byte f = 0; f < 5; f++) if (counts[f] != channel_count) return false;
  for (byte f = 6; f < sizeof(counts); f++) if (counts[f] != counts[5]) return false;

  rows = counts[5];
  while (rows && ids[rows - 1] < 0 && !minimum[rows - 1] && !maximum[rows - 1] && !normal[rows - 1])
    rows--;
  unsigned allocated = next_id;
  for (byte i = 0; i < rows; i++)
  {
    if (blank[i] || minimum[i] >= normal[i] || normal[i] > maximum[i]) return false;
    if (ids[i] < 0)
    {
      if (allocated >= 256) return false;
      allocated++;
    }
    else
    {
      bool found = false;
      for (byte j = 0; j < count_out; j++) if (row_id[j] == ids[i]) found = true;
      if (!found) return false;
      for (byte j = 0; j < i; j++) if (ids[i] == ids[j]) return false;
    }
  }
  const char* integer_keys[] = {"out_gr", "gr", "changer", "con_method", "balance",
                                 "min_time_change", "min_balance_time"};
  const unsigned minimums[] = {0, 1, 0, 0, 0, 0, 1};
  const uint32_t maximums[] = {row_count, 255, 100, 4, 10, (UINT32_MAX / T_PERIOD < INT32_MAX ? UINT32_MAX / T_PERIOD : INT32_MAX), 255};
  for (byte i = 0; i < sizeof(minimums) / sizeof(minimums[0]); i++)
    if (!validateSetting(server.arg(integer_keys[i]), true, minimums[i], maximums[i])) return false;
  for (const char* key : {"balance_d", "min_balance_current"})
    if (!validateSetting(server.arg(key), false, 0, 3.402823466e38)) return false;
  for (const char* key : {"addr_out_u", "addr_level", "addr_out_i", "addr_out_w", "addr_out_con",
                          "addr_changer", "power_addr", "addr_fan"})
    if (!validRoute(server.arg(key))) return false;

  const byte groups = StringToInt(server.arg("out_gr"));
  const byte group_size = StringToInt(server.arg("gr"));
  if (groups > rows || (rows - groups) % group_size) return false;
  if (!config_valid || !count_out) return true;
  // Disable charge control before changing its physical control row.
  if (changer && (!rows || ids[0] != row_id[0])) return false;
  // Existing battery groups may be reordered, but their member set must not change.
  if (balance)
  {
    for (byte i = 0; i < rows; i++)
    {
      int old = -1;
      for (byte j = 0; j < count_out; j++) if (ids[i] == row_id[j]) old = j;
      if (old < 0) continue;
      if ((i < groups) != (old < out_gr_cnt)) return false;
      if (i < groups) continue;
      const byte start = groups + (i - groups) / group_size * group_size;
      const byte old_start = out_gr_cnt + (old - out_gr_cnt) / gr_div * gr_div;
      if (group_size != gr_div) return false;
      for (byte j = start; j < start + group_size; j++)
      {
        bool found = false;
        for (byte k = old_start; k < old_start + gr_div; k++)
          if (ids[j] == row_id[k]) found = true;
        if (!found) return false;
      }
    }
  }
  return true;
}

bool INA3221Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  if (!hardware_valid)
  {
    server.send(400, "application/json", "{\"err\":\"Invalid I2C addresses\"}");
    return true;
  }
  DynamicJsonDocument root(4096 + row_count * 200);

  if (server.hasArg("url") && server.hasArg("balance"))
  {
    byte rows = 0;
    bool active = changer_is_on || fan_state;
    for (byte i = 0; i < count_out; i++) active = active || out_balance[i];
    if (!hardware_valid || (config_loaded && !config_valid) || active || !validateForm(rows))
    {
      server.send(400, "application/json", "{\"err\":\"Invalid settings or active control\"}");
      return true;
    }
    out_gr_cnt = StringToInt(server.arg("out_gr"));
    gr_div = StringToInt(server.arg("gr"));
    addr_out_u = server.arg("addr_out_u");
    addr_level = server.arg("addr_level");
    addr_out_i = server.arg("addr_out_i");
    addr_out_w = server.arg("addr_out_w");
    addr_out_con = server.arg("addr_out_con");
    addr_changer = server.arg("addr_changer");
    if (server.hasArg("power_addr")) {
      power_addr = server.arg("power_addr");
      // Пустое поле новой формы не отключает контроль питания.
      if (!power_addr.empty()) power_route_configured = true;
      if (power_addr == "m/INA3221Model/power") {
        power_addr.clear();
        power_route_configured = false;
      }
    }
    addr_fan = server.arg("addr_fan");
    changer = StringToInt(server.arg("changer"));
    con_method = StringToInt(server.arg("con_method"));
    balance = StringToInt(server.arg("balance"));
    balance_d = StringToFloat(server.arg("balance_d"));
    min_balance_current = StringToFloat(server.arg("min_balance_current"));
    min_time_change = StringToInt(server.arg("min_time_change"));
    min_balance_time = StringToInt(server.arg("min_balance_time"));

    String value_t;
    String name_t;

    byte ch_i0 = 0;
    byte ch_i1 = 0;
    byte ch_i2 = 0;
    byte ch_i3 = 0;
    byte ch_i4 = 0;

    byte out_i0 = 0;
    byte out_i1 = 0;
    byte out_i2 = 0;
    byte out_i3 = 0;
    byte out_i4 = 0;
    byte out_i5 = 0;
    byte out_i6 = 0;
    byte out_i7 = 0;
    byte out_i8 = 0;
    byte out_i9 = 0;

    for (unsigned i = 0; i < server.args(); i++)
    {
      value_t = server.arg(i);
      name_t = server.argName(i);

      if (name_t == "ch_k" || name_t == "ch_k[]")
      {
        voltag_k[ch_i0] = StringToFloat(value_t);
        ch_i0++;
        continue;
      }

      if (name_t == "ch_i_k" || name_t == "ch_i_k[]")
      {
        current_k[ch_i1] = StringToFloat(value_t);
        ch_i1++;
        continue;
      }

      if (name_t == "ch_i_d" || name_t == "ch_i_d[]")
      {
        current_d[ch_i4] = StringToFloat(value_t);
        ch_i4++;
        continue;
      }

      if (name_t == "ch_shunt" || name_t == "ch_shunt[]")
      {
        shunt[ch_i2] = StringToInt(value_t);
        ch_i2++;
        continue;
      }

      if (name_t == "ch_filter" || name_t == "ch_filter[]")
      {
        filter[ch_i3] = StringToInt(value_t);
        ch_i3++;
        continue;
      }

      if (name_t == "out_id" || name_t == "out_id[]")
      {
        if (out_i9 < rows)
        {
          if (value_t.length()) row_id[out_i9] = StringToInt(value_t);
          else row_id[out_i9] = next_id++;
        }
        out_i9++;
        continue;
      }
      if (name_t == "out_plus" || name_t == "out_plus[]")
      {
        val_plus[out_i0] = StringToInt(value_t);
        out_i0++;
        continue;
      }
      if (name_t == "out_minus" || name_t == "out_minus[]")
      {
        val_minus[out_i1] = StringToInt(value_t);
        out_i1++;
        continue;
      }
      if (name_t == "out_current" || name_t == "out_current[]")
      {
        val_cur[out_i2] = StringToInt(value_t);
        out_i2++;
        continue;
      }
      if (name_t == "out_min" || name_t == "out_min[]")
      {
        min_val[out_i3] = StringToFloat(value_t);
        out_i3++;
        continue;
      }
      if (name_t == "out_half" || name_t == "out_half[]")
      {
        half_val[out_i7] = StringToFloat(value_t);
        out_i7++;
        continue;
      }
      if (name_t == "out_normal" || name_t == "out_normal[]")
      {
        normal_val[out_i4] = StringToFloat(value_t);
        out_i4++;
        continue;
      }
      if (name_t == "out" || name_t == "out[]")
      {
        max_val[out_i6] = StringToFloat(value_t);
        out_i6++;
        continue;
      }
      if (name_t == "out_balance" || name_t == "out_balance[]")
      {
        addr_balance[out_i8] = value_t;
        out_i8++;
        continue;
      }
    }
    count_out = rows;
    if (!validateRows() || !save())
    {
      config_valid = load();
      if (config_valid) init();
      else mqttRequestTopics();
      root["err"] = "Data updated error.";
    }
    else
    {
      config_valid = true;
      config_loaded = true;
      for (byte j = 0; j < row_count; j++)
      {
        out_current[j] = out_voltage[j] = out_power[j] = out_consumption[j] = 0;
        out_level[j] = 0;
        out_balance[j] = 0;
      }
      root["msg"] = "Data updated.";
      init();
    }

  }

  JsonArray ch = root.createNestedArray("ch_ch");
  JsonArray ch_k = root.createNestedArray("ch_k");
  JsonArray ch_i_k = root.createNestedArray("ch_i_k");
  JsonArray ch_i_d = root.createNestedArray("ch_i_d");
  JsonArray ch_filter = root.createNestedArray("ch_filter");
  JsonArray ch_shunt = root.createNestedArray("ch_shunt");
  JsonArray ch_addr = root.createNestedArray("ch_addr");

  int k = 0;
  for (byte i = 1; i < INA3221_COUNT + 1; i++)
  {
    for (byte j = 1; j < 4; j++)
    {
      ch.add(String("ch ") + i + "." + j + "  ");
      ch_k.add(voltag_k[k]);
      ch_i_k.add(current_k[k]);
      ch_i_d.add(current_d[k]);
      ch_shunt.add(shunt[k]);
      ch_filter.add(filter[k]);
      ch_addr.add(String(ina3221[i - 1].getAddr(), HEX));
      k++;
    }
  }

  root["out_gr"] = out_gr_cnt;
  root["gr"] = gr_div;

  root["addr_out_u"] = addr_out_u;
  root["addr_level"] = addr_level;
  root["addr_out_i"] = addr_out_i;
  root["addr_out_w"] = addr_out_w;
  root["addr_out_con"] = addr_out_con;
  root["addr_changer"] = addr_changer;
  root["power_addr"] = power_addr;
  root["addr_fan"] = addr_fan;
  root["changer"] = changer;
  root["con_method"] = con_method;
  root["balance"] = balance;
  root["balance_d"] = balance_d;
  root["min_time_change"] = min_time_change;
  root["min_balance_current"] = min_balance_current;
  root["min_balance_time"] = min_balance_time;

  JsonArray out_ = root.createNestedArray("out_id");
  JsonArray out_plus = root.createNestedArray("out_plus");
  JsonArray out_minus = root.createNestedArray("out_minus");
  JsonArray out_current = root.createNestedArray("out_current");
  JsonArray out_min = root.createNestedArray("out_min");
  JsonArray out_half = root.createNestedArray("out_half");
  JsonArray out_max = root.createNestedArray("out");
  JsonArray out_normal = root.createNestedArray("out_normal");
  JsonArray out_balance = root.createNestedArray("out_balance");

  for (byte i = 0; config_valid && i < count_out; i++)
  {
    out_.add(row_id[i]);
    out_plus.add(val_plus[i]);
    out_minus.add(val_minus[i]);
    out_current.add(val_cur[i]);
    out_min.add(min_val[i]);
    out_half.add(half_val[i]);
    out_max.add(max_val[i]);
    out_normal.add(normal_val[i]);
    out_balance.add(addr_balance[i]);
  }

  root["url"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

String INA3221Model::getLocalValue(String addr)
{
  if (!hardware_valid || !config_valid || !addr.startsWith(url + "."))
  {
    return "";
  }
  addr = addr.substring(url.length() + 1);
  if (addr == "changer_state")
  {
    return String(changer_state);
  }
  if (addr == "fan")
  {
    return fan_state ? "255" : "0";
  }
  if (addr == "changer")
  {
    return String(changer_is_on);
  }
  if (addr == "power")
  {
    return power_known ? String(power_state) : String();
  }
  for (byte i = 0; i < INA3221_COUNT; i++)
    for (byte j = 0; j < 3; j++)
    {
      if (!(fresh_channels & (1 << (i * 3 + j))) || uint32_t(millis() - sample_ms) > 2000UL / T_PERIOD)
        continue;
      String prefix = "ch" + String(byte(ina3221[i].getAddr())) + "." + j + ".";
      if (addr == prefix + "current") return String(ch_current[i * 3 + j], 3);
      if (addr == prefix + "voltage") return String(ch_voltage[i * 3 + j], 3);
      if (addr == prefix + "shunt") return String(ch_voltage_shunt[i * 3 + j], 3);
    }
  for (byte i = 0; i < count_out; i++)
  {
    String prefix = "out." + String(row_id[i]) + ".";
    if (addr == prefix + "balance" && balance && i >= out_gr_cnt) return out_balance[i] ? "255" : "0";
    if (!rowFresh(i)) continue;
    if (addr == prefix + "current" && val_cur[i]) return String(out_current[i], 2);
    if (addr == prefix + "power" && val_cur[i]) return String(out_power[i], 2);
    if (addr == prefix + "voltage") return String(out_voltage[i], 2);
    if (addr == prefix + "level") return String(out_level[i]);
  }
  return "";
}

String INA3221Model::valStr()
{
  String out = "{\"title\":\"" + name + "\",\"href\":\"/#" + url + "\",\"tpl\":\"ina3221\",\"data\":[";
  // JsonObject data = root.createNestedObject();
  // data["title"] = name;
  // data["href"] = "/#" + url;
  // data["tpl"] = "ina3221";
  // JsonArray array2 = data.createNestedArray("data");
  {
    // JsonObject data = array2.createNestedObject();
    // data["code"] = url + ".changer_state";
    // data["type"] = "out.analog";
    // data["val"] = changer_state;
    out += "{\"code\":\"" + url + ".changer_state\",\"type\":\"out.analog\",\"val\":\"" + changer_state + "\"}";
  }
  {
    // JsonObject data = array2.createNestedObject();
    // data["code"] = url + ".fan";
    // data["type"] = "out.didgi";
    // data["val"] = fan_state > 0 ? 255 : 0;
    // data["mqtt"] = addr_fan;
    out += ",{\"code\":\"" + url + ".fan\",\"type\":\"out.didgi\",\"val\":\"" + (fan_state > 0 ? 255 : 0) +
           "\",\"mqtt\":\"" + addr_fan + "\"}";
  }
  {
    // JsonObject data = array2.createNestedObject();
    // data["code"] = url + ".changer";
    // data["type"] = "out.didgi";
    // data["val"] = changer_is_on;
    // data["mqtt"] = addr_changer;
    out += ",{\"code\":\"" + url + ".changer\",\"type\":\"out.didgi\",\"val\":\"" + changer_is_on +
           "\",\"mqtt\":\"" + addr_changer + "\"}";
  }
  if (power_addr.length() > 2)
  {
    // JsonObject data = array2.createNestedObject();
    // data["code"] = url + ".power";
    // data["type"] = "in.didgi";
    // data["val"] = power_state;
    // data["mqtt"] = power_addr;
    out += ",{\"code\":\"" + url + ".power\",\"type\":\"in.didgi\"";
    if (power_known) out += ",\"val\":\"" + String(power_state) + "\"";
    out += ",\"mqtt\":\"" + power_addr + "\"}";
  }

  for (byte i = 0; hardware_valid && config_valid && i < INA3221_COUNT; i++)
  {
    for (byte j = 0; j < 3; j++)
    {
      {
        // JsonObject data = array2.createNestedObject();
        // data["code"] = url + ".ch" + byte(ina3221[i].getAddr()) + "." + j + ".current";
        // data["type"] = "in.analog";
        // data["min"] = 0;
        // data["max"] = current_k[i * 3 + j] * shunt[i * 3 + j] / 3;
        // data["val"] = String(ch_current[i * 3 + j], 3);
        // data["group"] = String("block_") + i;
        // data["ch"] = String("ch") + j;
        // data["unit_name"] = "current";
        // data["unit"] = "A";
        out += ",{\"code\":\"" + url + ".ch" + byte(ina3221[i].getAddr()) + "." + j + ".current\",\"type\":\"in.analog\",\"min\":0,\"max\":" + current_k[i * 3 + j] * shunt[i * 3 + j] / 3 +
               ",\"val\":\"" + String(ch_current[i * 3 + j], 3) +
               "\",\"group\":\"block_" + byte(ina3221[i].getAddr()) + "\",\"ch\":\"ch" + j +
               "\",\"unit_name\":\"current\",\"unit\":\"A\"}";
      }
      {
        // JsonObject data = array2.createNestedObject();
        // data["code"] = url + ".ch" + byte(ina3221[i].getAddr()) + "." + j + ".voltage";
        // data["type"] = "in.analog";
        // data["min"] = 0;
        // data["max"] = voltag_k[i * 3 + j] * 26;
        // data["val"] = String(ch_voltage[i * 3 + j], 3);
        // data["group"] = String("block_") + i;
        // data["ch"] = String("ch") + j;
        // data["addr"] = String(ina3221[i].getAddr(), HEX);
        // data["unit_name"] = "voltage";
        // data["unit"] = "U";
        out += ",{\"code\":\"" + url + ".ch" + byte(ina3221[i].getAddr()) + "." + j + ".voltage\",\"type\":\"in.analog\",\"min\":0,\"max\":" + voltag_k[i * 3 + j] * 26 +
               ",\"val\":\"" + String(ch_voltage[i * 3 + j], 3) +
               "\",\"group\":\"block_" + byte(ina3221[i].getAddr()) + "\",\"ch\":\"ch" + j +
               "\",\"addr\":\"" + String(ina3221[i].getAddr(), HEX) +
               "\",\"unit_name\":\"voltage\",\"unit\":\"U\"}";
      }
      {
        out += ",{\"code\":\"" + url + ".ch" + byte(ina3221[i].getAddr()) + "." + j + ".shunt\",\"type\":\"in.analog\",\"val\":\"" +
               String(ch_voltage_shunt[i * 3 + j], 3) + "\",\"group\":\"block_" + byte(ina3221[i].getAddr()) + "\",\"ch\":\"ch" + j +
               "\",\"unit_name\":\"shunt\",\"unit\":\"U\"}";
      }
    }
  }
  for (byte k = 0; config_valid && k < count_out; k++)
  {
    String group = "global";
    if (k >= out_gr_cnt)
    {
      group = String("group_") + int(floor((k - out_gr_cnt) / gr_div));
    }
    float cur_max = 0;
    int v = 1;
    if (val_cur[k] > 0)
    {
      for (int i = 0; i < INA3221_COUNT * 3; i++)
      {
        if (val_cur[k] & v)
        {
          cur_max += current_k[i] * shunt[i] / 3;
        }
        v = v * 2;
      }

      // JsonObject data = array2.createNestedObject();
      // data["code"] = url + ".out." + row_id[k] + ".current";
      // data["type"] = "in.analog";
      // data["min"] = 0;
      // data["max"] = cur_max;
      // data["val"] = String(out_current[k], 2);
      // data["mqtt"] = addr_out_i + "." + row_id[k];
      // data["out"] = String("battery") + row_id[k];
      // data["group"] = group;
      // data["unit_name"] = "current";
      // data["unit"] = "A";
      out += ",{\"code\":\"" + url + ".out." + row_id[k] + ".current\",\"type\":\"in.analog\",\"min\":0,\"max\":" + cur_max +
             ",\"val\":\"" + String(out_current[k], 2) +
             "\",\"mqtt\":\"" + (addr_out_i.empty() ? String() : addr_out_i + "." + row_id[k]) +
             "\",\"out\":\"battery" + row_id[k] +
             "\",\"group\":\"" + group +
             "\",\"unit_name\":\"current\",\"unit\":\"A\"}";
    }

    float voltage_max = voltag_k[val_plus[k]] * 26;
    if (val_minus[k] < channel_count)
      voltage_max -= voltag_k[val_minus[k]] * 26;
    {
      // JsonObject data = array2.createNestedObject();
      // data["code"] = url + ".out." + row_id[k] + ".voltage";
      // data["type"] = "in.analog";
      // data["min"] = min_val[k];
      // data["max"] = voltage_max;
      // data["normal"] = normal_val[k];
      // data["val"] = String(out_voltage[k], 2);
      // data["mqtt"] = addr_out_u + "." + row_id[k];
      // data["out"] = String("battery") + row_id[k];
      // data["group"] = group;
      // data["unit_name"] = "voltage";
      // data["unit"] = "U";
      out += ",{\"code\":\"" + url + ".out." + row_id[k] + ".voltage\",\"type\":\"in.analog\",\"min\":" + min_val[k] +
             ",\"max\":" + voltage_max +
             ",\"normal\":" + normal_val[k] +
             ",\"val\":\"" + String(out_voltage[k], 2) +
             "\",\"mqtt\":\"" + (addr_out_u.empty() ? String() : addr_out_u + "." + row_id[k]) +
             "\",\"out\":\"battery" + row_id[k] +
             "\",\"group\":\"" + group +
             "\",\"unit_name\":\"voltage\",\"unit\":\"U\"}";
    }
    {
      // JsonObject data = array2.createNestedObject();
      // data["code"] = url + ".out." + row_id[k] + ".level";
      // data["type"] = "in.analog";
      // data["min"] = 0;
      // data["max"] = 100;
      // data["val"] = out_level[k];
      // data["mqtt"] = addr_level + "." + row_id[k];
      // data["out"] = String("battery") + row_id[k];
      // data["group"] = group;
      // data["unit_name"] = "level";
      // data["unit"] = "%";
      out += ",{\"code\":\"" + url + ".out." + row_id[k] + ".level\",\"type\":\"in.analog\",\"min\":0,\"max\":100,\"val\":\"" + out_level[k] +
             "\",\"mqtt\":\"" + (addr_level.empty() ? String() : addr_level + "." + row_id[k]) +
             "\",\"out\":\"battery" + row_id[k] +
             "\",\"group\":\"" + group +
             "\",\"unit_name\":\"level\",\"unit\":\"%\"}";
    }
    if (val_cur[k] > 0)
    {
      // JsonObject data = array2.createNestedObject();
      // data["code"] = url + ".out." + row_id[k] + ".power";
      // data["type"] = "in.analog";
      // data["min"] = 0;
      // data["max"] = voltage_max * cur_max;
      // data["val"] = String(out_power[k], 2);
      // data["mqtt"] = addr_out_w + "." + row_id[k];
      // data["out"] = String("battery") + row_id[k];
      // data["group"] = group;
      // data["unit_name"] = "power";
      // data["unit"] = "W";
      out += ",{\"code\":\"" + url + ".out." + row_id[k] + ".power\",\"type\":\"in.analog\",\"min\":0,\"max\":" + voltage_max * cur_max +
             ",\"val\":\"" + String(out_power[k], 2) +
             "\",\"mqtt\":\"" + (addr_out_w.empty() ? String() : addr_out_w + "." + row_id[k]) +
             "\",\"out\":\"battery" + row_id[k] +
             "\",\"group\":\"" + group +
             "\",\"unit_name\":\"power\",\"unit\":\"W\"}";
    }
    if (balance > 0 and k >= out_gr_cnt)
    {
      // JsonObject data = array2.createNestedObject();
      // data["code"] = url + ".out." + row_id[k] + ".balance";
      // data["type"] = "in.didgi";
      // data["val"] = out_balance[k] > 0 ? "255" : "0";
      // data["mqtt"] = addr_balance[k];
      // data["out"] = String("battery") + row_id[k];
      // data["group"] = group;
      out += ",{\"code\":\"" + url + ".out." + row_id[k] + ".balance\",\"type\":\"in.didgi\",\"val\":\"" + (out_balance[k] > 0 ? "255" : "0") +
             "\",\"mqtt\":\"" + addr_balance[k] +
             "\",\"out\":\"battery" + row_id[k] +
             "\",\"group\":\"" + group + "\"}";
    }
  }
  return out + "]}";
}

void INA3221Model::dataIn(const String &addr, const String &val)
{
  if (!hardware_valid || !config_valid) return;
  if (addr == addr_changer or addr == String("l") + url + ".changer")
  {
    set_changer(val == "0" ? 0 : 1, addr == addr_changer ? 1 : 2);
  }

  if (addr == power_addr)
  {
    power_known = val == "0" || val == "1" || val == "255";
    power_state = power_known && val != "0" ? 255 : 0;
    if (power_known) ModelSetLocalStart(url + ".power", power_state);
    if (!power_state && changer_is_on) set_changer(0);
  }

  if (addr == addr_fan or addr == String("l") + url + ".fan")
  {
    if ((fan_state > 0) == (val != "0"))
      return;
    fan_state = val != "0" ? period_turn_on : 0;
    if (addr == addr_fan)
    {
      ModelSetLocalStart(url + ".fan", fan_state > 0 ? 255 : 0);
    }
    else
    {
      pub_value(addr_fan, fan_state > 0 ? 255 : 0);
    }
  }
}

void INA3221Model_init()
{
  addModel(new INA3221Model());
}
