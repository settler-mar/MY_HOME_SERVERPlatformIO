"""Замер операций адресации на ПК. Не запускает прошивку и не использует сеть."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
JSON = ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src'

TEST = r'''
#include <ArduinoJson.h>
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <set>
#include <string>
#include <vector>
using String = std::string;
#include "local_route.h"
#include "signal_address.h"

static bool countAllocations;
static size_t allocations, bytes;
static volatile uint64_t result;

void *operator new(size_t size) {
  if (countAllocations) {
    ++allocations;
    bytes += size;
  }
  void *p = std::malloc(size ? size : 1);
  if (!p) throw std::bad_alloc();
  return p;
}
void *operator new[](size_t size) { return ::operator new(size); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }

constexpr unsigned count = 64, events = 20000, samples = 21;

template<typename Run>
void measure(const char *name, Run run, uint64_t expected, bool noAllocation = true) {
  std::array<double, samples> times;
  size_t maxAllocations = 0, maxBytes = 0;
  assert(run() == expected);  // Прогрев и проверка ожидаемого результата.
  for (unsigned i = 0; i < samples; ++i) {
    allocations = bytes = 0;
    countAllocations = true;
    auto start = std::chrono::steady_clock::now();
    result = run();
    auto end = std::chrono::steady_clock::now();
    countAllocations = false;
    assert(result == expected);
    maxAllocations = std::max(maxAllocations, allocations);
    maxBytes = std::max(maxBytes, bytes);
    times[i] = std::chrono::duration<double, std::nano>(end - start).count() / events;
  }
  std::sort(times.begin(), times.end());
  printf("%-25s %9.2f %9.2f %9.2f %8zu %10zu\n", name,
         times[samples / 2], times[(samples * 95 + 99) / 100 - 1], times.back(),
         maxAllocations, maxBytes);
  if (noAllocation) assert(!maxAllocations);
}

int main() {
  std::array<String, count> names;
  std::array<uint32_t, count> keys;
  std::vector<SignalSource> sources;
  std::array<SignalAddress, count> addresses;
  std::array<LocalRoute, count> queue;
  std::set<uint32_t> unique;
  sources.reserve(count);
  for (unsigned i = 0; i < 20; ++i) {
    for (const char *suffix : {".counter", ".rate", ".rate_raw", ".reacalc"}) {
      const auto key = localRouteId("lcounter-" + std::to_string(i) + suffix);
      assert(key && unique.insert(key).second);
    }
  }
  for (unsigned i = 0; i < count; ++i) {
    const String index = std::to_string(i);
    names[i] = "lrewriter-0-9:id=" + index + ".ch_0";
    keys[i] = localRouteId(names[i]);
    assert(keys[i] && unique.insert(keys[i]).second);
    for (unsigned ch = 1; ch < 4; ++ch) {
      const auto key = localRouteId("lrewriter-0-9:id=" + index + ".ch_" + std::to_string(ch));
      assert(key && unique.insert(key).second);
    }
    sources.emplace_back(names[i]);
    addresses[i].set(names[i]);
    queue[i].set(keys[i], names[i]);
    assert(addresses[i].localId() == keys[i] && queue[i].matches(keys[i], names[i]));
  }
  assert(unique.size() == 336);

  uint64_t keySum = 0, textSum = 0;
  for (unsigned i = 0; i < events; ++i) {
    const unsigned slot = (i * 13) % count;
    keySum += keys[slot];
    textSum += names[slot].length();
  }
  printf("%zu unique IDs, %u events x %u samples, pointer=%zu bytes\n", unique.size(), events, samples, sizeof(void *));
  printf("sizeof String=%zu SignalAddress=%zu SignalSource=%zu LocalRoute=%zu\n",
         sizeof(String), sizeof(SignalAddress), sizeof(SignalSource), sizeof(LocalRoute));
  puts("operation                 median ns     P95 ns     max ns   allocs      bytes");

  measure("parse known address", [&] {
    uint64_t sum = 0;
    for (unsigned i = 0; i < events; ++i)
      sum += localRouteId(names[(i * 13) % count]);
    return sum;
  }, keySum);
  measure("64 subscribers, ID", [&] {
    uint64_t hits = 0;
    for (unsigned i = 0; i < events; ++i) {
      const unsigned slot = (i * 13) % count;
      for (auto &source : sources) hits += source.matches(names[slot], keys[slot]);
    }
    return hits;
  }, events);
  measure("64 addresses, equality", [&] {
    uint64_t hits = 0;
    for (unsigned i = 0; i < events; ++i) {
      const unsigned slot = (i * 13) % count;
      for (const auto &address : addresses) hits += address.matches(addresses[slot]);
    }
    return hits;
  }, events);
  measure("queue set, known ID", [&] {
    uint64_t hits = 0;
    for (unsigned i = 0; i < events; ++i) {
      const unsigned slot = (i * 13) % count;
      queue[slot].set(keys[slot], names[slot]);
      hits += queue[slot].matches(keys[slot], names[slot]);
    }
    return hits;
  }, events);
  measure("queue set/take text", [&] {
    uint64_t sum = 0;
    for (unsigned i = 0; i < events; ++i) {
      const unsigned slot = (i * 13) % count;
      queue[slot].set(keys[slot], names[slot]);
      const String text = queue[slot].take();
      assert(text == names[slot]);
      sum += text.length();
    }
    return sum;
  }, textSum, false);

#ifdef NUMERIC_API
  static_assert(sizeof(SignalSource) <= sizeof(SignalAddress), "Повторный ID в источнике");
  const String empty;
  measure("address set/match ID", [&] {
    uint64_t sum = 0;
    for (unsigned i = 0; i < events; ++i) {
      const unsigned slot = (i * 13) % count;
      SignalAddress address;
      assert(address.setKnownId(keys[slot]));
      assert(address.matches(keys[slot], empty));
      sum += address.localId();
    }
    return sum;
  }, keySum);
  measure("queue set/read ID", [&] {
    uint64_t sum = 0;
    for (unsigned i = 0; i < events; ++i) {
      const unsigned slot = (i * 13) % count;
      queue[slot].set(keys[slot], names[slot]);
      sum += queue[slot].localId();
    }
    return sum;
  }, keySum);
#endif
  assert(!countAllocations);
}
'''


def dispatch_test(headers):
    """Исполняет реальные функции очереди, истории и диспетчера с подменой I/O."""
    def section(file, start, end):
        text = (headers / file).read_text()
        first = text.index(start)
        return text[first:text.index(end, first)]

    return r'''
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>
#include <new>
static bool failBlock;
static bool countAddressText;
static unsigned addressText;
void *operator new[](size_t n, const std::nothrow_t &) noexcept {
  return failBlock ? nullptr : ::operator new[](n);
}
using byte = uint8_t;
struct String : std::string {
  using std::string::string;
  using std::string::operator=;
  String(const char *s) : std::string(s) { if (countAddressText) ++addressText; }
  String(const std::string &s) : std::string(s) {}
  explicit String(unsigned n) : std::string(std::to_string(n)) {}
  int lastIndexOf(char c) const { return int(rfind(c)); }
  String substring(unsigned start, unsigned end = UINT32_MAX) const { return substr(start, end - start); }
};
#include "local_route.h"
struct PublicationLock {};
static std::vector<String> published;
static std::vector<uint32_t> storeKeys;
static unsigned channelCalls, signalCalls;
struct BaseModule {
  BaseModule *next() { return nullptr; }
  void dataIn(const String &, const String &) { ++signalCalls; }
  void dataIn(const String &full, const String &, const String &base, byte channel) {
    assert(full.compare(0, base.length() + 1, base + ".") == 0);
    assert(std::stoi(full.substr(base.length() + 1)) == channel);
    ++channelCalls;
  }
  void dataInSignal(const String &addr, const String &, uint32_t key) {
    assert(key == localRouteId(addr));
    ++signalCalls;
  }
} model;
BaseModule *_firstModel = &model;
void updateLocalStore(const String &addr, const String &, uint32_t key) {
  assert(key == localRouteId(addr));
  storeKeys.push_back(key);
}
void wdtFeed() {}
void ModelSendSocket(const String &addr, const String &val) { published.push_back(addr + "=" + val); }
void ModelSetLocalStart(String, String);
void ModelSetLocalStart(String, String, uint32_t);
void ModelSetLocalStart(uint32_t, String);
void ModelSetLocalStart(String, String, String, byte);
''' + section('base_module.h', 'void DataSet(BaseModule *model,', 'void pub_value(String addr, unsigned int val)') + section(
        'base_module.h', '#define PUB_VALUE_T_MAX', '#ifdef MQTT_CLIENT\nvoid mqttRefreshTopics(') + section(
        'convert.h', 'bool parseByteField(', '// convert a single hex digit') + section(
        'local_tasks.h', 'struct local_h {', 'void webSocketEvent(') + section(
        'local_tasks.h', 'void local_pub_reset() {', '#define SOCKET_VALUE_CACHE_MAX') + section(
        'local_tasks.h', 'void ModelSetLocalStart(String adress, String val, String str_p08, byte j) {',
        '// Commands received from the UI') + r'''
int main() {
  // Слияние записей известного порта до передачи в диспетчер.
  pub_value_t("lgpio.3", 255, "8");
  pub_value_t("lgpio.3", 255, "9");
  assert(deferredCount == 1);
  pub_value_t_send();
  assert((published == std::vector<String>{"gpio.3=9"}));
  assert(channelCalls == 1 && signalCalls == 1 && storeKeys.size() == 1);
  assert(storeKeys.back() == localRouteId("lgpio.3"));

  // История хранит имя без префикса, а архив получает имя с префиксом.
  pub_value("lgpio.3", 255, "9");
  assert(signalCalls == 1 && published.size() == 1);
  pub_value("lgpio.3", 255, "10");
  assert(signalCalls == 2 && storeKeys.back() == localRouteId("lgpio.3"));

  // j != 255: ключ базового адреса не должен стать ключом нового канала.
  pub_value_t("lgpio", 2, "a");
  pub_value_t("lgpio.3", 2, "b");
  pub_value_t_send();
  assert(storeKeys[2] == localRouteId("lgpio.2") && storeKeys[3] == 0);
  assert(published[2] == "gpio.2=a" && published[3] == "gpio.3.2=b");
  assert(channelCalls == 4 && signalCalls == 4);

  // Неканонический адрес сохраняет точный текст и не заменяет известный порт.
  pub_value_t("lgpio.03", 255, "10");
  pub_value_t("lrewriter-0-3:id=0", 255, "11");
  assert(deferredCount == 2);
  pub_value_t_send();
  assert(published[4] == "gpio.03=10" && published[5] == "rewriter-0-3:id=0=11");
  assert(storeKeys[4] == 0 && storeKeys[5] == localRouteId("lrewriter-0-3:id=0"));
  assert(!deferredCount && signalCalls == 6);

  // Смешанная очередь: один порт, оба порядка поступления.
  const auto port = SignalAddress::local(29, 0, 4, 0, 7);
  assert(port.localId() && !SignalAddress::local(63, 0, 0, 0, 1).localId());
  pub_value_t("lgpio.4", 255, "12");
  pub_signal_t(port, "13");
  assert(deferredCount == 1);
  pub_value_t_send();
  assert(published.back() == "gpio.4=13");
  pub_signal_t(port, "14");
  pub_value_t("lgpio.4", 255, "15");
  assert(deferredCount == 1);
  pub_value_t_send();
  assert(published.back() == "gpio.4=15");

  // Сырой MQTT, пустой адрес и отказ heap не создают запись.
  SignalAddress raw;
  assert(raw.setRaw("lgpio.4"));
  pub_signal_t(raw, "16");
  pub_signal_t(SignalAddress(), "16");
  pub_value_t("", 255, "16");
  failBlock = true;
  pub_value_t("lunmapped.address.long", 255, "16");
  assert(!rememberLocalPublication("unmapped.address.long", "16"));
  assert(!deferredCount);
  pub_signal_t(port, "17");
  assert(deferredCount == 1);
  failBlock = false;
  pub_value_t_send();
  assert(published.back() == "gpio.4=17");

  // Числовая история: повтор известного порта не формирует текст,
  // не публикует WebSocket и не вызывает потребителей или архив.
  local_pub_reset();
  const SignalAddress longPort("lrewriter-0-3:id=0");
  pub_signal_t(longPort, "18");
  pub_value_t_send();
  assert(published.back() == "rewriter-0-3:id=0=18");
  const auto socketsBefore = published.size();
  const auto archiveBefore = storeKeys.size();
  const auto signalsBefore = signalCalls;
  const auto channelsBefore = channelCalls;
  pub_signal_t(longPort, "18");
  addressText = 0;
  countAddressText = true;
  pub_value_t_send();
  countAddressText = false;
  assert(published.size() == socketsBefore && storeKeys.size() == archiveBefore);
  assert(signalCalls == signalsBefore && channelCalls == channelsBefore);
#if defined(LOCAL_ADDRESS_ID) && !defined(COMPARE_LOCAL_ADDRESS)
  assert(addressText == 0);
#endif
  pub_signal_t(longPort, "19");
  pub_value_t_send();
  assert(published.back() == "rewriter-0-3:id=0=19");
  assert(published.size() == socketsBefore + 1 && storeKeys.size() == archiveBefore + 1);
  assert(signalCalls == signalsBefore + 1 && channelCalls == channelsBefore);

  // Сначала неизвестный адрес, затем известный. Повтор не должен
  // обойти ещё существующую текстовую запись истории.
  local_pub_reset();
  assert(rememberLocalPublication("rewriter-0-3:id=00", "20"));
  assert(rememberLocalPublication("rewriter-0-3:id=0", "20"));
  pub_signal_t(longPort, "20");
  pub_value_t_send();
  assert(published.size() == socketsBefore + 1 && storeKeys.size() == archiveBefore + 1);
  pub_signal_t(longPort, "21");
  pub_value_t_send();
  assert(published.back() == "rewriter-0-3:id=0=21");
  assert(published.size() == socketsBefore + 2 && storeKeys.size() == archiveBefore + 2);

#if defined(LOCAL_ADDRESS_ID) && !defined(COMPARE_LOCAL_ADDRESS)
  // Запись без ID, но с точным текстом известного порта.
  local_pub_reset();
  assert(rememberLocalPublication("rewriter-0-3:id=0", "22", 0));
  assert(!local_history[0].addr.localId());
  pub_signal_t(longPort, "22");
  pub_value_t_send();
  assert(published.size() == socketsBefore + 2 && storeKeys.size() == archiveBefore + 2);
  pub_signal_t(longPort, "23");
  pub_value_t_send();
  assert(published.back() == "rewriter-0-3:id=0=23");
  assert(local_history[0].addr.localId() == longPort.localId());
#endif

  // Команда канала j != 255 сохраняет прежнюю повторную доставку.
  const auto channelSockets = published.size();
  const auto channelSignals = signalCalls;
  for (int i = 0; i < 2; ++i) {
    pub_value_t("lgpio.3", 2, "24");
    pub_value_t_send();
    assert(published.back() == "gpio.3.2=24" && storeKeys.back() == 0);
  }
  assert(published.size() == channelSockets + 2 && signalCalls == channelSignals + 2);
#ifdef COMPARE_LOCAL_ADDRESS
  assert(!localAddressMismatches);
#endif
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--headers', type=Path, default=ROOT / 'src/base',
                        help='Каталог заголовков для сравнения версий')
    parser.add_argument('--numeric-api', action='store_true',
                        help='Проверить новый API прямой установки числового ID')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(folder) / 'signal'
        flags = ['-DNUMERIC_API'] if args.numeric_api else []
        subprocess.run(['g++', '-std=c++11', '-O2', '-DLOCAL_ADDRESS_ID', *flags,
                        '-I', args.headers.resolve(), '-I', JSON,
                        '-x', 'c++', '-', '-o', exe], input=TEST, text=True, check=True)
        subprocess.run([exe], check=True, timeout=60)
        if args.numeric_api:
            source = dispatch_test(args.headers)
            for mode in ([], ['-DLOCAL_ADDRESS_ID'], ['-DLOCAL_ADDRESS_ID', '-DCOMPARE_LOCAL_ADDRESS']):
                subprocess.run(['g++', '-std=c++11', '-O2', *mode, '-I', args.headers.resolve(),
                                '-x', 'c++', '-', '-o', exe], input=source, text=True, check=True)
                subprocess.run([exe], check=True, timeout=10)
                print('Диспетчер: PASS', ' '.join(mode) or 'без LOCAL_ADDRESS_ID', flush=True)


if __name__ == '__main__':
    main()
