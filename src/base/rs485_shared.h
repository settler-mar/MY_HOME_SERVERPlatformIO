#ifndef RS485_SHARED_H
#define RS485_SHARED_H

class RS485SharedBus
{
public:
  void begin(HardwareSerial &serial, uint32_t baudrate, int8_t rxPin, int8_t txPin)
  {
    if (started)
      return;
    serial.begin(baudrate, SERIAL_8N1, rxPin, txPin);
    started = true;
  }

  bool isBusy() const { return busy; }

  bool acquire()
  {
    if (busy)
      return false;
    busy = true;
    return true;
  }

  void release() { busy = false; }

private:
  bool started = false;
  bool busy = false;
};

RS485SharedBus rs485SharedBus;

class RS485SharedGuard
{
public:
  RS485SharedGuard() : locked(rs485SharedBus.acquire()) {}
  ~RS485SharedGuard()
  {
    if (locked)
      rs485SharedBus.release();
  }
  operator bool() const { return locked; }

private:
  bool locked;
};

#endif
