
/**
 * ads1115 module.  16-bit, 4-channel I2C ADC (Texas Instruments ADS1115/ADS1015).
 *
 * Parameters:
 *   ADS1115_MODE                 — enables this module (required)
 *   ADS1115_NAME                 — flag (optional)
 *
 * Dependencies: ANALOG_TO_TEMPERATURE_A, ANALOG_TO_TEMPERATURE_B, ANALOG_TO_TEMPERATURE_C, ANALOG_TO_TEMPERATURE_R, ANALOG_TO_TEMPERATURE_R_
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

class ADS1115Model : public BaseModule
{
public:
  ADS1115Model(uint8_t, String name_ = "ADS1115", byte mode_ = 0);
  boolean sensor();
  void loopFast() override;
  void loop() override;
  bool config_http(String);
  void val(JsonDocument &);

private:
  unsigned long prev_period = 0;
  unsigned long prev_detect = 0;
  bool configJson();
  bool load();
  bool save();
  bool detect();
  bool readRegister(uint8_t reg, uint16_t &value);
  bool readChannel(byte channel, int16_t &value);
  String baseJson = "/pages_base/ds2450.json";
  uint8_t addr;
  uint8_t i2c_addr;
  int16_t adc_raw[4] = {};
  float level[4] = {};
  bool detected = false;
  bool detect_initialized = false;
  bool has_sample = false;

  Adafruit_ADS1115 ads;

  int spike_channel = -1;
  int spike_threshold_mv = 250;
  int32_t spike_threshold_adc = 0;
  int16_t spike_samples[6] = {};
  byte spike_pos = 0;
  byte spike_size = 0;
  uint32_t spike_poll_us = 0;
  uint32_t spike_started = 0;
  uint32_t spike_count = 0;
  int32_t spike_delta_adc = 0;
  int spike_last_mv = 0;
  uint32_t voltage_window_started = 0;
  int16_t voltage_min = INT16_MAX;
  int16_t voltage_max = INT16_MIN;
  int16_t last_voltage_min = INT16_MAX;
  int16_t last_voltage_max = INT16_MIN;
  bool adc_continuous = false;
  bool spike_running = false;
  bool spike_pending = false;

#ifdef ADS1115_DEFAULT_ADDRESS
  SignalAddress mqtt = ADS1115_DEFAULT_ADDRESS;
#else
  SignalAddress mqtt;
#endif
  boolean active = false;
  int interval = 3;

  byte mode = 0;

#ifdef ANALOG_TO_TEMPERATURE_A
  float a = ANALOG_TO_TEMPERATURE_A;
#else
  float a = 2.108508173;
#endif
#ifdef ANALOG_TO_TEMPERATURE_B
  float b = ANALOG_TO_TEMPERATURE_B;
#else
  float b = 0.7979204727;
#endif
#ifdef ANALOG_TO_TEMPERATURE_C
  float c = ANALOG_TO_TEMPERATURE_C;
#else
  float c = 6.535076315;
#endif
#ifdef ANALOG_TO_TEMPERATURE_R
  float r_nom = ANALOG_TO_TEMPERATURE_R;
#else
  float r_nom = 10000;
#endif
#ifdef ANALOG_TO_TEMPERATURE_R_balast
  float r_bals = ANALOG_TO_TEMPERATURE_R_balast;
#else
  float r_bals = 4700;
#endif
};

bool ADS1115Model::load()
{
  tryLoad("ADS1115 load config", "/config/" + url + ".json", root, 1024);

  loadStr(mqtt, "mqtt", root);
  loadInt(interval, "interval", root);

  if (interval < MIN_INTERVAL)
    interval = 3;
  active = true;

  int channel = spike_channel, threshold_mv = spike_threshold_mv;
  loadInt(channel, "spike_channel", root);
  loadInt(threshold_mv, "spike_threshold_mv", root);
  if (channel >= -1 && channel < 4 && threshold_mv > 0 && threshold_mv <= 6144)
  {
    spike_channel = channel;
    spike_threshold_mv = threshold_mv;
  }

  if (mode)
  {
    if (mode == 1)
    {
      loadInt(r_nom, "r_nom", root);
      loadInt(r_bals, "r_bals", root);
    }
    loadFloat(a, "a", root);
    loadFloat(b, "b", root);
    loadFloat(c, "c", root);
  }
  return true;
}

bool ADS1115Model::save()
{
  DynamicJsonDocument root(1024);

  varToDict(mqtt, "mqtt", root);
  varToDict(interval, "interval", root);
  varToDict(spike_channel, "spike_channel", root);
  varToDict(spike_threshold_mv, "spike_threshold_mv", root);

  if (mode)
  {
    varToDict(a, "a", root);
    varToDict(b, "b", root);
    varToDict(c, "c", root);
    if (mode == 1)
    {
      varToDict(r_nom, "r_nom", root);
      varToDict(r_bals, "r_bals", root);
    }
  }

  trySave("ADS1115 save config", "/config/" + url + ".json", root);
  return true;
}

bool ADS1115Model::configJson()
{
  tryLoad("ADS1115 page", baseJson, JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  removeItemByName(JSON["data"], "code");
  removeItemByName(JSON["data"], "id");
  removeItemByName(JSON["data"], "pin");

  JsonArray fields = JSON["data"].as<JsonArray>();
  for (JsonObject field : fields)
    if (field["name"] == "mqtt")
    {
      field.clear();
      field["type"] = "text";
      field["name"] = "address";
      field["title"] = "Output address";
      field["readonly"] = true;
    }
  JsonObject spike_input = fields.createNestedObject();
  spike_input["type"] = "select";
  spike_input["title"] = "Детектор всплеска напряжения";
  spike_input["name"] = "spike_channel";
  JsonObject channels = spike_input.createNestedObject("variant");
  channels["-1"] = "Выключен";
  channels["0"] = "AIN0";
  channels["1"] = "AIN1";
  channels["2"] = "AIN2";
  channels["3"] = "AIN3";
  JsonObject threshold = fields.createNestedObject();
  threshold["type"] = "input";
  threshold["title"] = "Порог скачка напряжения (мВ)";
  threshold["name"] = "spike_threshold_mv";

  trySave("ADS1115 page", "/pages/" + url + ".json", JSON);
  return true;
}

bool ADS1115Model::detect()
{
  Wire.beginTransmission(i2c_addr);
  bool found = Wire.endTransmission() == 0;

  if (!detect_initialized || detected != found)
  {
    to_debug(found ? 2 : 3, found ? "ADS1115 connected" : "ADS1115 unavailable", "0x" + PrintBytes(i2c_addr));
  }

  detected = found;
  if (!found)
    has_sample = false;
  detect_initialized = true;
  return detected;
}

bool ADS1115Model::readRegister(uint8_t reg, uint16_t &value)
{
  Wire.beginTransmission(i2c_addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(i2c_addr, uint8_t(2)) != 2)
    return false;
  const uint16_t high = Wire.read();
  value = (high << 8) | uint8_t(Wire.read());
  return true;
}

bool ADS1115Model::readChannel(byte channel, int16_t &value)
{
  const uint16_t config = (ADS1X15_REG_CONFIG_MUX_SINGLE_0 + (channel << 12)) |
                         ads.getGain() | ads.getSPS() | ADS1X15_REG_CONFIG_MODE_SINGLE |
                         ADS1X15_REG_CONFIG_CQUE_NONE | ADS1X15_REG_CONFIG_OS_SINGLE;
  Wire.beginTransmission(i2c_addr);
  Wire.write(ADS1X15_REG_POINTER_CONFIG);
  Wire.write(uint8_t(config >> 8));
  Wire.write(uint8_t(config));
  if (Wire.endTransmission() != 0)
    return false;

  // At 128 SPS a conversion takes about 8 ms. Do not wait indefinitely.
  const uint32_t started = millis();
  uint16_t result;
  do
  {
    if (!readRegister(ADS1X15_REG_POINTER_CONFIG, result))
      return false;
    if (result & ADS1X15_REG_CONFIG_OS_MASK)
    {
      if (!readRegister(ADS1X15_REG_POINTER_CONVERT, result))
        return false;
      value = int16_t(result);
      return true;
    }
    delay(0);
  } while (millis() - started < 25UL);
  return false;
}

ADS1115Model::ADS1115Model(uint8_t p, String name_, byte mode_) : ads(p > 0 ? p : 0x48)
{
  name = name_;
  addr = p;
  i2c_addr = p > 0 ? p : 0x48;
  mode = mode_;
#ifdef ADS1115_SPIKE_CHANNEL
  spike_channel = ADS1115_SPIKE_CHANNEL;
#endif
#ifdef ADS1115_SPIKE_THRESHOLD_MV
  spike_threshold_mv = ADS1115_SPIKE_THRESHOLD_MV;
#endif

  url = "ads1115-" + PrintBytes(addr);

  configJson();

  load();
  detect();
  prev_detect = millis();

  to_debug(2, "ADS1115 init", name_);
}

bool ADS1115Model::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(1024);

  if (server.method() == HTTP_POST && server.hasArg("interval"))
  {
    bool seen_mqtt = false;
    for (int i = 0; i < server.args(); ++i)
    {
      String key = server.argName(i);
      if (key == "mqtt[]" || (key == "mqtt" && (seen_mqtt || server.arg(i) != mqtt)))
      {
        server.send(400, "application/json", "{\"err\":\"MQTT address is read-only.\"}");
        return true;
      }
      if (key == "mqtt") seen_mqtt = true;
    }
    int channel = spike_channel, threshold_mv = spike_threshold_mv;
    bool valid = true;
    if (server.hasArg("spike_channel"))
    {
      String value = server.arg("spike_channel");
      channel = value.toInt();
      valid = value == String(channel) && channel >= -1 && channel < 4;
    }
    if (server.hasArg("spike_threshold_mv"))
    {
      threshold_mv = server.arg("spike_threshold_mv").toInt();
      valid = valid && threshold_mv > 0 && threshold_mv <= 6144;
    }
    if (!valid)
      root["err"] = "Проверьте канал и порог всплеска в мВ.";
    else
    {
      const int old_interval = interval, old_channel = spike_channel, old_threshold = spike_threshold_mv;
      interval = StringToInt(server.arg("interval"));
      if (interval < MIN_INTERVAL)
        interval = 3;
      spike_channel = channel;
      spike_threshold_mv = threshold_mv;
      if (save())
      {
        if (channel != old_channel)
        {
          voltage_min = last_voltage_min = INT16_MAX;
          voltage_max = last_voltage_max = INT16_MIN;
        }
        if (channel != old_channel || threshold_mv != old_threshold)
        {
          spike_running = false;
          spike_size = 0;
          spike_pending = false;
        }
        active = true;
        root["msg"] = "Data updated.";
      }
      else
      {
        interval = old_interval;
        spike_channel = old_channel;
        spike_threshold_mv = old_threshold;
        root["err"] = "Data updated error.";
      }
    }
  }

  root["mqtt"] = mqtt;
  root["address"] = "l" + url;
  root["interval"] = interval;
  root["spike_channel"] = spike_channel;
  root["spike_threshold_mv"] = spike_threshold_mv;
  root["local_name"] = url;

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void ADS1115Model::loopFast()
{
  if (spike_channel < 0)
    return;

  const uint32_t us = micros();
  if (!spike_running)
  {
    if (!detected)
    {
      if (millis() - prev_detect < 1000UL)
        return;
      prev_detect = millis();
      if (!detect())
        return;
    }
    const uint16_t config = (ADS1X15_REG_CONFIG_MUX_SINGLE_0 + (spike_channel << 12)) |
                            ads.getGain() | ADS1115_REG_CONFIG_DR_475SPS |
                            ADS1X15_REG_CONFIG_MODE_CONTIN | ADS1X15_REG_CONFIG_CQUE_NONE;
    Wire.beginTransmission(i2c_addr);
    Wire.write(ADS1X15_REG_POINTER_CONFIG);
    Wire.write(uint8_t(config >> 8));
    Wire.write(uint8_t(config));
    spike_running = Wire.endTransmission() == 0;
    if (spike_running)
      adc_continuous = true;
    else
    {
      detected = has_sample = false;
      prev_detect = millis();
    }
    spike_threshold_adc = ceilf(spike_threshold_mv / (ads.voltsPerBit() * 1000));
    spike_poll_us = micros();
    return;
  }

  if (us - spike_poll_us < (spike_size ? 3000UL : 6000UL))
    return;
  if (us - spike_poll_us > 12000)
    spike_size = 0;
  spike_poll_us = us;

  Wire.beginTransmission(i2c_addr);
  Wire.write(ADS1X15_REG_POINTER_CONVERT);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(i2c_addr, uint8_t(2)) != 2)
  {
    spike_running = false;
    spike_size = 0;
    detected = has_sample = false;
    prev_detect = millis();
    return;
  }

  const uint16_t high = Wire.read();
  const int16_t adc = (high << 8) | uint8_t(Wire.read());
  adc_raw[spike_channel] = adc;
  if (voltage_min > voltage_max)
    voltage_window_started = millis();
  if (adc < voltage_min)
    voltage_min = adc;
  if (adc > voltage_max)
    voltage_max = adc;

  // Шесть предыдущих отсчётов дают окно около 18 мс. Сравнение идёт в отсчётах АЦП.
  if (spike_size == COUNT(spike_samples))
  {
    const int32_t delta = int32_t(adc) - spike_samples[spike_pos];
    if (spike_pending)
    {
      if (delta > spike_delta_adc)
        spike_delta_adc = delta;
    }
    else if (delta >= spike_threshold_adc)
    {
      spike_delta_adc = delta;
      spike_started = millis();
      spike_pending = true;
    }
  }
  else
    ++spike_size;

  spike_samples[spike_pos] = adc;
  if (++spike_pos == COUNT(spike_samples))
    spike_pos = 0;
}

void ADS1115Model::loop()
{
  const uint32_t ms = millis();
  if (voltage_min <= voltage_max && ms - voltage_window_started >= 60000UL)
  {
    last_voltage_min = voltage_min;
    last_voltage_max = voltage_max;
    voltage_min = INT16_MAX;
    voltage_max = INT16_MIN;

    const String channel = String(spike_channel);
    const String address = url + "." + channel;
    const float volts_per_bit = ads.voltsPerBit();
    const String min_v(last_voltage_min * volts_per_bit, 6);
    const String max_v(last_voltage_max * volts_per_bit, 6);
    ModelSetLocalStart(address + ".min_1m", min_v);
    ModelSetLocalStart(address + ".max_1m", max_v);
    if (active)
    {
      const auto route = mqtt.route();
      if (route != SignalAddress::Route::Unknown)
      {
        const char separator = (route == SignalAddress::Route::Local || route == SignalAddress::Route::Module) ? '.' : '/';
        const String topic = mqtt.text() + separator + channel + separator;
        pub_value(topic + "min_1m", min_v);
        pub_value(topic + "max_1m", max_v);
      }
    }
  }

  if (!spike_pending || ms - spike_started < 250)
    return;

  spike_pending = false;
  ++spike_count;
  spike_last_mv = lroundf(spike_delta_adc * ads.voltsPerBit() * 1000);
  ModelSetLocalStart(url + ".spike_count", spike_count);
  ModelSetLocalStart(url + ".spike_mv", spike_last_mv);
  if (active)
  {
    const auto route = mqtt.route();
    if (route != SignalAddress::Route::Unknown)
    {
      const char separator = (route == SignalAddress::Route::Local || route == SignalAddress::Route::Module) ? '.' : '/';
      const String topic = mqtt.text() + separator;
      pub_value(topic + "spike_count", String(spike_count));
      pub_value(topic + "spike_mv", String(spike_last_mv));
    }
  }
}

boolean ADS1115Model::sensor()
{
  sensor_test(interval);

  if (!detected && millis() - prev_detect < 60000UL)
    return false;

  prev_detect = millis();
  if (!detect())
    return false;

  const bool cached_spike = spike_running && spike_size > 0;
  spike_running = false;
  spike_size = 0;
  if (adc_continuous)
  {
    // Если преобразование уже идёт, первый запрос завершит старый отсчёт.
    adc_continuous = false;
    int16_t discarded;
    if (!readChannel(0, discarded))
    {
      detected = has_sample = false;
      return false;
    }
  }
  int16_t samples[4];
  for (byte i = 0; i < 4; i++)
  {
    if (i == spike_channel && cached_spike)
      samples[i] = adc_raw[i];
    else if (!readChannel(i, samples[i]))
    {
      detected = has_sample = false;
      return false;
    }
  }
  has_sample = true;
  for (byte i = 0; i < 4; i++)
  {
    adc_raw[i] = samples[i];
    level[i] = adc_raw[i];

    ModelSetLocalStart(url + ".adc." + String(i), level[i]);

    if (mode > 0)
    {
      if (mode < 3)
      {
        level[i] = (adc_raw[i] * 0.1875) / 1000; // пересчитываем в привычные вольты
        if (mode == 2)
        {
          ModelSetLocalStart(url + ".u." + String(i), level[i]);
          level[i] = (((r_bals * 5) / level[i]) - r_bals); // считаем сопротивление
        }
      }

      if (mode > 1)
      {
        if (mode == 3)
        {
          ModelSetLocalStart(url + ".r." + String(i), level[i]);
        }
        float logR2 = log(level[i]);
        level[i] = (1.0 / (a * 0.001 + b * logR2 * 0.0001 + c * logR2 * logR2 * logR2 * 0.0000001)); // пересчет в температуру
      }
      ModelSetLocalStart(url + "." + String(i), level[i]);
    }

    if (active)
    {
      pub_value(mqtt, i, String(level[i]));
    }
  }
  return true;
}

void ADS1115Model::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;
  JsonArray array2 = data.createNestedArray("data");
  const auto route = mqtt.route();
  const char separator = (route == SignalAddress::Route::Local || route == SignalAddress::Route::Module) ? '.' : '/';

  for (byte i = 0; i < 4; i++)
  {
    {
      JsonObject data = array2.createNestedObject();
      data["code"] = url + ((mode != 0) ? ".adc." : "") + String(i);
      data["type"] = "in.analog";
      if (has_sample && detected)
        data["val"] = adc_raw[i];
      if (mode != 1 && route != SignalAddress::Route::Unknown)
        data["mqtt"] = mqtt.text() + separator + String(i);
    }

    if (mode)
    {
      if (mode < 3)
      {
        JsonObject data = array2.createNestedObject();
        data["code"] = url + ((mode == 1) ? "." : ".u.") + String(i);
        if (mode == 1)
        {
          if (has_sample && detected)
            data["val"] = level[i];
          if (route != SignalAddress::Route::Unknown)
            data["mqtt"] = mqtt.text() + separator + String(i);
        }
        data["type"] = "in.analog";
        data["units"] = "V";
        data["min"] = 0;
        data["max"] = 5;
      }
      if (mode == 2)
      {
        JsonObject data = array2.createNestedObject();
        data["code"] = url + ".r." + String(i);
        data["type"] = "in.analog";
        data["units"] = "Oh";
        data["min"] = 0;
        data["max"] = r_nom;
      }
    }
  }

  if (spike_channel >= 0)
  {
    JsonObject count = array2.createNestedObject();
    count["code"] = url + ".spike_count";
    count["type"] = "in.int";
    count["val"] = spike_count;
    JsonObject peak = array2.createNestedObject();
    peak["code"] = url + ".spike_mv";
    peak["type"] = "in.analog";
    peak["units"] = "mV";
    peak["val"] = spike_last_mv;

    const String channel = String(spike_channel);
    const String address = url + "." + channel;
    JsonObject min_v = array2.createNestedObject();
    min_v["code"] = address + ".min_1m";
    min_v["type"] = "in.analog";
    min_v["units"] = "V";
    JsonObject max_v = array2.createNestedObject();
    max_v["code"] = address + ".max_1m";
    max_v["type"] = "in.analog";
    max_v["units"] = "V";
    if (route != SignalAddress::Route::Unknown)
    {
      const String topic = mqtt.text() + separator + channel + separator;
      min_v["mqtt"] = topic + "min_1m";
      max_v["mqtt"] = topic + "max_1m";
    }
    if (last_voltage_min <= last_voltage_max)
    {
      const float volts_per_bit = ads.voltsPerBit();
      min_v["val"] = last_voltage_min * volts_per_bit;
      max_v["val"] = last_voltage_max * volts_per_bit;
    }
  }
}

void ADS1115_init()
{
  constexpr uint8_t ADDR[] = ADS1115_ADDR;
#ifdef ADS1115_NAME
  const String NAME_[] = ADS1115_NAME;
#endif
#ifdef ADS1115_MODE
  const byte mode[] = ADS1115_MODE;
#endif

  int cnt = COUNT(ADDR);
#ifdef LOCAL_ADDRESS_ID
  uint8_t used = 0;
  for (uint8_t address : ADDR) {
    int instance = LocalAddress::adsInstance(0, address);
    if (instance < 0 || (used & (1U << instance))) {
      to_debug(3, "Invalid ADS1115 address", String(address));
      return;
    }
    used |= 1U << instance;
  }
#endif
  for (int i = 0; i < cnt; i++)
  {
#ifndef LOCAL_ADDRESS_ID
    const uint8_t address = ADDR[i] ? ADDR[i] : 0x48;
    bool registered = false;
    for (int j = 0; j < i; ++j)
      if (address == (ADDR[j] ? ADDR[j] : 0x48))
        registered = true;
    if (registered)
      continue;
#endif

#ifdef ADS1115_NAME
#ifdef ADS1115_MODE
    addModel(new ADS1115Model(ADDR[i], NAME_[i], mode[i]));
#else
    addModel(new ADS1115Model(ADDR[i], NAME_[i]));
#endif
#else
#ifdef ADS1115_MODE
    addModel(new ADS1115Model(ADDR[i], "ADS", mode[i]));
#else
    addModel(new ADS1115Model(ADDR[i]));
#endif
#endif
  }
}
