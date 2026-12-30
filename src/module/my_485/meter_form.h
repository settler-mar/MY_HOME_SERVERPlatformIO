#pragma once

// Проверить все строки до сброса активной таблицы и настроек опроса.
static bool validMeterForm(bool tac, byte maxRows, byte params, BaseModule *owner,
                           const String &out_addr, const String &addr_send)
{
  byte rows = 0, types = 0, groups = 0;
  bool seenOut = false, seenSend = false;
  byte used[31] = {};
  byte counts[64] = {};
  if (params > sizeof(counts)) return false;
  for (int i = 0; i < server.args(); i++)
  {
    String field = server.argName(i);
    if (field == "out_addr[]" || field == "addr_send[]") return false;
    if (field == "out_addr" || field == "addr_send")
    {
      const bool output = field == "out_addr";
      bool &seen = output ? seenOut : seenSend;
      if (seen || server.arg(i) != (output ? out_addr : addr_send)) return false;
      seen = true;
      continue;
    }
    if (field.endsWith("[]"))
      field = field.substring(0, field.length() - 2);
    byte limit = 255;
    const bool address = field == (tac ? "tac_addr" : "kws_addr");
    if (address)
    {
      if (++rows > maxRows) return false;
      limit = 247;
    }
    else if (tac && field == "tac_device_type")
    {
      if (++types > maxRows) return false;
      limit = 1;
    }
    else if (tac && field == "tac_group")
    {
      if (++groups > maxRows) return false;
      limit = 3;
    }
    else if (field.startsWith(tac ? "tac_param_" : "kws_param_"))
    {
      byte index;
      if (!parseByteField(field, 10, field.length(), params - 1, index) || ++counts[index] > maxRows)
        return false;
      limit = 5;
    }
    else if (field == "read_period")
    {
      String period = server.arg(i);
      const unsigned maximum = tac ? INT32_MAX / (1000 / T_PERIOD) : 255;
      unsigned ticks = 0;
      for (size_t k = 0; k < period.length(); k++)
      {
        if (period[k] < '0' || period[k] > '9') return false;
        ticks = ticks * 10 + period[k] - '0';
        if (ticks > maximum) return false;
      }
      if (!ticks) return false;
      continue;
    }
    else if (field == "chech_offline_by_param")
      limit = params - 1;
    else if (field != "try_offline_check" && field != "chech_offline_period")
      continue;

    String text = server.arg(i);
    byte value;
    if (field == "chech_offline_by_param" && text == "255") continue;
    if (!parseByteField(text, 0, text.length(), limit, value)) return false;
    if (value && address)
    {
      byte mask = 1U << (value & 7);
      if ((used[value >> 3] & mask) || owner->otherBusOwner(value)) return false;
      used[value >> 3] |= mask;
    }
  }
  if (!rows || (types && types != rows) || (groups && groups != rows)) return false;
  for (byte i = 0; i < params; i++)
    if (counts[i] && counts[i] != rows) return false;
  return true;
}
