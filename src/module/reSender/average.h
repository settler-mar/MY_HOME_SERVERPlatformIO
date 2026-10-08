class RSAverageModel : public ReSenderMod
{
public:
  RSAverageModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode)
  {
    name = "average";
  }
  void _dataIn(String val_s);
  void _setParams(String param);
  String _getParams();
  bool _isIntParam(String name);

private:
  static const byte MAX_DEPTH = 30;
  byte depth = 5;
  byte sample_count = 0;
  byte sample_pos = 0;
  float samples[MAX_DEPTH] = {};
  float sum = 0;
};

bool RSAverageModel::_isIntParam(String name)
{
  return name == "depth";
}

void RSAverageModel::_setParams(String param)
{
  DynamicJsonDocument r(256);
  deserializeJson(r, param);
  loadInt(depth, "depth", r);
  if (depth < 1)
    depth = 1;
  if (depth > MAX_DEPTH)
    depth = MAX_DEPTH;

  sample_count = 0;
  sample_pos = 0;
  sum = 0;
}

String RSAverageModel::_getParams()
{
  DynamicJsonDocument r(128);
  varToDict(depth, "depth", r);

  String out;
  serializeJson(r, out);
  return out;
}

void RSAverageModel::_dataIn(String val_s)
{
  float value = StringToFloat(val_s);

  if (sample_count == depth)
    sum -= samples[sample_pos];
  else
    sample_count++;

  samples[sample_pos] = value;
  sum += value;
  sample_pos = (sample_pos + 1) % depth;

  send(addr_out, String(sum / sample_count));
}
