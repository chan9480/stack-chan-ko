// Pure helper (no Arduino) — included by firmware and by tests/firmware_logic.
// Small head movements while Stack-chan is talking (after the original
// StackChan firmware's "speaking" modifier): every 1.5–2.5 s either a short
// nod or a small look shift. Offsets are added to the gaze-follow target.
#ifndef _LOGIC_SPEAK_MOTION_H
#define _LOGIC_SPEAK_MOTION_H

#include <stdint.h>

namespace logic {

struct SpeakMotion {
  bool     active  = false;
  uint32_t nextAt  = 0;   // next movement
  uint32_t nodEnd  = 0;   // 0 = no nod in progress
  int      x = 0;         // yaw offset (deg)
  int      y = 0;         // pitch offset (deg, positive = head DOWN — measured, see settings.js joystick)
};

static const uint32_t SPEAK_FIRST_MS    = 800;
static const uint32_t SPEAK_MIN_GAP_MS  = 1500;
static const uint32_t SPEAK_GAP_SPAN_MS = 1000;   // gap = 1500..2500 ms
static const uint32_t SPEAK_NOD_MS      = 300;
static const int      SPEAK_MAX_X       = 4;
static const int      SPEAK_MAX_Y       = 2;
static const int      SPEAK_NOD_MIN     = 3;      // nod depth 3..5 (deg, downward)
static const int      SPEAK_NOD_SPAN    = 3;

// rnd(n) must return 0..n-1. Taken by reference so a stateful generator
// advances (a by-value copy would return the same numbers every call).
template <class Rnd>
inline void speak_motion_update(SpeakMotion& s, bool speaking, uint32_t now, Rnd&& rnd) {
  if (!speaking) { s = SpeakMotion(); return; }
  if (!s.active) { s.active = true; s.nextAt = now + SPEAK_FIRST_MS; s.x = s.y = 0; s.nodEnd = 0; return; }
  if (s.nodEnd != 0 && (int32_t)(now - s.nodEnd) >= 0) { s.nodEnd = 0; s.y = 0; }   // nod comes back up
  if ((int32_t)(now - s.nextAt) >= 0) {
    if (rnd(2) == 0) {                                   // nod
      s.y = SPEAK_NOD_MIN + (int)rnd(SPEAK_NOD_SPAN);   // nod = head briefly down
      s.nodEnd = now + SPEAK_NOD_MS;
    } else {                                             // small look shift
      s.x = (int)rnd(2 * SPEAK_MAX_X + 1) - SPEAK_MAX_X;
      s.y = (int)rnd(2 * SPEAK_MAX_Y + 1) - SPEAK_MAX_Y;
      s.nodEnd = 0;
    }
    s.nextAt = now + SPEAK_MIN_GAP_MS + (uint32_t)rnd(SPEAK_GAP_SPAN_MS + 1);
  }
}

}  // namespace logic

#endif  // _LOGIC_SPEAK_MOTION_H
