#pragma once

// В старом файле номер строки задаёт слот. Отключённая строка сохраняет владельца.
template<size_t N>
static bool loadMeterSlots(JsonDocument &root, JsonArray rows, byte (&owners)[N], byte (&order)[N])
{
  if (rows.isNull() || rows.size() > N) return false;
  const bool legacy = !root.containsKey("slot_version");
  if (!legacy && (!root["slot_version"].is<byte>() || root["slot_version"] != 1))
    return false;
  byte occupied[31] = {};
  byte index = 0;
  byte prepared[N] = {};
  memset(order, 255, N);
  for (JsonObjectConst item : rows)
  {
    if (index >= N || item.isNull()) return false;
    const byte address = item["addr"].as<byte>();
    if (legacy)
    {
      if (item.containsKey("slot") || item.containsKey("slot_owner")) return false;
    }
    else if (!item["slot"].is<byte>() || !item["slot_owner"].is<byte>())
      return false;
    const byte slot = legacy ? index : item["slot"].as<byte>();
    if (slot >= rows.size() || order[slot] != 255) return false;
    if (!legacy && (!item["addr"].is<byte>() || address > 247)) return false;
    const byte owner = legacy ? address : item["slot_owner"].as<byte>();
    if (owner > 247 || (address && owner != address)) return false;
    if (owner)
    {
      byte mask = 1U << (owner & 7);
      if (occupied[owner >> 3] & mask) return false;
      occupied[owner >> 3] |= mask;
    }
    order[slot] = index++;
    prepared[slot] = owner;
  }
  if (index != rows.size()) return false;
  memcpy(owners, prepared, N);
  return true;
}

// Входные адреса и столбцы проверяет validMeterForm. Изменяем только копию настроек.
template<size_t N, size_t P>
static const char *prepareMeterSlots(JsonDocument &root, JsonArray rows, bool tac)
{
  static_assert(N && N <= 255 && P <= 64, "Meter limits");
  byte addresses[N] = {}, slots[N], count = 0, explicitCount = 0;
  memset(slots, 255, sizeof(slots));
  if (rows.isNull() || rows.size() > N) return "METER_CONFIG_SIZE";
  const byte previous = rows.size();
  const char *conflict = "METER_SLOT_CONFLICT";
  for (int i = 0; i < server.args(); ++i)
  {
    String field = server.argName(i);
    if (field.endsWith("[]")) field = field.substring(0, field.length() - 2);
    if (field == (tac ? "tac_addr" : "kws_addr"))
    {
      if (count == N) return conflict;
      addresses[count++] = server.arg(i).toInt();
    }
    if (field == "meter_slot")
    {
      String value = server.arg(i);
      if (explicitCount == N || !parseByteField(value, 0, value.length(), 255, slots[explicitCount]))
        return conflict;
      ++explicitCount;
    }
  }
  if (!count || (explicitCount && explicitCount != count)) return conflict;

  // Явный номер разрешает смену адреса того же прибора. 255 означает новую строку.
  bool used[N] = {};
  for (byte i = 0; i < count; ++i)
  {
    byte &slot = slots[i];
    if (addresses[i])
      for (byte j = 0; j < previous; ++j)
        if (rows[j]["slot_owner"] == addresses[i])
        {
          if (explicitCount ? slot != j : rows[j]["addr"] == 0) return conflict;
          slot = j;
          break;
        }
    if (slot == 255) continue;
    if (slot >= previous || used[slot]) return conflict;
    if (addresses[i] && rows[slot]["addr"] == 0 && rows[slot]["slot_owner"] != 0 &&
        rows[slot]["slot_owner"] != addresses[i])
      return conflict;
    used[slot] = true;
  }
  // Сначала назначаем свободные слоты приборам. Пустые поля формы заполняем после них.
  bool freeSlot[N] = {};
  for (byte j = 0; j < previous; ++j)
    freeSlot[j] = rows[j]["slot_owner"] == 0;
  for (byte pass = 0; pass < 2; ++pass)
  {
    for (byte i = 0; i < count; ++i)
    {
      if ((addresses[i] == 0) != (pass == 1)) continue;
      byte &slot = slots[i];
      if (slot == 255)
      {
        const bool empty = !addresses[i] && !explicitCount;
        if (empty && i < previous && !used[i]) slot = i;
        else
          for (byte j = 0; j < previous; ++j)
            if (!used[j] && (freeSlot[j] || empty))
            {
              slot = j;
              break;
            }
      }
      if (slot == 255)
      {
        if (rows.size() >= N) return "NO_FREE_SLOT";
        slot = rows.size();
        JsonObject row = rows.createNestedObject();
        if (row.isNull()) return "METER_CONFIG_SIZE";
        row["slot"] = slot;
        row["slot_owner"] = addresses[i];
        if (tac) row["device_type"] = 0;
      }
      used[slot] = true;
      rows[slot]["addr"] = addresses[i];
      if (addresses[i]) rows[slot]["slot_owner"] = addresses[i];
    }
  }
  for (byte j = 0; j < previous; ++j)
    if (!used[j]) rows[j]["addr"] = 0;

  byte types = 0, groups = 0, params[P] = {};
  for (int i = 0; i < server.args(); ++i)
  {
    String field = server.argName(i);
    if (field.endsWith("[]")) field = field.substring(0, field.length() - 2);
    const String value = server.arg(i);
    if (tac && field == "tac_device_type")
    {
      if (types >= count) return conflict;
      const byte slot = slots[types++];
      if (slot < previous && !freeSlot[slot] && rows[slot]["device_type"] != value.toInt()) return conflict;
      rows[slot]["device_type"] = value.toInt();
    }
    else if (tac && field == "tac_group")
    {
      if (groups >= count) return conflict;
      rows[slots[groups++]]["group"] = value.toInt();
    }
    else if (field.startsWith(tac ? "tac_param_" : "kws_param_"))
    {
      const byte index = field.substring(10).toInt();
      if (index >= P || params[index] >= count) return conflict;
      rows[slots[params[index]++]]["param_" + String(index)] = value.toInt();
    }
    else if (field == "read_period" || field == "try_offline_check" ||
             field == "chech_offline_by_param" || field == "chech_offline_period")
      root[field] = value.toInt();
  }
  if (root.overflowed()) return "METER_CONFIG_SIZE";
  byte owners[N], order[N];
  return loadMeterSlots(root, rows, owners, order) ? nullptr : conflict;
}
