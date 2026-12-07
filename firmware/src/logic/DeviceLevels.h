// Pure helpers (no Arduino) — included by firmware and by tests/firmware_logic.
// Percent (what people and the AI talk in) <-> device units.
#ifndef _LOGIC_DEVICE_LEVELS_H
#define _LOGIC_DEVICE_LEVELS_H

namespace logic {

inline int clamp_int(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Speaker volume: M5.Speaker 0..255.
inline int percent_to_volume(int p) { p = clamp_int(p, 0, 100); return (p * 255 + 50) / 100; }
inline int volume_to_percent(int v) { v = clamp_int(v, 0, 255); return (v * 100 + 127) / 255; }

// Screen brightness: backlight 0..255, but never darker than BRIGHTNESS_MIN so
// "0%" still leaves the eyes visible.
static const int BRIGHTNESS_MIN = 10;
inline int percent_to_brightness(int p) {
  p = clamp_int(p, 0, 100);
  return BRIGHTNESS_MIN + (p * (255 - BRIGHTNESS_MIN) + 50) / 100;
}
inline int brightness_to_percent(int b) {
  b = clamp_int(b, BRIGHTNESS_MIN, 255);
  return ((b - BRIGHTNESS_MIN) * 100 + (255 - BRIGHTNESS_MIN) / 2) / (255 - BRIGHTNESS_MIN);
}

}  // namespace logic

#endif  // _LOGIC_DEVICE_LEVELS_H
