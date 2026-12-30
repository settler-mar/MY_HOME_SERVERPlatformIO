#ifndef DELAY_SEND
#define DELAY_SEND

class delaySend {
public:
  delaySend(int delay, String _addr, String _val, const void *rule, bool own) : owner(rule), localOutput(own) {
    const uint32_t key = localRouteId(_addr);
    if (!addr.set(key, _addr)) cancelled = true;
    val = _val;
    delay_time = millis() + delay;
  };

  bool valid() const { return !cancelled; }
  delaySend* next() { return _next; };
  delaySend* prev() { return _prev; };
  void next(delaySend* r) { _next = r; };
  void prev(delaySend* r) { _prev = r; };

  void cancel(const void *rule) {
    if (rule == owner) cancelled = true;
  }

  bool test() {
    {
      PublicationLock lock;
      if (cancelled) return true;
    }
    if (int32_t(millis() - delay_time) > 0) {
      String target = addr.take();
      // The publication queue merges two transitions on the same output.
      if (localOutput) pub_value(target, val);
      else pub_value_t(target, val);
      return true;
    }
    return false;
  }

private:
  const void *owner;
  bool localOutput;
  bool cancelled = false;
  delaySend* _next = nullptr;
  delaySend* _prev = nullptr;
  LocalRoute addr;
  String val = "";
  uint32_t delay_time;
};

delaySend* delaySendFirst = nullptr;
delaySend* delaySendLast = nullptr;

void delaySendAdd(int delay, String addr, String val, const void *owner = nullptr, bool own = false) {
  delaySend* d = new (std::nothrow) delaySend(delay, addr, val, owner, own && addr.length() && addr[0] == 'l');
  if (!d) return;
  if (!d->valid()) {
    delete d;
    return;
  }
  PublicationLock lock;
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

void delaySendCancel(const void *owner) {
  PublicationLock lock;
  for (delaySend *item = delaySendFirst; item; item = item->next())
    item->cancel(owner);
}

void delaySendLoopStart() {
  delaySend* r;
  delaySend* last;
  {
    PublicationLock lock;
    r = delaySendFirst;
    last = delaySendLast;
  }
  // Only this loop removes nodes. New entries wait for the next pass.
  while (r) {
    bool atEnd = r == last;
    if (!r->test()) {
      if (atEnd)
        break;
      r = r->next();
      continue;
    }
    delaySend* next;
    {
      PublicationLock lock;
      next = r->next();
      if (r->prev())
        r->prev()->next(next);
      else
        delaySendFirst = next;
      if (next)
        next->prev(r->prev());
      else
        delaySendLast = r->prev();
    }
    delete r;
    if (atEnd)
      break;
    r = next;
  }
}

#endif
