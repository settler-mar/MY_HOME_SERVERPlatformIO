#ifndef MY_HOME_METER_RETRY_H
#define MY_HOME_METER_RETRY_H

#include <stdint.h>

#if defined(ENABLE_ADAPTIVE_METER_POLL) && defined(RS485_SHARED_BUS) && defined(KWS306L_SERIAL) && defined(TAC11xx_SERIAL)
static bool meterProbeSent;
#endif

#ifdef ENABLE_ADAPTIVE_METER_POLL
struct MeterReadStats
{
  uint32_t requests = 0, timeouts = 0, wait_ms = 0;

  void record(uint32_t elapsed, bool silent)
  {
    ++requests;
    wait_ms += elapsed;
    if (silent) ++timeouts;
  }
};
#ifdef TAC11xx_SERIAL
static MeterReadStats tacReadStats;
#endif
#ifdef KWS306L_SERIAL
static MeterReadStats kwsReadStats;
#endif
#endif

struct RetrySchedule
{
  uint16_t first = 3, next = 15, limit = 60;

  bool set(int a, int b, int c)
  {
    if (a < 1 || a > b || b > c || c > 3600) return false;
    first = a;
    next = b;
    limit = c;
    return true;
  }
};

static RetrySchedule retrySchedule;

struct MeterRetry
{
  uint32_t failed_ms = 0;
  uint8_t stage = 0;

  bool due(uint32_t now, uint32_t period_ms) const
  {
    const uint32_t elapsed = now - failed_ms;
    if (!stage) return true;
    const uint16_t seconds = stage == 1 ? retrySchedule.first :
                             stage == 2 ? retrySchedule.next : retrySchedule.limit;
    return elapsed >= seconds * 1000UL && elapsed >= period_ms;
  }

  void failed(uint32_t now)
  {
    failed_ms = now;
    if (stage < 3) ++stage;
  }

  void reset()
  {
    stage = 0;
  }
};

template <uint8_t Count>
struct MeterRetryList
{
  MeterRetry retry[Count];
  uint32_t last_ms = 0;
  uint8_t cursor = 0;
  bool started = false;
#if defined(ENABLE_ADAPTIVE_METER_POLL) && defined(RS485_SHARED_BUS) && defined(KWS306L_SERIAL) && defined(TAC11xx_SERIAL)
  bool yield_probe = false;
#endif

  void reset()
  {
    for (auto &item : retry)
      item.reset();
    cursor = 0;
    started = false;
  }

  // Пропуск доступного адреса не расходует интервал проверки шины.
  template <typename Valid>
  uint8_t nextDue(uint32_t now, uint32_t period_ms, uint8_t count, const bool *online, Valid valid,
                  uint32_t address_period_ms = 0)
  {
#if defined(ENABLE_ADAPTIVE_METER_POLL) && defined(RS485_SHARED_BUS) && defined(KWS306L_SERIAL) && defined(TAC11xx_SERIAL)
    // После тайм-аута второй модуль должен получить ход даже при коротком периоде.
    if (yield_probe)
    {
      yield_probe = false;
      return count;
    }
    if (meterProbeSent)
      return count;
#endif
    if (!period_ms || count > Count || (started && now - last_ms < period_ms))
      return count;
    if (address_period_ms < period_ms)
      address_period_ms = period_ms;
    for (uint8_t n = 0; n < count; n++)
    {
      if (cursor >= count)
        cursor = 0;
      uint8_t i = cursor++;
      if (online[i] || !retry[i].due(now, address_period_ms) || !valid(i))
        continue;
#if defined(ENABLE_ADAPTIVE_METER_POLL) && defined(RS485_SHARED_BUS) && defined(KWS306L_SERIAL) && defined(TAC11xx_SERIAL)
      meterProbeSent = true;
      yield_probe = true;
#endif
      last_ms = now;
      started = true;
      return i;
    }
    return count;
  }
};

#endif
