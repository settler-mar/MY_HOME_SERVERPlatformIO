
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
#include "counter_rtc.h"
#include <errno.h>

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
  bool saveValue(double value);
  void retain();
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
  double reacalc = 0;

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
  byte channel = 0;
  bool from_backup = false;
  bool sampled = false;
  bool retry = false;
  bool use_limits = false;
  uint32_t save_min_s = 0;
  uint32_t save_max_s = 0;
  uint32_t save_max_pulses = 0;
  uint32_t first_change = 0;
  uint32_t last_save = 0;
  uint32_t last_attempt = 0;
  uint64_t pending = 0;
  uint32_t generation = 0;
  double primary = 0;

  unsigned long last_rate_time = 0;

};

CounterModule::CounterModule(uint8_t pin, String name_, int mode, byte configIndex)
{
  channel = configIndex;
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
  load();
  init();
  configJson();
  last_rate_time = millis();
  to_debug(2, "Counter init", name_);
}

bool CounterModule::configJson()
{
  tryLoad("COUNTER page", "/pages_base/blank.json", JSON, 2560);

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

  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Minimum save interval, s";
    data["name"] = "save_min_s";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Maximum unsaved time, s (0 = legacy)";
    data["name"] = "save_max_s";
  }
  {
    JsonObject data = JSON["data"].createNestedObject();
    data["type"] = "input";
    data["title"] = "Maximum unsaved pulses (0 = legacy)";
    data["name"] = "save_max_pulses";
  }

  StorageWrite stats(StoragePages);
  configFile = FileFS.open("/pages/" + url + ".json", "w");
  if (!configFile)
  {
    to_debug(3, "Failed to open JSON file for writing");
    return false;
  }
  size_t written = serializeJson(JSON, configFile);
  configFile.close();
  size_t expected = measureJson(JSON);
  stats.bytes(written, expected);
  if (written != expected || JSON.overflowed())
    return false;
  stats.success();
  return true;
}

static bool counter_parse_total(const char *text, double &out)
{
  char *end;
  errno = 0;
  double value = strtod(text, &end);
  if ((errno == ERANGE && value == 0) || end == text || !isfinite(value) || value < 0)
    return false;
  while (*end == ' ' || *end == '\r' || *end == '\n' || *end == '\t')
    end++;
  if (*end)
    return false;
  out = value;
  return true;
}

static bool counter_read_value_file(const String &path, double &out, bool *unavailable = nullptr)
{
  if (!FileFS.exists(path))
    return false;
  File file = FileFS.open(path, "r");
  if (!file)
  {
    if (unavailable)
      *unavailable = true;
    return false;
  }
  char text[64];
  size_t size = file.size();
  bool valid_size = size && size < sizeof(text);
  size_t read = valid_size ? file.readBytes(text, size) : 0;
  file.close();
  if (valid_size && read != size && unavailable)
    *unavailable = true;
  if (!valid_size || read != size || memchr(text, 0, size))
    return false;
  text[size] = 0;
  return counter_parse_total(text, out);
}

bool CounterModule::saveValue(double value)
{
  if (counterArchiveChanged[channel] || !isfinite(value) || value < 0)
    return false;
  StorageWrite stats(StorageCounter);
  String base = "/values/" + url;
  String path = base + ".txt";
  String backup = base + ".bak";
  String temp = base + ".tmp";
  char text[32];
  int length = snprintf(text, sizeof(text), "%.17g\r\n", value);
  if (length <= 0 || size_t(length) >= sizeof(text) ||
      path.length() != url.length() + 12 || backup.length() != path.length() || temp.length() != path.length())
    return false;
  File file = FileFS.open(temp, "w");
  if (!file)
    return false;
  size_t written = file.write((const uint8_t *)text, length);
  stats.bytes(written, length);
  file.close();

  double check;
  bool valid = written == size_t(length) && counter_read_value_file(temp, check) && check == value;
  // Never rotate an unreadable primary over the backup used at startup.
  if (valid && !from_backup && FileFS.exists(path))
  {
    valid = counter_read_value_file(path, check) && check == primary;
    if (valid)
    {
      FileFS.remove(backup);
      stats.renameAttempt();
      valid = FileFS.rename(path, backup);
      from_backup = valid;
    }
  }
  if (valid)
    stats.renameAttempt();
  if (!valid || !FileFS.rename(temp, path))
  {
    if (from_backup && !FileFS.exists(path))
    {
      stats.renameAttempt();
      if (FileFS.rename(backup, path))
        from_backup = false;
    }
    FileFS.remove(temp);
    return false;
  }
  stats.success();
  primary = value;
  from_backup = false;
  pending = 0;
  retry = false;
  last_save = millis();
  if (generation)
  {
    CounterSnapshot empty = {};
    counterSnapshotIO(channel, empty, true);
    generation = 0;
  }
  return true;
}

