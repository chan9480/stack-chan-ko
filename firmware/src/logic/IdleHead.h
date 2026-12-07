// Pure helper (no Arduino) — included by firmware and by tests/firmware_logic.
// "아무 일 없을 때 움직이기": the head looks around on its own, independent of
// the on-screen eyes, at its own interval (logic/IdleTiming.h). Mix after the
// original StackChan firmware's idle motion: 50 % look-around, 30 % small drift
// from where it is, 10 % quick glance to a side, 10 % back to centre.
// Offsets use the servo convention: +X = right, +Y = head DOWN.
#ifndef _LOGIC_IDLE_HEAD_H
#define _LOGIC_IDLE_HEAD_H

#include <stdint.h>

namespace logic {

struct IdleHead {
  bool     active = false;
  uint32_t nextAt = 0;
  int      x = 0, y = 0;
};

static const int IDLE_HEAD_LOOK_X  = 25;   // look-around range
static const int IDLE_HEAD_LOOK_UP = 12;   // up = negative Y
static const int IDLE_HEAD_LOOK_DOWN = 5;
static const int IDLE_HEAD_DRIFT_X = 8;
static const int IDLE_HEAD_DRIFT_Y = 4;
static const int IDLE_HEAD_GLANCE_X = 30;
static const int IDLE_HEAD_MAX_X   = 30;
static const int IDLE_HEAD_MAX_UP  = 12;
static const int IDLE_HEAD_MAX_DOWN = 8;

inline int idle_head_clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// gapMs: time until the next move (the caller draws it from the 행동
// 활발함/간격). rnd(n) returns 0..n-1. Disabled -> reset to centre.
template <class Rnd>
inline void idle_head_update(IdleHead& s, bool enabled, uint32_t now, uint32_t gapMs, Rnd&& rnd) {
  if (!enabled) { s = IdleHead(); return; }
  if (!s.active) { s.active = true; s.nextAt = now + gapMs; return; }
  if ((int32_t)(now - s.nextAt) < 0) return;
  int r = (int)rnd(100);
  if (r < 50) {                                   // look around
    s.x = (int)rnd(2 * IDLE_HEAD_LOOK_X + 1) - IDLE_HEAD_LOOK_X;
    s.y = (int)rnd(IDLE_HEAD_LOOK_UP + IDLE_HEAD_LOOK_DOWN + 1) - IDLE_HEAD_LOOK_UP;
  } else if (r < 80) {                            // small drift from here
    s.x += (int)rnd(2 * IDLE_HEAD_DRIFT_X + 1) - IDLE_HEAD_DRIFT_X;
    s.y += (int)rnd(2 * IDLE_HEAD_DRIFT_Y + 1) - IDLE_HEAD_DRIFT_Y;
  } else if (r < 90) {                            // quick glance to one side
    s.x = rnd(2) ? IDLE_HEAD_GLANCE_X : -IDLE_HEAD_GLANCE_X;
  } else {                                        // back to centre
    s.x = 0; s.y = 0;
  }
  s.x = idle_head_clamp(s.x, -IDLE_HEAD_MAX_X, IDLE_HEAD_MAX_X);
  s.y = idle_head_clamp(s.y, -IDLE_HEAD_MAX_UP, IDLE_HEAD_MAX_DOWN);
  s.nextAt = now + gapMs;
}

}  // namespace logic

#endif  // _LOGIC_IDLE_HEAD_H
