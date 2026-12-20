
/**
 * counter module.  Interrupt-driven pulse counter → stored value + rate.
 *
 * модуль на основании прерываний выполняет подсчет импульсов на входе После потсчесчета импульсов конвертирует их в значение величины Раз в заданный период происходит сохранение в пямяти значения величины
 *
 * Parameters:
 *   COUNTER_ADDR_COUNTER         — enables this module (required)
 *   COUNTER_ADDR_RATE            — flag (optional)
 *   COUNTER_ADDR_RATE_RAW        — flag (optional)
 *   COUNTER_ADDR_RECALC          — flag (optional)
 *   COUNTER_AVERAGE_SAMPLES      — flag (optional)
 *   COUNTER_DIVISION             — flag (optional)
 *   COUNTER_HA_DEVICE_CLASS      — flag (optional)
 *   COUNTER_INPUT_MODE           — flag (optional)
 *   COUNTER_INTERVAL             — ms (optional)
 *   COUNTER_MODE                 — flag (optional)
 *   COUNTER_MIN_PULSE_INTERVAL_US — per-counter ISR dead time (optional)
 *   COUNTER_NAME                 — flag (optional)
 *   COUNTER_RATE_DIVISION        — flag (optional)
 *   COUNTER_RATE_RAW_UNIT        — flag (optional)
 *   COUNTER_RATE_UNIT            — flag (optional)
 *   COUNTER_TOTAL_UNIT           — flag (optional)
 *
 * Dependencies: HA_DISCOVERY, MQTT_CLIENT
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

#include "FunctionalInterrupt.h"

class CounterModule : public BaseModule
{
public:
  CounterModule(uint8_t pin, String name_ = "counter", int mode = FALLING, byte configIndex = 0);

  void loop();
  bool sensor();
  bool config_http(String url);
  void val(JsonDocument &root);
  void haDiscovery(bool remove);

private:
  bool load();
  bool save();
  bool configJson();
  void init();
  void inc_count();

  byte is_loading = 2;
  bool value_loaded = false;

  int interval = 3;
  float division = 1;
  float rate_division = 1;
  float rate = 0;
  float rate_raw = 0;
  float rate_average = 0;
  byte average_samples = 1;
  static const byte MAX_AVERAGE_SAMPLES = 30;
  float rate_samples[MAX_AVERAGE_SAMPLES];
  byte rate_sample_pos = 0;
  byte rate_sample_count = 0;
  String addr_counter = "";
  String addr_reacalc = "";
  String addr_rate = "";
  String addr_rate_raw = "";
  String total_unit = "";
  String rate_unit = "";
  String rate_raw_unit = "CPM";
  String ha_device_class = "";
  float reacalc = 0;

  unsigned int min_delta = 0;
  unsigned int max_delta = 1000;
  unsigned int min_delta_to_save = 1000;
  unsigned int min_time_to_save = 10;
  unsigned long min_pulse_interval_us = 0;

  volatile unsigned long _count = 0;
  volatile unsigned long _rejected_pulses = 0;
  volatile unsigned long _last_pulse_us = 0;
  volatile bool _has_last_pulse = false;
  unsigned long _count_last = 0;

  unsigned long last_time = 0;
  unsigned last_save_counter = 0;

  unsigned long last_send = 0;
  unsigned long last_rate_time = 0;

};

CounterModule::CounterModule(uint8_t pin, String name_, int mode, byte configIndex)
{
  name = name_;
  url = "counter-" + String(pin);

  addr_counter = "m/" + url + "/counter";
  addr_reacalc = "m/" + url + "/reacalc";
  addr_rate = "m/" + url + "/rate";
  addr_rate_raw = "m/" + url + "/rate_raw";

#ifdef COUNTER_INTERVAL
  const int defaultInterval[] = COUNTER_INTERVAL;
  interval = defaultInterval[configIndex];
#endif
#ifdef COUNTER_DIVISION
  const float defaultDivision[] = COUNTER_DIVISION;
  division = defaultDivision[configIndex];
#endif
#ifdef COUNTER_RATE_DIVISION
  const float defaultRateDivision[] = COUNTER_RATE_DIVISION;
  rate_division = defaultRateDivision[configIndex];
#endif
#ifdef COUNTER_AVERAGE_SAMPLES
  const byte defaultAverageSamples[] = COUNTER_AVERAGE_SAMPLES;
  average_samples = defaultAverageSamples[configIndex];
#endif
#ifdef COUNTER_MIN_PULSE_INTERVAL_US
  const unsigned long defaultMinPulseInterval[] = COUNTER_MIN_PULSE_INTERVAL_US;
  min_pulse_interval_us = defaultMinPulseInterval[configIndex];
#endif
#ifdef COUNTER_ADDR_COUNTER
  const String defaultCounterAddr[] = COUNTER_ADDR_COUNTER;
  addr_counter = defaultCounterAddr[configIndex];
#endif
#ifdef COUNTER_ADDR_RECALC
  const String defaultRecalcAddr[] = COUNTER_ADDR_RECALC;
  addr_reacalc = defaultRecalcAddr[configIndex];
#endif
#ifdef COUNTER_ADDR_RATE
  const String defaultRateAddr[] = COUNTER_ADDR_RATE;
  addr_rate = defaultRateAddr[configIndex];
#endif
#ifdef COUNTER_ADDR_RATE_RAW
  const String defaultRateRawAddr[] = COUNTER_ADDR_RATE_RAW;
  addr_rate_raw = defaultRateRawAddr[configIndex];
#endif
#ifdef COUNTER_TOTAL_UNIT
  const String defaultTotalUnit[] = COUNTER_TOTAL_UNIT;
  total_unit = defaultTotalUnit[configIndex];
#endif
#ifdef COUNTER_RATE_UNIT
  const String defaultRateUnit[] = COUNTER_RATE_UNIT;
  rate_unit = defaultRateUnit[configIndex];
#endif
#ifdef COUNTER_RATE_RAW_UNIT
  const String defaultRateRawUnit[] = COUNTER_RATE_RAW_UNIT;
  rate_raw_unit = defaultRateRawUnit[configIndex];
#endif
#ifdef COUNTER_HA_DEVICE_CLASS
  const String defaultDeviceClass[] = COUNTER_HA_DEVICE_CLASS;
  ha_device_class = defaultDeviceClass[configIndex];
#endif

  if (average_samples < 1) average_samples = 1;
  if (average_samples > MAX_AVERAGE_SAMPLES) average_samples = MAX_AVERAGE_SAMPLES;
  for (byte i = 0; i < MAX_AVERAGE_SAMPLES; i++) rate_samples[i] = 0;

#ifdef COUNTER_INPUT_MODE
  const int inputMode[] = COUNTER_INPUT_MODE;
  pinMode(pin, inputMode[configIndex]);
#else
  pinMode(pin, INPUT_PULLUP);
#endif
  attachInterrupt(digitalPinToInterrupt(pin), std::bind(&CounterModule::inc_count, this), mode);

  FileFS.mkdir("/values");
  init();
  configJson();

  load();
  last_rate_time = millis();
  to_debug(2, "Counter init", name_);
}

bool CounterModule::configJson()
{
  tryLoad("COUNTER page", "/pages_base/blank.json", JSON, 2024);

  JSON["title"] = name;
  JSON["url"] = "/" + url;

  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "hidden";
    data["title"] = "";
    data["name"] = "url";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Pulses since boot";
    data["name"] = "count";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Saved total";
    data["name"] = "reacalc";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Set saved total";
    data["name"] = "reculc_set";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Sample interval, s";
    data["name"] = "interval";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Total divider";
    data["name"] = "division";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "CPM per output unit";
    data["name"] = "rate_division";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Average samples (window = samples × interval)";
    data["name"] = "average_samples";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Current raw rate, CPM";
    data["name"] = "rate_raw";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Current averaged rate, CPM";
    data["name"] = "rate_average";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "text";
    data["title"] = "Rejected short pulses";
    data["name"] = "rejected_pulses";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Minimum pulses per sample";
    data["name"] = "min_delta";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Maximum pulses per sample";
    data["name"] = "max_delta";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_in";
    data["title"] = "addr_counter"; // адрес для отправки количества импульсов
    data["name"] = "addr_counter";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "addr_in";
    data["title"] = "addr_reacalc"; // адрес для отправки пересчитанного значения
    data["name"] = "addr_reacalc";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Save after pulse change";
    data["name"] = "min_delta_to_save";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Save idle timeout, s";
    data["name"] = "min_time_to_save";
  }

  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  serializeJson(JSON, configFile);
  return true;
}

// Read one line from path and parse as float. Returns true only when the
// file exists, opens, is non-empty, and parses to a finite non-negative value.
// Empty files (truncated by a power loss mid-save) are rejected so the caller
// can fall back to the backup copy instead of accepting a stale 0.
static bool counter_read_value_file(const String &path, float &out)
{
  if (!FileFS.exists(path))
    return false;
  File f = FileFS.open(path, "r");
  if (!f)
    return false;
  String saved = f.readStringUntil('\n');
  f.close();
  saved.trim();
  if (saved.length() == 0)
    return false;
  float value = saved.toFloat();
  if (!isfinite(value) || value < 0)
    return false;
  out = value;
  return true;
}

void CounterModule::init()
{
  String valuePath = "/values/" + url + ".txt";
  String backupPath = "/values/" + url + ".bak";

  float value = 0;
  if (counter_read_value_file(valuePath, value))
  {
    reacalc = value;
    value_loaded = true;
    return;
  }

  if (counter_read_value_file(backupPath, value))
  {
    reacalc = value;
    value_loaded = true;
    to_debug(3, name, "Primary total unreadable, restored from backup");
    return;
  }

  // Only accept a fresh "0" when neither file exists at all — a brand-new
  // counter. If either file is present but unreadable, keep value_loaded
  // false so the module retries instead of publishing a spurious reset.
  if (!FileFS.exists(valuePath) && !FileFS.exists(backupPath))
  {
    File fresh = FileFS.open(valuePath, "w");
    if (fresh)
    {
      fresh.println(0);
      fresh.close();
      reacalc = 0;
      value_loaded = true;
      return;
    }
    to_debug(3, name, "Failed to create initial value file; retrying");
    return;
  }

  to_debug(3, name, "Saved total unreadable; retrying");
}

void CounterModule::inc_count()
{
  if (min_pulse_interval_us > 0)
  {
    unsigned long now_us = micros();
    if (_has_last_pulse && (unsigned long)(now_us - _last_pulse_us) < min_pulse_interval_us)
    {
      _rejected_pulses++;
      return;
    }
    _last_pulse_us = now_us;
    _has_last_pulse = true;
  }
  _count++;
}

bool CounterModule::save()
{
  DynamicJsonDocument root(1024);

  root["interval"] = interval;
  root["division"] = division;
  root["rate_division"] = rate_division;
  root["average_samples"] = average_samples;
  root["min_delta"] = min_delta;
  root["max_delta"] = max_delta;
  root["min_delta_to_save"] = min_delta_to_save;
  root["min_time_to_save"] = min_time_to_save;
  root["addr_counter"] = addr_counter;
  root["addr_reacalc"] = addr_reacalc;
  root["addr_rate"] = addr_rate;
  root["addr_rate_raw"] = addr_rate_raw;

  trySave("Counter save config", "/config/" + url + ".json", root);
  return true;
}

bool CounterModule::load()
{
  tryLoad("Counter load config", "/config/" + url + ".json", root, 1024);

  loadInt(interval, "interval", root);
  loadFloat(division, "division", root);
  loadFloat(rate_division, "rate_division", root);
  loadInt(average_samples, "average_samples", root);
  loadInt(min_delta, "min_delta", root);
  loadInt(max_delta, "max_delta", root);
  loadInt(min_delta_to_save, "min_delta_to_save", root);
  loadInt(min_time_to_save, "min_time_to_save", root);
  loadStr(addr_counter, "addr_counter", root);
  loadStr(addr_reacalc, "addr_reacalc", root);
  loadStr(addr_rate, "addr_rate", root);
  loadStr(addr_rate_raw, "addr_rate_raw", root);

  if (interval < MIN_INTERVAL)
    interval = MIN_INTERVAL;
  if (division == 0)
    division = 1;
  if (rate_division == 0)
    rate_division = 1;
  if (average_samples < 1)
    average_samples = 1;
  if (average_samples > MAX_AVERAGE_SAMPLES)
    average_samples = MAX_AVERAGE_SAMPLES;

  return true;
}

void CounterModule::loop()
{
  if (is_loading > 0)
  {
    is_loading--;
    if (is_loading == 0)
    {
      if (!value_loaded)
      {
        init();
        is_loading = 1;
        return;
      }
      pub_value(addr_reacalc, String(reacalc));
      pub_value(addr_counter, String(_count));

      ModelSetLocalStart(url + ".counter", String(_count));
      ModelSetLocalStart(url + ".reacalc", String(reacalc));
    }
  }
}

bool CounterModule::sensor()
{
  if (!value_loaded)
  {
    init();
    return false;
  }

  if (last_send > millis())
    return false;

  unsigned long now = millis();
  unsigned long elapsed = now - last_rate_time;
  if (elapsed == 0)
    return false;
  last_rate_time = now;

  if (
      ((last_time > 0) && (last_time + min_time_to_save * 1000 < millis())) ||
      (_count > last_save_counter + min_delta_to_save))
  {
    last_time = 0;
    last_save_counter = _count;

    // Atomic save: write to .tmp → verify → rotate current to .bak → rename
    // .tmp over current. Prevents the previous failure mode where a power
    // loss between truncate ("w" mode) and the actual write left the primary
    // file empty, which HA then interpreted as a counter reset on the next
    // boot, inflating `total_increasing` statistics by the subsequent climb.
    String valuePath = "/values/" + url + ".txt";
    String backupPath = "/values/" + url + ".bak";
    String tempPath = "/values/" + url + ".tmp";

    File tempFile = FileFS.open(tempPath, "w");
    if (!tempFile)
    {
      to_debug(3, name, "Failed to open value tmp for write");
    }
    else
    {
      tempFile.println(reacalc);
      tempFile.close();

      // Verify the write before promoting it to primary.
      float check = 0;
      if (!counter_read_value_file(tempPath, check))
      {
        to_debug(3, name, "Value tmp verify failed; discarding");
        FileFS.remove(tempPath);
      }
      else
      {
        if (FileFS.exists(valuePath))
        {
          FileFS.remove(backupPath);
          FileFS.rename(valuePath, backupPath);
        }
        if (!FileFS.rename(tempPath, valuePath))
        {
          to_debug(3, name, "Value rename failed; discarding tmp");
          FileFS.remove(tempPath);
        }
      }
    }
  }

  unsigned long cnt_delta = _count - _count_last;
  _count_last = _count;

  bool valid_delta = cnt_delta >= min_delta && cnt_delta <= max_delta;
  if (valid_delta && cnt_delta > 0)
  {
    last_time = now;
    reacalc += cnt_delta / division;
  }

  rate_raw = valid_delta ? cnt_delta * 60000.0f / elapsed : 0;
  rate_samples[rate_sample_pos] = rate_raw;
  rate_sample_pos = (rate_sample_pos + 1) % average_samples;
  if (rate_sample_count < average_samples)
    rate_sample_count++;
  float rate_sum = 0;
  for (byte i = 0; i < rate_sample_count; i++)
    rate_sum += rate_samples[i];
  rate_average = rate_sample_count ? rate_sum / rate_sample_count : 0;
  rate = rate_average / rate_division;

  last_send = now + interval * 1000;

  pub_value(addr_reacalc, String(reacalc));
  pub_value(addr_counter, String(_count));
  pub_value(addr_rate_raw, String(rate_raw));
  pub_value(addr_rate, String(rate));

  ModelSetLocalStart(url + ".counter", String(_count));
  ModelSetLocalStart(url + ".reacalc", String(reacalc));
  ModelSetLocalStart(url + ".rate_raw", String(rate_raw));
  ModelSetLocalStart(url + ".rate", String(rate));

  return true;
}

bool CounterModule::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(2048);

  if (server.hasArg("interval"))
  {
    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = MIN_INTERVAL;

    division = StringToFloat(server.arg("division"));
    rate_division = StringToFloat(server.arg("rate_division"));
    byte new_average_samples = StringToInt(server.arg("average_samples"));
    if (rate_division == 0) rate_division = 1;
    if (new_average_samples < 1) new_average_samples = 1;
    if (new_average_samples > MAX_AVERAGE_SAMPLES) new_average_samples = MAX_AVERAGE_SAMPLES;
    if (new_average_samples != average_samples)
    {
      average_samples = new_average_samples;
      rate_sample_pos = 0;
      rate_sample_count = 0;
      rate_average = 0;
    }
    min_delta = StringToInt(server.arg("min_delta"));
    max_delta = StringToInt(server.arg("max_delta"));
    min_delta_to_save = StringToInt(server.arg("min_delta_to_save"));
    min_time_to_save = StringToInt(server.arg("min_time_to_save"));
    addr_counter = server.arg("addr_counter");
    addr_reacalc = server.arg("addr_reacalc");

    if (server.arg("reculc_set").length() > 0)
    {
      last_time = millis();
      reacalc = StringToFloat(server.arg("reculc_set"));
    }
  }

  root["title"] = name;
  root["url"] = "/" + url;
  root["interval"] = interval;
  root["division"] = division;
  root["rate_division"] = rate_division;
  root["average_samples"] = average_samples;
  root["min_delta"] = min_delta;
  root["max_delta"] = max_delta;
  root["min_delta_to_save"] = min_delta_to_save;
  root["min_time_to_save"] = min_time_to_save;
  root["addr_counter"] = addr_counter;
  root["addr_reacalc"] = addr_reacalc;
  root["count"] = _count;
  root["reacalc"] = reacalc;
  root["rate_raw"] = rate_raw;
  root["rate_average"] = rate_average;
  root["rate"] = rate;
  root["rejected_pulses"] = _rejected_pulses;

  if (server.hasArg("interval"))
  {
    if (!save())
    {
      root["err"] = "Data updated error.";
    }
    else
    {
      root["msg"] = "Data updated.";
    }
  }

  String out;
  serializeJson(root, out);
  server.send(200, "text/html", out);
  return true;
}

void CounterModule::val(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name;
  data["href"] = "/#" + url;

  JsonArray array2 = data.createNestedArray("data");
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".counter";
    data["title"] = name + " pulses since boot";
    data["type"] = "in.analog";
    data["val"] = _count;
    data["mqtt"] = addr_counter;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".reacalc";
    data["title"] = name + " saved total";
    data["type"] = "in.analog";
    data["val"] = reacalc;
    data["mqtt"] = addr_reacalc;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".rate";
    data["title"] = name + " average";
    data["type"] = "in.analog";
    data["val"] = rate;
    data["unit"] = rate_unit;
    data["mqtt"] = addr_rate;
  }
  {
    JsonObject data = array2.createNestedObject();
    data["code"] = url + ".rate_raw";
    data["title"] = name + " raw CPM";
    data["type"] = "in.analog";
    data["val"] = rate_raw;
    data["unit"] = rate_raw_unit;
    data["mqtt"] = addr_rate_raw;
  }
}

void CounterModule::haDiscovery(bool remove)
{
#if defined(HA_DISCOVERY) && defined(MQTT_CLIENT)
  String objectBase = url;
  objectBase.replace("-", "_");
  const String objectIds[] = {objectBase + "_total", objectBase + "_rate", objectBase + "_rate_raw"};
  const String topics[] = {addr_reacalc, addr_rate, addr_rate_raw};
  const String names[] = {name + " total", name + " average", name + " raw CPM"};
  const String units[] = {total_unit, rate_unit, rate_raw_unit};
  for (byte i = 0; i < COUNT(objectIds); i++)
  {
    if (remove)
    {
      haDiscoveryRemove("sensor", objectIds[i]);
      continue;
    }
    if (!topics[i].startsWith("m"))
    {
      // The address may have changed from MQTT to local processing. Remove
      // the previously retained Discovery entity instead of leaving it stale.
      haDiscoveryRemove("sensor", objectIds[i]);
      continue;
    }
    DynamicJsonDocument discovery(512);
    discovery["name"] = names[i];
    discovery["state_topic"] = topics[i].substring(1);
    discovery["unit_of_measurement"] = units[i];
    discovery["state_class"] = i == 0 ? "total_increasing" : "measurement";
    if (i == 0 && ha_device_class.length() > 0)
      discovery["device_class"] = ha_device_class;
    haDiscoveryPublish("sensor", objectIds[i], discovery, objectBase, name);
  }
#endif
}

void CounterModel_init()
{
  const uint8_t counter_pins[] = COUNTER_PINS;
#ifdef COUNTER_NAME
  const String counter_name[] = COUNTER_NAME;
#endif
#ifdef COUNTER_MODE
  const int counter_mode[] = COUNTER_MODE;
#endif

  for (uint8_t i = 0; i < COUNT(counter_pins); i++)
  {
#ifdef COUNTER_NAME
#ifdef COUNTER_MODE
    addModel(new CounterModule(counter_pins[i], counter_name[i], counter_mode[i], i));
#else
    addModel(new CounterModule(counter_pins[i], counter_name[i], FALLING, i));
#endif
#else
#ifdef COUNTER_MODE
    addModel(new CounterModule(counter_pins[i], "counter", counter_mode[i], i));
#else
    addModel(new CounterModule(counter_pins[i], "counter", FALLING, i));
#endif
#endif
  }
}