void CounterModule::retain()
{
  if (!use_limits || from_backup || counterArchiveChanged[channel])
    return;
  if (++generation == 0)
    generation = 1;
  CounterSnapshot snapshot = {0x43540002, counterRtcPins[channel], channel, uint32_t(pending >> 32),
                              generation, division, {}, uint32_t(pending), 0};
  memcpy(snapshot.primary, &primary, sizeof(primary));
  snapshot.checksum = snapshot.crc();
  counterSnapshotIO(channel, snapshot, true);
}

void CounterModule::init()
{
  String valuePath = "/values/" + url + ".txt";
  String backupPath = "/values/" + url + ".bak";

  bool unavailable = false;
  bool valid = counter_read_value_file(valuePath, primary, &unavailable);
  if (unavailable && counterWarmStart())
    return;
  CounterSnapshot snapshot = {};
  if (counterSnapshotIO(channel, snapshot, false) && snapshot.format)
  {
    CounterSnapshot empty = {};
    if (!counterSnapshotIO(channel, empty, true))
      snapshot.format = 0;
  }
  else
    snapshot.format = 0;
  if (unavailable)
    return;
  if (valid)
  {
    reacalc = primary;
    value_loaded = true;
    if (!use_limits || !counterWarmStart() || counterArchiveChanged[channel] ||
        !snapshot.generation || snapshot.division != division || snapshot.checksum != snapshot.crc())
      return;
    uint64_t pulses = 0;
    if (snapshot.format == 0x43540002)
    {
      if (snapshot.channel != channel || snapshot.pin != counterRtcPins[channel] ||
          memcmp(snapshot.primary, &primary, sizeof(primary)))
        return;
      pulses = (uint64_t(snapshot.pulsesHigh) << 32) | snapshot.pulses;
    }
    else if (snapshot.format == 0x43540001)
    {
      // In v1 the two totals were floats. Recover the exact pending pulse count.
      struct {
        uint32_t format, pin, channel, generation;
        float division, primary, total;
        uint32_t pulses, checksum;
      } old;
      static_assert(sizeof(old) == sizeof(snapshot), "Counter RTC v1 size");
      memcpy(&old, &snapshot, sizeof(old));
      if (old.channel != channel || old.pin != counterRtcPins[channel] ||
          old.primary != float(primary) || !isfinite(old.total) || old.total < old.primary)
        return;
      pulses = old.pulses;
    }
    if (pulses)
    {
      pending = pulses;
      reacalc = primary + double(pending) / division;
      generation = snapshot.generation;
      // Elapsed time before reboot is unknown. Save at the next sample.
      retry = true;
      last_attempt = millis() - 10000UL;
      retain();
    }
    return;
  }

  if (counter_read_value_file(backupPath, primary))
  {
    reacalc = primary;
    from_backup = true;
    value_loaded = true;
    to_debug(3, name, "Primary total unreadable, restored from backup");
    return;
  }

  if (!FileFS.exists(valuePath) && !FileFS.exists(backupPath) && saveValue(0))
  {
    value_loaded = true;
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
  root["save_min_s"] = save_min_s;
  root["save_max_s"] = save_max_s;
  root["save_max_pulses"] = save_max_pulses;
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
  const float defaultDivision = division;
  loadFloat(division, "division", root);
  loadFloat(rate_division, "rate_division", root);
  loadInt(average_samples, "average_samples", root);
  loadInt(min_delta, "min_delta", root);
  loadInt(max_delta, "max_delta", root);
  loadInt(min_delta_to_save, "min_delta_to_save", root);
  loadInt(min_time_to_save, "min_time_to_save", root);
  save_min_s = root["save_min_s"] | 0U;
  save_max_s = root["save_max_s"] | 0U;
  save_max_pulses = root["save_max_pulses"] | 0U;
  if (save_min_s > 2147483 || save_max_s > 2147483 || save_max_pulses > INT32_MAX ||
      !save_max_s || !save_max_pulses)
    save_min_s = save_max_s = save_max_pulses = 0;
  use_limits = save_max_s && save_max_pulses;
  loadStr(addr_counter, "addr_counter", root);
  loadStr(addr_reacalc, "addr_reacalc", root);
  loadStr(addr_rate, "addr_rate", root);
  loadStr(addr_rate_raw, "addr_rate_raw", root);

  if (interval < MIN_INTERVAL)
    interval = MIN_INTERVAL;
  if (division == 0)
    division = 1;
  if (!isfinite(division) || division < 0)
    division = isfinite(defaultDivision) && defaultDivision > 0 ? defaultDivision : 1;
  if (rate_division == 0)
    rate_division = 1;
  if (average_samples < 1)
    average_samples = 1;
  if (average_samples > MAX_AVERAGE_SAMPLES)
    average_samples = MAX_AVERAGE_SAMPLES;

  return true;
}

static String counter_total_text(double value)
{
  if (!isfinite(value) || value < 0)
    return "";
  char text[48];
  int length = snprintf(text, sizeof(text), "%.2f", value);
  if (length <= 0 || size_t(length) >= sizeof(text))
    return "";
  return text;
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
        is_loading = 1;
        return;
      }
      const String total = counter_total_text(reacalc);
      if (total.length())
        pub_value(addr_reacalc, total);
      pub_value(addr_counter, String(_count));

      ModelSetLocalStart(url + ".counter", String(_count));
      if (total.length())
        ModelSetLocalStart(url + ".reacalc", total);
    }
  }
}

