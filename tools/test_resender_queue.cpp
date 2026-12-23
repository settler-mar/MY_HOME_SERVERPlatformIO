// g++ -std=c++11 -pthread -Isrc tools/test_resender_queue.cpp -o /tmp/test_queue
#include <atomic>
#include <cassert>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
using String = std::string;
std::atomic<uint32_t> now{0};
uint32_t millis() { return now; }
std::vector<String> sent;
std::mutex publicationMutex;
thread_local bool locked = false;
struct PublicationLock {
  PublicationLock() { assert(!locked); publicationMutex.lock(); locked = true; }
  ~PublicationLock() { locked = false; publicationMutex.unlock(); }
};
void pub_value_t(String addr, String val);
#include <base/delaySend.h>
void pub_value_t(String addr, String val) {
  assert(!locked);
  sent.push_back(addr + val);
  if (addr == "append") {
    delaySendAdd(1, "D", "4");
    now += 2;  // The new entry is ready before this callback returns.
  }
}

void check(int size) {
  delaySend *last = nullptr;
  for (auto item = delaySendFirst; item; item = item->next()) {
    assert(item->prev() == last);
    last = item;
    assert(--size >= 0);
  }
  assert(!size && last == delaySendLast);
}

int main() {
  int first, second;
  delaySendAdd(10, "A", "1", &first);
  delaySendAdd(10, "A", "2", &second);
  delaySendCancel(&first);
  now = 11;
  delaySendLoopStart();
  check(0);
  assert(sent.size() == 1 && sent.front() == "A2");
  for (uint32_t start : {0u, UINT32_MAX - 10, UINT32_MAX - 25}) {
    sent.clear();
    now = start;
    delaySendAdd(25, "A", "1");
    for (int dt : {0, 24, 25, 26, 27}) {
      now = start + dt;
      delaySendLoopStart();
      check(dt <= 25);
      assert(sent.size() == (dt > 25 ? 1u : 0u));
    }
    assert(sent.front() == "A1");
  }
  sent.clear();
  delaySendAdd(5, "A", "1");
  delaySendAdd(1, "B", "2");
  delaySendAdd(9, "C", "3");
  delaySendAdd(3, "A", "1");
  for (int n : {3,2,1,1,0}) {
    now += 2;
    delaySendLoopStart();
    check(n);
  }
  assert((sent == std::vector<String>{"B2","A1","A1","C3"}));
  delaySendAdd(1, "append", "5");
  now += 2;
  delaySendLoopStart();
  check(1);
  assert(sent.back() == "append5");
  delaySendLoopStart();
  check(0);
  assert(sent.back() == "D4");
  for (int i = 0; i < 4096; ++i)
    delaySendAdd(1, "n", std::to_string(i));
  now += 2;
  delaySendLoopStart();
  check(0);
  assert(sent.size() == 4102);
  for (int i = 0; i < 4096; ++i)
    assert(sent[6+i] == "n" + std::to_string(i));

  sent.clear();
  std::atomic<bool> done{false};
  std::thread producer([&] {
    for (int i = 0; i < 10000; ++i)
      delaySendAdd(1, "P", std::to_string(i));
    done = true;
  });
  while (!done) {
    now += 2;
    delaySendLoopStart();
    std::this_thread::yield();
  }
  producer.join();
  now += 2;
  delaySendLoopStart();
  check(0);
  assert(sent.size() == 10000);
  for (int i = 0; i < 10000; ++i)
    assert(sent[i] == "P" + std::to_string(i));
}
