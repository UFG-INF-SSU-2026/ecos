#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>

// Cada gravacao de slot e independente e atomica no armazenamento subjacente.
class QueueStore {
 public:
  enum ReadResult { Missing, Found, Error };
  virtual ~QueueStore() {}
  virtual ReadResult read(unsigned slot, std::string& value) = 0;
  virtual bool write(unsigned slot, const std::string& value) = 0;
  virtual bool erase(unsigned slot) = 0;
};

class EventQueue {
 public:
  static const unsigned Capacity = 32;
  static const unsigned TelemetryLimit = 24; // Reserva oito posicoes para pausa/estado.
  explicit EventQueue(QueueStore& backing) : store(backing) {}

  bool begin() {
    count_ = 0; next_ = 1; ready_ = false;
    for (unsigned i = 0; i < Capacity; ++i) {
      sequences[i] = 0;
      std::string record;
      QueueStore::ReadResult result = store.read(i, record);
      if (result == QueueStore::Error) return false;
      if (result == QueueStore::Missing) continue;
      uint64_t seq;
      if (!decode(record, seq) || seq == UINT64_MAX) return false;
      for (unsigned j = 0; j < i; ++j) if (sequences[j] == seq) return false;
      sequences[i] = seq; ++count_;
      if (seq >= next_) next_ = seq + 1;
    }
    ready_ = true;
    return true;
  }
  unsigned size() const { return count_; }
  bool ready() const { return ready_; }
  bool occupied(unsigned slot) const { return slot < Capacity && sequences[slot] != 0; }
  // Procura para migrar pendencias antigas sem duplica-las apos queda de energia.
  bool contains(const std::string& payload, bool& found) {
    found = false;
    for (unsigned i = 0; i < Capacity; ++i) {
      std::string current;
      if (!sequences[i]) continue;
      if (!get(i, current)) return false;
      if (current == payload) { found = true; return true; }
    }
    return true;
  }
  bool get(unsigned slot, std::string& payload) {
    if (!ready_ || slot >= Capacity || !sequences[slot]) return false;
    std::string record; uint64_t seq;
    if (store.read(slot, record) != QueueStore::Found || !decode(record, seq) || seq != sequences[slot]) return false;
    payload = record.substr(17);
    return true;
  }
  bool enqueue(const std::string& payload, bool telemetry = false) {
    if (!ready_ || payload.empty() || count_ >= Capacity || (telemetry && count_ >= TelemetryLimit) || next_ == UINT64_MAX) return false;
    unsigned slot = 0;
    while (slot < Capacity && sequences[slot]) ++slot;
    char prefix[18]; snprintf(prefix, sizeof(prefix), "%016llx:", (unsigned long long)next_);
    if (!store.write(slot, std::string(prefix) + payload)) { ready_ = false; return false; }
    sequences[slot] = next_++; ++count_;
    return true;
  }
  bool peek(std::string& payload) {
    unsigned slot = oldest();
    return slot < Capacity && get(slot, payload);
  }
  // Chamar somente apos resposta de sucesso; falha mantem o mesmo evento no topo.
  bool pop() {
    unsigned slot = oldest();
    if (slot >= Capacity) return false;
    if (!store.erase(slot)) { ready_ = false; return false; }
    sequences[slot] = 0; --count_;
    return true;
  }
 private:
  static bool decode(const std::string& record, uint64_t& seq) {
    if (record.size() <= 17 || record[16] != ':') return false;
    for (unsigned i = 0; i < 16; ++i)
      if (!((record[i] >= '0' && record[i] <= '9') || (record[i] >= 'a' && record[i] <= 'f'))) return false;
    seq = strtoull(record.substr(0, 16).c_str(), nullptr, 16);
    return seq != 0;
  }
  unsigned oldest() const {
    unsigned result = Capacity;
    for (unsigned i = 0; i < Capacity; ++i)
      if (sequences[i] && (result == Capacity || sequences[i] < sequences[result])) result = i;
    return result;
  }
  QueueStore& store;
  uint64_t sequences[Capacity] = {};
  uint64_t next_ = 1;
  unsigned count_ = 0;
  bool ready_ = false;
};
