#pragma once
#include <new>
#include <string.h>
#include "signal_address.h"

// Владелец полного набора тем. Память выделяется только при изменении настроек.
class MqttTopicSet {
  struct Topic {
    Topic *next = nullptr;
    unsigned char *storage;
    char *text() { return reinterpret_cast<char *>(storage + sizeof(Topic)); }
    bool wanted = true;
    bool subscribed = false;
  };
  Topic *first = nullptr;
  bool complete = true;

  static void destroy(Topic *topic) {
    unsigned char *storage = topic->storage;
    topic->~Topic();
    delete[] storage;
  }

  Topic **find(const char *text) {
    Topic **p = &first;
    while (*p && strcmp((*p)->text(), text)) p = &(*p)->next;
    return p;
  }

  void removeUnused() {
    Topic **p = &first;
    while (*p) {
      Topic *topic = *p;
      if (topic->wanted || topic->subscribed) p = &topic->next;
      else {
        *p = topic->next;
        destroy(topic);
      }
    }
  }

  Topic *allocate(size_t length, const char *suffix) {
    if (!complete) return nullptr;
    const size_t end = strlen(suffix);
    if (length > 65535 || end > 65535 - length) {
      fail();
      return nullptr;
    }
    if (length + end < 4) return nullptr; // Прежний минимальный размер темы.
    // Текст с нулём в одном блоке с узлом списка.
    unsigned char *data = new (std::nothrow) unsigned char[sizeof(Topic) + length + end + 1];
    if (!data) {
      fail();
      return nullptr;
    }
    Topic *topic = new (data) Topic;
    topic->storage = data;
    memcpy(topic->text() + length, suffix, end + 1);
    return topic;
  }

  void insert(Topic *topic) {
    Topic **p = find(topic->text());
    if (*p) destroy(topic);
    else *p = topic;
  }

  void addText(const char *prefix, size_t length, const char *suffix) {
    if (length && (!prefix || memchr(prefix, 0, length))) {
      fail();
      return;
    }
    Topic *topic = allocate(length, suffix);
    if (!topic) return;
    if (length) memcpy(topic->text(), prefix, length);
    insert(topic);
  }

public:
  MqttTopicSet() = default;
  MqttTopicSet(const MqttTopicSet&) = delete;
  MqttTopicSet& operator=(const MqttTopicSet&) = delete;
  ~MqttTopicSet() {
    while (first) {
      Topic *p = first;
      first = p->next;
      destroy(p);
    }
  }

  bool good() const { return complete; }
  void fail() { complete = false; }

  void add(const String &source, const char *suffix = "") {
    if (SignalAddress::route(source) == SignalAddress::Route::Mqtt)
      addText(source.c_str() + 1, source.length() - 1, suffix);
  }

  void add(const SignalAddress &source, const char *suffix = "") {
    if (!complete || !source.mqtt()) return;
    const size_t length = source.length() - 1;
    Topic *topic = allocate(length, suffix);
    if (!topic && !complete) return;
    const uint8_t *data = source.packedData();
    size_t bit = 16;
    SignalAddressCodec::next(data, bit); // Пропускаем префикс m.
    for (size_t i = 0; i < length; ++i) {
      const char c = SignalAddressCodec::next(data, bit);
      if (!c) {
        if (topic) destroy(topic);
        fail();
        return;
      }
      if (topic) topic->text()[i] = c;
    }
    if (topic) insert(topic);
  }

  void addRaw(const String &prefix, const char *suffix = "") {
    addText(prefix.c_str(), prefix.length(), suffix);
  }

  // Сохраняем подтверждённые подписки. Новый набор владеет только своими узлами.
  void replace(MqttTopicSet &source) {
    if (!source.good()) return;
    for (Topic *p = first; p; p = p->next)
      p->wanted = false;
    while (source.first) {
      Topic *p = source.first;
      source.first = p->next;
      Topic **old = find(p->text());
      if (*old) {
        (*old)->wanted = true;
        destroy(p);
      } else {
        p->next = nullptr;
        *old = p;
      }
    }
    removeUnused();
  }

  // MQTT использует чистую сессию. Старые темы брокер уже удалил.
  void resetSession() {
    for (Topic *p = first; p; p = p->next)
      p->subscribed = false;
    removeUnused();
  }

  enum class Sync { Complete, Progress, Failed };

  // Не более одной операции с брокером за проход сетевого цикла.
  template<class Client>
  Sync syncStep(Client &client) {
    Topic **p = &first;
    while (*p) {
      Topic *topic = *p;
      if (topic->wanted) {
        p = &topic->next;
        continue;
      }
      if (!client.unsubscribe(topic->text())) return Sync::Failed;
      *p = topic->next;
      destroy(topic);
      return Sync::Progress;
    }
    for (Topic *topic = first; topic; topic = topic->next) {
      if (topic->subscribed) continue;
      topic->subscribed = client.subscribe(topic->text());
      return topic->subscribed ? Sync::Progress : Sync::Failed;
    }
    return Sync::Complete;
  }
};
