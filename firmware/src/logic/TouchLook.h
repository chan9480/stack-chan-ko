// Pure helper (no Arduino) — included by firmware and by tests/firmware_logic.
// Screen touch → head turn, relative to where the head points now. The screen
// centre is the reference: touching left turns the head left, top-right turns
// it right and up, and each tap adds to the current angle.
//
// Head offsets use the servo convention measured with the web joystick
// (settings.js): +X = right as seen by the person facing the robot,
// +Y = head DOWN, so touching the upper half gives a negative Y.
#ifndef _LOGIC_TOUCH_LOOK_H
#define _LOGIC_TOUCH_LOOK_H

namespace logic {

static const float TOUCH_DEADZONE  = 0.12f;   // around the centre: no turn on that axis
static const int   TOUCH_STEP_X    = 25;      // deg per tap at the screen edge
static const int   TOUCH_STEP_Y    = 15;
static const int   TOUCH_LIMIT_X   = 45;      // offset limits from home
static const int   TOUCH_LIMIT_UP  = -25;     // Y: up is negative
static const int   TOUCH_LIMIT_DOWN = 20;

inline float touch_axis(int pos, int size) {      // -1 .. 1, 0 at the centre
  if (size <= 0) return 0.0f;
  float half = size * 0.5f;
  float v = (pos - half) / half;
  if (v < -1.0f) v = -1.0f;
  if (v > 1.0f) v = 1.0f;
  if (v > -TOUCH_DEADZONE && v < TOUCH_DEADZONE) v = 0.0f;
  return v;
}

inline int touch_round(float v) { return (int)(v < 0 ? v - 0.5f : v + 0.5f); }

// New head target (offsets from home) after a tap at (x, y) on a W x H screen,
// starting from the current offsets.
inline void touch_look_target(int curX, int curY, int x, int y, int W, int H, int& outX, int& outY) {
  int nx = curX + touch_round(touch_axis(x, W) * TOUCH_STEP_X);
  int ny = curY + touch_round(touch_axis(y, H) * TOUCH_STEP_Y);   // lower half -> +Y (down)
  outX = nx < -TOUCH_LIMIT_X ? -TOUCH_LIMIT_X : (nx > TOUCH_LIMIT_X ? TOUCH_LIMIT_X : nx);
  outY = ny < TOUCH_LIMIT_UP ? TOUCH_LIMIT_UP : (ny > TOUCH_LIMIT_DOWN ? TOUCH_LIMIT_DOWN : ny);
}

}  // namespace logic

#endif  // _LOGIC_TOUCH_LOOK_H