bool CounterModule::sensor()
{
  if (!value_loaded)
  {
    if (millis() - last_attempt >= 10000UL)
    {
      last_attempt = millis();
      init();
    }
    return false;
  }

  uint32_t now = millis();
  uint32_t elapsed = now - last_rate_time;
  if (!elapsed || (sampled && elapsed < uint32_t(interval) * 1000UL))
    return false;
  sampled = true;
  last_rate_time = now;

  const uint32_t count = _count;
  uint32_t cnt_delta = count - _count_last;
  _count_last = count;

  bool valid_delta = cnt_delta >= min_delta && cnt_delta <= max_delta;
  if (valid_delta && cnt_delta > 0)
  {
    if (!pending)
      first_change = now;
    last_time = now;
    pending += cnt_delta;
    reacalc = primary + double(pending) / division;
    retain();
  }

  if (pending && !counterArchiveChanged[channel])
  {
    bool idle = now - last_time > min_time_to_save * 1000UL;
    bool due = idle || pending > min_delta_to_save;
    if (use_limits)
      due = (now - first_change) / 1000UL >= save_max_s || pending >= save_max_pulses ||
            ((now - last_save) / 1000UL >= save_min_s && due);
    if (retry ? now - last_attempt >= 10000UL : due)
    {
      last_attempt = now;
      if (reacalc == primary || !saveValue(reacalc))
      {
        retry = true;
        to_debug(3, name, "Counter total not saved; retrying");
      }
    }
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

  const String total = counter_total_text(reacalc);
  if (total.length())
    pub_value(addr_reacalc, total);
  pub_value(addr_counter, String(_count));
  pub_value(addr_rate_raw, String(rate_raw));
  pub_value(addr_rate, String(rate));

  ModelSetLocalStart(url + ".counter", String(_count));
  if (total.length())
    ModelSetLocalStart(url + ".reacalc", total);
  ModelSetLocalStart(url + ".rate_raw", String(rate_raw));
  ModelSetLocalStart(url + ".rate", String(rate));

  return true;
}

static int counter_limit(const char *key, uint32_t previous)
{
  if (!server.hasArg(key))
    return previous;
  String text = server.arg(key);
  char *end;
  errno = 0;
  long value = strtol(text.c_str(), &end, 10);
  if (errno == ERANGE || end == text.c_str() || *end || value < 0 || value > INT32_MAX)
    return -1;
  return value;
}

static void counter_set_total(JsonObject object, const char *key, double value)
{
  // ArduinoJson rounds floating-point values to ten significant digits.
  if (value < 9007199254740992.0 && value == uint64_t(value))
    object[key] = uint64_t(value);
  else
  {
    char text[32];
    int length = snprintf(text, sizeof(text), "%.17g", value);
    if (isfinite(value) && length > 0 && size_t(length) < sizeof(text))
      object[key] = serialized(text);
    else
      object[key] = nullptr;
  }
}

bool CounterModule::config_http(String url_)
{
  if (url_ != "/" + url)
    return false;

  DynamicJsonDocument root(2048);

  if (server.hasArg("interval"))
  {
    const float newDivision = StringToFloat(server.arg("division"));
    const bool correct = server.arg("reculc_set").length() > 0;
    double total = 0;
    int pause = counter_limit("save_min_s", save_min_s);
    int age = counter_limit("save_max_s", save_max_s);
    int limit = counter_limit("save_max_pulses", save_max_pulses);
    if (!isfinite(newDivision) || newDivision <= 0 || pause < 0 || age < 0 ||
        pause > 2147483 || age > 2147483 || limit < 0 || ((age == 0) != (limit == 0)) ||
        (correct && !counter_parse_total(server.arg("reculc_set").c_str(), total)))
    {
      server.send(400, "application/json", "{\"err\":\"Invalid counter settings\"}");
      return true;
    }
    const uint32_t correction_count = _count;
    if (!correct && newDivision != division && correction_count != _count_last)
    {
      server.send(409, "application/json", "{\"err\":\"Wait for the next counter sample\"}");
      return true;
    }
    if (correct && generation)
    {
      CounterSnapshot empty = {};
      counterSnapshotIO(channel, empty, true);
    }
    const bool flush = !correct && pending && (newDivision != division || !age);
    if (counterArchiveChanged[channel] || (flush && reacalc == primary) ||
        ((correct || flush) && !saveValue(correct ? total : reacalc)))
    {
      if (correct && generation)
        retain();
      server.send(500, "application/json", "{\"err\":\"Counter total not saved\"}");
      return true;
    }
    if (correct)
    {
      _count_last = correction_count;
      reacalc = total;
      value_loaded = true;
    }
    save_min_s = pause;
    save_max_s = age;
    save_max_pulses = limit;
    use_limits = age && limit;
    interval = StringToInt(server.arg("interval"));
    if (interval < MIN_INTERVAL)
      interval = MIN_INTERVAL;

    division = newDivision;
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
  root["save_min_s"] = save_min_s;
  root["save_max_s"] = save_max_s;
  root["save_max_pulses"] = save_max_pulses;
  root["addr_counter"] = addr_counter;
  root["addr_reacalc"] = addr_reacalc;
  root["count"] = _count;
  if (value_loaded)
    counter_set_total(root.as<JsonObject>(), "reacalc", reacalc);
  else
    root["reacalc"] = nullptr;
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
    if (value_loaded)
      counter_set_total(data, "val", reacalc);
    else
      data["val"] = nullptr;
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
