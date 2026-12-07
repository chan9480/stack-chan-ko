// Pure helpers (no Arduino) — included by firmware and by tests/firmware_logic.
#ifndef _LOGIC_SERVO_SAFETY_H
#define _LOGIC_SERVO_SAFETY_H

namespace logic {

// Safe pitch range in the stackchan-arduino library's absolute degrees (SCS).
// The original StackChan firmware limits pitch to 3..87 deg (raw 630..898 at
// its default zero 620, 0.32 raw per 0.1 deg). This library converts with
// raw = map(deg, 0, 300, 1023, 0), i.e. ~37..115 deg; a small margin is kept.
static const int PITCH_SAFE_MIN_DEG = 38;
static const int PITCH_SAFE_MAX_DEG = 113;

inline int clamp_pitch_abs(int deg) {
  return deg < PITCH_SAFE_MIN_DEG ? PITCH_SAFE_MIN_DEG : (deg > PITCH_SAFE_MAX_DEG ? PITCH_SAFE_MAX_DEG : deg);
}

// Same conversion as the stackchan-arduino library (SCS0009, 0..300 deg).
inline int scs_raw_from_deg(int deg) {
  long pos = 1023L - (long)deg * 1023L / 300L;
  if (pos < 0) pos = 0;
  if (pos > 1023) pos = 1023;
  return (int)pos;
}

}  // namespace logic

#endif  // _LOGIC_SERVO_SAFETY_H
