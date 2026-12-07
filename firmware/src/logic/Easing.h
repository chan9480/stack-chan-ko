// Pure helpers (no Arduino) — included by firmware and by tests/firmware_logic.
#ifndef _LOGIC_EASING_H
#define _LOGIC_EASING_H

#include <stdint.h>

namespace logic {

// Smoothstep: slow start, slow stop, no overshoot. t in [0,1].
inline float smoothstep01(float t) {
  if (t <= 0.0f) return 0.0f;
  if (t >= 1.0f) return 1.0f;
  return t * t * (3.0f - 2.0f * t);
}

// How many slices of `stepMs` a move of `ms` is split into (at least 1).
inline int ease_step_count(uint32_t ms, uint32_t stepMs) {
  if (stepMs == 0) return 1;
  int n = (int)((ms + stepMs - 1) / stepMs);
  return n < 1 ? 1 : n;
}

// Integer position at slice i of n (i = 1..n). Slice n is exactly `to`.
inline int ease_position(int from, int to, int i, int n) {
  if (n <= 0 || i >= n) return to;
  if (i <= 0) return from;
  float v = (float)from + (float)(to - from) * smoothstep01((float)i / (float)n);
  return (int)(v < 0.0f ? v - 0.5f : v + 0.5f);
}

}  // namespace logic

#endif  // _LOGIC_EASING_H
