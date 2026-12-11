#include "../event_queue.h"
#include <cassert>
#include <cstdio>
#include <map>

struct MemoryStore : QueueStore {
  std::map<unsigned, std::string> items;
  bool failWrite = false, failErase = false, failRead = false;
  bool writeThenFail = false, eraseThenFail = false;
  ReadResult read(unsigned slot, std::string& v) override {
    if (failRead) return Error;
    auto i = items.find(slot); if (i == items.end()) return Missing;
    v = i->second; return Found;
  }
  bool write(unsigned slot, const std::string& value) override {
    if (failWrite) return false;
    items[slot] = value; return !writeThenFail;
  }
  bool erase(unsigned slot) override { if (failErase) return false; bool erased = items.erase(slot) == 1; return erased && !eraseThenFail; }
};

int main() {
  MemoryStore storage;
  EventQueue q(storage); assert(q.begin());
  assert(q.enqueue("pausa-1")); assert(q.enqueue("telemetria-1", true)); assert(q.enqueue("pausa-2"));
  EventQueue reboot(storage); assert(reboot.begin()); assert(reboot.size() == 3);
  std::string event; assert(reboot.peek(event) && event == "pausa-1");
  storage.failErase = true; assert(!reboot.pop()); assert(!reboot.ready());
  storage.failErase = false; assert(reboot.begin());
  assert(reboot.peek(event) && event == "pausa-1"); assert(reboot.pop());
  assert(reboot.enqueue("pausa-3")); // Reutiliza slot inicial sem alterar ordem FIFO.
  EventQueue again(storage); assert(again.begin());
  for (const char* expected : {"telemetria-1", "pausa-2", "pausa-3"}) {
    assert(again.peek(event) && event == expected); assert(again.pop());
  }
  assert(!again.peek(event));
  storage.failWrite = true; assert(!again.enqueue("erro")); assert(again.size() == 0); assert(!again.ready());
  storage.failWrite = false; assert(again.begin());
  // A operacao pode falhar depois de ser persistida: jamais sobrescrever o slot sem nova leitura.
  storage.writeThenFail = true; assert(!again.enqueue("incerto")); assert(!again.ready());
  storage.writeThenFail = false; assert(again.begin());
  assert(again.peek(event) && event == "incerto");
  storage.eraseThenFail = true; assert(!again.pop()); assert(!again.ready());
  storage.eraseThenFail = false; assert(again.begin()); assert(again.size() == 0);
  for (unsigned i = 0; i < EventQueue::TelemetryLimit; ++i) assert(again.enqueue("telemetria", true));
  assert(!again.enqueue("telemetria-descartada", true));
  for (unsigned i = EventQueue::TelemetryLimit; i < EventQueue::Capacity; ++i) assert(again.enqueue("pausa"));
  assert(!again.enqueue("fila-cheia")); assert(again.size() == EventQueue::Capacity);
  bool found; assert(again.contains("pausa", found) && found);
  assert(again.contains("outra", found) && !found);
  storage.failRead = true; assert(!again.contains("pausa", found)); storage.failRead = false;
  EventQueue fullReboot(storage); assert(fullReboot.begin()); assert(fullReboot.size() == EventQueue::Capacity);
  storage.items[0] = "corrompido"; EventQueue corrupt(storage); assert(!corrupt.begin());
  puts("Fila: FIFO, reinicio, falhas de gravacao/remocao, reserva e capacidade passaram.");
}
