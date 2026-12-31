#ifndef MY_485_CUSTOM_TRANSPORT_H
#define MY_485_CUSTOM_TRANSPORT_H

#include "rtu_codec.h"

// A single read transaction. MY_485 owns the UART and calls this state from its loop.
struct CustomModbusRead {
  enum class Phase : uint8_t { Idle, Queued, Quiet, Receive, Drain, Noise };
  enum class Result : uint8_t { Idle, Pending, Normal, Exception, Timeout, Invalid, Cancelled, Noise, Unsupported, Occupied };

  ModbusRtu::Request request = {};
  uint8_t frame[256];
  uint16_t length = 0;
  uint8_t exception = 0;
  bool transmitted = false;
  uint8_t txLength = 0;
  Phase phase = Phase::Idle;
  Result result = Result::Idle;

  bool ownsBus() const {
    return phase == Phase::Quiet || phase == Phase::Receive || phase == Phase::Drain;
  }

  bool queue(const ModbusRtu::Request& next, uint32_t baud, uint16_t timeoutMs, uint8_t charBits = 10) {
    if (next.function > 4 || phase != Phase::Idle || !ModbusRtu::validRequest(next)) return false;
    if (!queueFrame(next, baud, timeoutMs, charBits)) return false;
    txLength = ModbusRtu::buildReadFrame(next, frame, sizeof(frame));
    return txLength != 0;
  }

  bool queueWrite(const ModbusRtu::Request& next, const uint16_t* words, uint32_t baud, uint16_t timeoutMs) {
    if (phase != Phase::Idle || next.function <= 4 || next.count > 2 || !ModbusRtu::validRequest(next)) return false;
    const uint8_t size = ModbusRtu::buildWriteFrame(next, next.function == 16 ? words : nullptr,
      next.function == 16 ? next.count : 0, frame, sizeof(frame));
    if (!size || !queueFrame(next, baud, timeoutMs)) return false;
    txLength = size;
    return true;
  }

private:
  bool queueFrame(const ModbusRtu::Request& next, uint32_t baud, uint16_t timeoutMs, uint8_t charBits = 10) {
    if (phase != Phase::Idle || charBits < 10 || charBits > 12 || baud < 9600 || timeoutMs < 10 || timeoutMs > 1000) return false;
    transmitted = false;
    request = next;
    // RTU silent intervals depend on the number of bits per UART character.
    gap_us = baud > 19200 ? 1750UL : (3500000UL * charBits + baud - 1) / baud;
    char_gap_us = baud > 19200 ? 750UL : (1500000UL * charBits + baud - 1) / baud;
    timeout_us = uint32_t(timeoutMs) * 1000UL;
    length = 0;
    exception = 0;
    overflow = false;
    invalid = false;
    phase = Phase::Queued;
    result = Result::Pending;
    return true;
  }

public:
  void reject(Result reason) {
    if (phase != Phase::Idle) return;
    length = 0;
    exception = 0;
    transmitted = false;
    result = reason;
  }

  void claim(uint32_t now) {
    if (phase != Phase::Queued) return;
    last_rx = now;
    phase = Phase::Quiet;
  }

  bool ready(uint32_t now) const {
    return phase == Phase::Quiet && uint32_t(now - last_rx) >= gap_us;
  }

  void defer() {
    if (phase == Phase::Quiet) phase = Phase::Queued;
  }

  void sent(uint32_t now) {
    if (phase != Phase::Quiet) return;
    transmitted = true;
    started = last_rx = now;
    length = 0;
    phase = Phase::Receive;
  }

  // now is when the owner reads the byte, not an RX interrupt timestamp.
  // A gap hidden by bytes buffered in the UART cannot be measured here.
  void receive(uint8_t byte, uint32_t now) {
    if (phase != Phase::Receive && phase != Phase::Drain && phase != Phase::Noise) return;
    const uint32_t silence = now - last_rx;
    last_rx = now;
    if (phase != Phase::Receive || uint32_t(now - started) >= timeout_us) return;
    if (length && silence >= gap_us) {
      // A previous frame was not completed by step(). Do not join its bytes.
      invalid = true;
      length = 0;
      overflow = false;
    } else if (length && silence > char_gap_us) {
      // An observable T1.5 gap inside the frame invalidates it.
      overflow = true;
    }
    if (overflow) return;
    if (length < sizeof(frame)) frame[length++] = byte;
    else overflow = true;
  }

  void cancel() {
    if (phase == Phase::Queued || phase == Phase::Quiet) finish(Result::Cancelled);
    else if (phase == Phase::Receive || phase == Phase::Drain) {
      drain_result = Result::Cancelled;
      phase = Phase::Drain;
      length = 0;
    }
  }

  // Parse only after a complete silent interval, never after the response deadline.
  void step(uint32_t now, bool bytesPending) {
    const bool quiet = !bytesPending && uint32_t(now - last_rx) >= gap_us;
    const uint32_t elapsed = now - started;
    if (phase == Phase::Receive) {
      if (elapsed >= timeout_us) {
        drain_result = invalid || overflow || length ? Result::Invalid : Result::Timeout;
        phase = Phase::Drain;
        length = 0;
      } else if (quiet && length) {
        const auto response = overflow ? ModbusRtu::Response::Invalid :
          ModbusRtu::parseResponse(request, frame, length, exception);
        if (response != ModbusRtu::Response::Invalid) {
          finish(response == ModbusRtu::Response::Normal ? Result::Normal : Result::Exception);
          return;
        }
        invalid = true;
        length = 0;
        overflow = false;
      }
    }
    if (phase == Phase::Drain && elapsed >= timeout_us) {
      if (quiet && elapsed >= timeout_us + gap_us) finish(drain_result);
      // Release the shared bus on persistent noise; inhibit MY_485 TX until silence.
      else if (elapsed >= timeout_us + 50000UL) {
        finish(Result::Noise);
        phase = Phase::Noise;
      }
    } else if (phase == Phase::Noise && quiet) {
      phase = Phase::Idle;
    }
  }

private:
  uint32_t gap_us = 0;
  uint32_t char_gap_us = 0;
  uint32_t timeout_us = 0;
  uint32_t started = 0;
  uint32_t last_rx = 0;
  bool overflow = false;
  bool invalid = false;
  Result drain_result = Result::Timeout;

  void finish(Result outcome) {
    result = outcome;
    phase = Phase::Idle;
    if (outcome != Result::Normal && outcome != Result::Exception) {
      length = 0;
      exception = 0;
    }
  }
};

#endif
