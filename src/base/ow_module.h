OWModule::OWModule(OneWire ds_, byte *addr_, JsonVariant conf) : ds(ds_)
{
  for (int i = 0; i < 8; i++)
  {
    addr[i] = addr_[i];
  }
}

bool OWModule::is_this(byte *addr_)
{
  for (int i = 0; i < 8; i++)
  {
    if (addr[i] != addr_[i])
      return false;
  }

  return true;
}

void OWModule::selectThis()
{
  ds.reset();
  ds.select(addr);
}

void OWModule::getAddr(JsonVariant &data)
{
  JsonArray a = data.createNestedArray("addr");
  for (int j = 0; j < 8; j++)
  {
    a.add(addr[j]);
  }
}