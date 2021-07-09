class RSTrigerModel : public ReSenderMod
{
public:
  RSTrigerModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode) {
    name = "triger";
  }
  void _dataIn(String val_s);

private:
  byte old_val = 0;
};

void RSTrigerModel::_dataIn(String val_s)
{
  old_val = old_val ? 0 : 255;
  send(addr_out, String(old_val));
}
