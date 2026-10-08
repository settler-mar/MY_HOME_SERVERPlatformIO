// Trimmed-mean rolling filter.
//
// Keeps a sliding window of `depth` samples. On every new value emits the
// arithmetic mean of the middle (depth − trim_lo − trim_hi) samples, i.e.
// discarding the `trim_lo` smallest and `trim_hi` largest in the window.
// Useful for Geiger-like noisy streams where occasional spikes should not
// shift the reported level.
class RSTrimMeanModel : public ReSenderMod
{
public:
  RSTrimMeanModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "trim_mean";
  }
  void _dataIn(String val_s);
  void _setParams(String param);
  String _getParams();
  bool _isIntParam(String name);
  void getVal(JsonDocument &root);

private:
  static const byte MAX_DEPTH = 30;
  byte depth = 10;
  byte trim_lo = 2;
  byte trim_hi = 2;
  byte sample_count = 0;
  byte sample_pos = 0;
  float samples[MAX_DEPTH] = {};
  float value_out = 0;
};

bool RSTrimMeanModel::_isIntParam(String name)
{
  return name == "depth" || name == "trim_lo" || name == "trim_hi";
}

void RSTrimMeanModel::_setParams(String param)
{
  DynamicJsonDocument r(256);
  deserializeJson(r, param);
  loadInt(depth, "depth", r);
  loadInt(trim_lo, "trim_lo", r);
  loadInt(trim_hi, "trim_hi", r);
  if (depth < 1) depth = 1;
  if (depth > MAX_DEPTH) depth = MAX_DEPTH;
  // Guarantee at least one sample survives the trim.
  if ((int)trim_lo + (int)trim_hi >= (int)depth) {
    trim_lo = 0;
    trim_hi = 0;
  }
  sample_count = 0;
  sample_pos = 0;
}

String RSTrimMeanModel::_getParams()
{
  DynamicJsonDocument r(128);
  varToDict(depth, "depth", r);
  varToDict(trim_lo, "trim_lo", r);
  varToDict(trim_hi, "trim_hi", r);
  String out;
  serializeJson(r, out);
  return out;
}

void RSTrimMeanModel::_dataIn(String val_s)
{
  float value = StringToFloat(val_s);
  samples[sample_pos] = value;
  sample_pos = (sample_pos + 1) % depth;
  if (sample_count < depth)
    sample_count++;

  // Copy valid samples into a small stack buffer and sort to find trim window.
  float buf[MAX_DEPTH];
  for (byte i = 0; i < sample_count; i++)
    buf[i] = samples[i];
  // Insertion sort — small N, fine on ESP32.
  for (byte i = 1; i < sample_count; i++) {
    float k = buf[i];
    int j = i - 1;
    while (j >= 0 && buf[j] > k) { buf[j + 1] = buf[j]; j--; }
    buf[j + 1] = k;
  }

  // Scale trim to the window actually filled so the filter still produces
  // sensible output while the buffer is warming up.
  byte lo = trim_lo, hi = trim_hi;
  if ((int)lo + (int)hi >= (int)sample_count) {
    lo = 0;
    hi = 0;
  }
  byte start = lo;
  byte end = sample_count - hi;  // exclusive
  float sum = 0;
  byte cnt = 0;
  for (byte i = start; i < end; i++) { sum += buf[i]; cnt++; }
  value_out = cnt ? sum / cnt : value;
  String value_s(value_out, 4);
  send(addr_out, value_s);
  ModelSetLocalStart(url, value_s);
}

void RSTrimMeanModel::getVal(JsonDocument &root)
{
  JsonObject data = root.createNestedObject();
  data["title"] = name + " " + String(index);
  data["href"] = "/#" + url;
  data["type"] = "in.analog";
  data["val"] = value_out;
  data["code"] = url;
  data["mqtt"] = addr_out;
}
