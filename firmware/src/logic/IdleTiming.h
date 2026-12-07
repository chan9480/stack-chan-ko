// Pure helper (no Arduino) — included by firmware and by tests/firmware_logic.
// Interval between idle actions: a random base in [minSec, maxSec] scaled by
// the "활발함" (energy 1..10): energy 10 ≈ ×0.5, energy 1 ≈ ×1.5.
#ifndef _LOGIC_IDLE_TIMING_H
#define _LOGIC_IDLE_TIMING_H

#include <stdint.h>

namespace logic {

static const uint32_t IDLE_MIN_INTERVAL_MS = 800;

inline float idle_energy_scale(int energy) {
  if (energy < 1) energy = 1;
  if (energy > 10) energy = 10;
  return 1.5f - (energy - 1) * (1.0f / 9.0f);
}

// r: random number in [0, maxSec - minSec] (whole seconds).
inline uint32_t idle_interval_ms(int minSec, int maxSec, int energy, uint32_t r) {
  if (minSec < 1) minSec = 1;
  if (maxSec < minSec) maxSec = minSec;
  uint32_t span = (uint32_t)(maxSec - minSec);
  if (r > span) r = span;
  uint32_t ms = (uint32_t)(((uint32_t)minSec + r) * 1000.0f * idle_energy_scale(energy));
  return ms < IDLE_MIN_INTERVAL_MS ? IDLE_MIN_INTERVAL_MS : ms;
}

}  // namespace logic

#endif  // _LOGIC_IDLE_TIMING_H
