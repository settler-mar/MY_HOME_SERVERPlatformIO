#ifndef DELAY_SEND
#define DELAY_SEND

class delaySend {
public:
  delaySend(int delay, String _addr, String _val) {
    addr = _addr;
    val = _val;
    delay_time = millis() + delay;
  };

  delaySend* next() { return _next; };
  delaySend* prev() { return _prev; };
  void next(delaySend* r) { _next = r; };
  void prev(delaySend* r) { _prev = r; };

  bool test() {
    if (delay_time < millis()) {
      pub_value_t(addr, val);
      return true;
    }
    return false;
  }

private:
  delaySend* _next = nullptr;
  delaySend* _prev = nullptr;
  String addr = "";
  String val = "";
  unsigned long delay_time;
};

delaySend* delaySendFirst = nullptr;
delaySend* delaySendLast = nullptr;

void delaySendAdd(int delay, String addr, String val) {
  delaySend* d = new delaySend(delay, addr, val);
  if (not delaySendFirst) {
    delaySendFirst = d;
    delaySendLast = d;
  }
  else {
    delaySendLast->next(d);
    d->prev(delaySendLast);
    delaySendLast = d;
  }
}

void delaySendLoop(delaySend* r) {
  if (not r)
    return;
  if (r->test()) {
    r->prev()->next(r->next());
    r->next()->prev(r->prev());
    delaySendLoop(r->next());
    delete r;
    return;
  }delaySendLoop(r->next());
}

void delaySendLoopStart() {
  delaySendLoop(delaySendFirst);
}

#endif