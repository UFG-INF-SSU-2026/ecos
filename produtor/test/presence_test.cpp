#include "../presence.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
int main() {
  PresenceTracker p(2000, 500, 3000);
  assert(p.update(0, true) == 0);
  assert(p.update(500, true) == 500);
  assert(p.update(1000, false) == 500);
  assert(p.update(1500, true) == 500); // pausa nao conta
  assert(p.update(2000, true) == 1000);
  assert(p.update(2500, false) == 1000);
  assert(p.update(4000, true) == 1000); // limite inclusivo
  assert(p.update(4500, false) == 1000);
  assert(p.update(6501, true) == 0); // acima do limite, inclusive no retorno
  assert(p.update(7001, true) == 500);
  assert(p.update(10001, true) == 1000); // lacuna sem amostra nao e creditada
  p.reset(); assert(p.update(0, false) == 0); assert(p.update(5000, true) == 0);
  PresenceTracker zero(0, 500, 3000);
  zero.update(0, true); zero.update(500, true); assert(zero.update(1000, false) == 0);
  PresenceTracker wrap(2000, 500, 3000);
  wrap.update(UINT32_MAX - 249, true); assert(wrap.update(250, true) == 500);
  wrap.nextCycle(); assert(wrap.update(750, true) == 500);
  puts("Presenca: oscilacoes, limites, reinicio de ciclo e overflow passaram.");
}
