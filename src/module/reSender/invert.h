class RSInvertModel : public ReSenderMod {
public:
  RSInvertModel(String _addr, byte i, byte _mode) : ReSenderMod(_addr, i, _mode) {
    name = "invert";
  }
  void _dataIn(String val_s);

private:
};

void RSInvertModel::_dataIn(String val_s) {
  val_s = val_s == "255" ? "0" : "255";
  send(addr_out, val_s);
}
