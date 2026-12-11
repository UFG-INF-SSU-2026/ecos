#pragma once
#include <stdint.h>

// Conservador: so contabiliza intervalos com presenca nas duas extremidades.
class PresenceTracker {
 public:
  PresenceTracker(uint32_t toleranceMs, uint32_t maxSampleMs, uint32_t targetMs)
      : tolerance(toleranceMs), maxSample(maxSampleMs), target(targetMs) {}
  void reset() { elapsed = 0; initialized = false; lastPresent = false; }
  uint32_t update(uint32_t now, bool present) {
    if (!initialized) {
      initialized = true; lastSample = now; lastConfirmed = now; lastPresent = present;
      return elapsed;
    }
    const uint32_t delta = now - lastSample;
    if (present) {
      if (!lastPresent && now - lastConfirmed > tolerance) elapsed = 0;
      if (lastPresent) {
        const uint32_t increment = delta < maxSample ? delta : maxSample;
        elapsed = increment >= target - elapsed ? target : elapsed + increment;
      }
      lastConfirmed = now;
    } else if (now - lastConfirmed > tolerance || tolerance == 0) {
      elapsed = 0;
    }
    lastPresent = present;
    lastSample = now;
    return elapsed;
  }
  void nextCycle() { elapsed = 0; }
 private:
  uint32_t tolerance, maxSample, target, elapsed = 0, lastSample = 0, lastConfirmed = 0;
  bool initialized = false, lastPresent = false;
};
