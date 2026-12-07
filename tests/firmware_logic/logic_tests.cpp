// Host-side tests for the pure logic headers in firmware/src/logic/.
// These are the same headers the firmware includes (no copies).
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <random>
#include "logic/Easing.h"
#include "logic/SpeakMotion.h"
#include "logic/DeviceLevels.h"
#include "logic/ServoSafety.h"
#include "logic/TouchLook.h"
#include "logic/IdleTiming.h"
#include "logic/IdleHead.h"

static int g_fail = 0, g_pass = 0;
#define CHECK(c) do { if (c) g_pass++; else { g_fail++; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

// Deterministic random (fixed seed) so the tests are repeatable. (A plain LCG's
// low bits repeat with a short period and made every pick the same.)
struct Lcg {
  std::mt19937 g;
  explicit Lcg(uint32_t seed) : g(seed) {}
  uint32_t operator()(uint32_t n) { return n ? (uint32_t)(g() % n) : 0; }
};

static void test_easing() {
  using namespace logic;
  CHECK(smoothstep01(0.0f) == 0.0f);
  CHECK(smoothstep01(1.0f) == 1.0f);
  CHECK(smoothstep01(-1.0f) == 0.0f && smoothstep01(2.0f) == 1.0f);
  CHECK(smoothstep01(0.5f) > 0.49f && smoothstep01(0.5f) < 0.51f);
  CHECK(ease_step_count(200, 25) == 8);
  CHECK(ease_step_count(210, 25) == 9);
  CHECK(ease_step_count(0, 25) == 1);
  CHECK(ease_step_count(100, 0) == 1);
  // Ends exactly on the target, never overshoots, monotonic both ways.
  const int cases[][2] = { {0, 40}, {40, 0}, {150, 117}, {-10, 10}, {90, 90} };
  for (auto& c : cases) {
    int from = c[0], to = c[1], n = ease_step_count(300, 25);
    int prev = from;
    bool mono = true, inside = true;
    for (int i = 1; i <= n; i++) {
      int p = ease_position(from, to, i, n);
      if (to >= from ? p < prev : p > prev) mono = false;
      int lo = from < to ? from : to, hi = from < to ? to : from;
      if (p < lo || p > hi) inside = false;
      prev = p;
    }
    CHECK(ease_position(from, to, n, n) == to);
    CHECK(mono);
    CHECK(inside);
  }
  // Soft start: the first slice moves less than an even (linear) slice would.
  CHECK(ease_position(0, 80, 1, 8) < 80 / 8);
}

static void test_speak_motion() {
  using namespace logic;
  SpeakMotion s;
  Lcg rnd(12345);
  // Not speaking: stays neutral.
  speak_motion_update(s, false, 0, rnd);
  CHECK(!s.active && s.x == 0 && s.y == 0);
  // Start speaking: no movement before SPEAK_FIRST_MS.
  uint32_t t = 1000;
  speak_motion_update(s, true, t, rnd);
  CHECK(s.active && s.x == 0 && s.y == 0);
  speak_motion_update(s, true, t + SPEAK_FIRST_MS - 1, rnd);
  CHECK(s.x == 0 && s.y == 0);
  // Run 2 minutes at the servo task's 200 ms tick and check every bound.
  uint32_t lastMove = 0; int moves = 0, nods = 0, shifts = 0;
  bool boundsOk = true, gapOk = true, nodReturns = true;
  uint32_t prevNext = s.nextAt;
  for (uint32_t now = t; now < t + 120000; now += 200) {
    speak_motion_update(s, true, now, rnd);
    if (s.x < -SPEAK_MAX_X || s.x > SPEAK_MAX_X) boundsOk = false;
    if (s.y < -SPEAK_MAX_Y || s.y > SPEAK_NOD_MIN + SPEAK_NOD_SPAN - 1) boundsOk = false;
    if (s.nextAt != prevNext) {                      // a movement happened at `now`
      uint32_t gap = s.nextAt - now;
      if (gap < SPEAK_MIN_GAP_MS || gap > SPEAK_MIN_GAP_MS + SPEAK_GAP_SPAN_MS) gapOk = false;
      if (s.nodEnd) nods++; else shifts++;
      moves++; lastMove = now; prevNext = s.nextAt;
    }
    if (s.nodEnd == 0 && s.y > SPEAK_MAX_Y) nodReturns = false;    // nod depth only while nodding
  }
  CHECK(boundsOk);
  CHECK(gapOk);
  CHECK(nodReturns);
  CHECK(moves >= 120000 / 2600 && moves <= 120000 / 1500 + 1);     // one per 1.5–2.5 s
  CHECK(nods > 0 && shifts > 0);
  (void)lastMove;
  // A nod comes back up after SPEAK_NOD_MS.
  SpeakMotion n; Lcg zero(0);
  speak_motion_update(n, true, 0, zero);
  struct AlwaysNod { uint32_t operator()(uint32_t m) { return 0; } } nod;   // rnd(2)==0 -> nod
  speak_motion_update(n, true, SPEAK_FIRST_MS, nod);
  CHECK(n.y >= SPEAK_NOD_MIN && n.nodEnd == SPEAK_FIRST_MS + SPEAK_NOD_MS);   // nod = head down (+Y)
  speak_motion_update(n, true, SPEAK_FIRST_MS + SPEAK_NOD_MS, nod);
  CHECK(n.y == 0 && n.nodEnd == 0);
  // Stopping speech resets everything.
  speak_motion_update(n, false, 99999, nod);
  CHECK(!n.active && n.x == 0 && n.y == 0);
}

static void test_device_levels() {
  using namespace logic;
  CHECK(percent_to_volume(0) == 0 && percent_to_volume(100) == 255);
  CHECK(percent_to_volume(-5) == 0 && percent_to_volume(150) == 255);
  CHECK(volume_to_percent(0) == 0 && volume_to_percent(255) == 100);
  bool roundTrip = true;
  for (int p = 0; p <= 100; p++) {
    if (volume_to_percent(percent_to_volume(p)) != p) roundTrip = false;
    if (brightness_to_percent(percent_to_brightness(p)) != p) roundTrip = false;
  }
  CHECK(roundTrip);
  CHECK(percent_to_brightness(0) == BRIGHTNESS_MIN);   // never fully dark
  CHECK(percent_to_brightness(100) == 255);
  CHECK(brightness_to_percent(0) == 0 && brightness_to_percent(300) == 100);
  CHECK(brightness_to_percent(180) == 69);             // the old fixed value
}

static void test_servo_safety() {
  using namespace logic;
  CHECK(clamp_pitch_abs(90) == 90);
  CHECK(clamp_pitch_abs(0) == PITCH_SAFE_MIN_DEG);
  CHECK(clamp_pitch_abs(200) == PITCH_SAFE_MAX_DEG);
  // Same as the library: raw = map(deg, 0, 300, 1023, 0) with Arduino's
  // integer map(): (deg * -1023) / 300 + 1023, truncating toward zero.
  bool sameAsMap = true;
  for (int d = 0; d <= 300; d++) if (scs_raw_from_deg(d) != (int)((long)d * -1023L / 300L + 1023L)) sameAsMap = false;
  CHECK(sameAsMap);
  CHECK(scs_raw_from_deg(0) == 1023 && scs_raw_from_deg(300) == 0 && scs_raw_from_deg(90) == 717);
  CHECK(scs_raw_from_deg(-10) == 1023 && scs_raw_from_deg(400) == 0);
  // The safe range maps inside the original firmware's pitch raw limits 630..898.
  CHECK(scs_raw_from_deg(PITCH_SAFE_MIN_DEG) <= 898 && scs_raw_from_deg(PITCH_SAFE_MAX_DEG) >= 630);
  // Current home (center 90) with the gestures in use stays inside: Sad bow -40, joystick +30 is clamped.
  CHECK(clamp_pitch_abs(90 - 40) == 50);
  CHECK(clamp_pitch_abs(90 + 30) == PITCH_SAFE_MAX_DEG);
}

static void test_touch_look() {
  using namespace logic;
  const int W = 320, H = 240;
  int x, y;
  touch_look_target(0, 0, 160, 120, W, H, x, y);   // centre: no turn
  CHECK(x == 0 && y == 0);
  touch_look_target(0, 0, 0, 120, W, H, x, y);     // left edge: left
  CHECK(x == -TOUCH_STEP_X && y == 0);
  touch_look_target(0, 0, 319, 120, W, H, x, y);   // right edge: right
  CHECK(x > 0 && y == 0);
  touch_look_target(0, 0, 319, 0, W, H, x, y);     // top-right: right and up (up = -Y)
  CHECK(x > 0 && y == -TOUCH_STEP_Y);
  touch_look_target(0, 0, 160, 239, W, H, x, y);   // bottom: down (+Y)
  CHECK(x == 0 && y > 0);
  touch_look_target(0, 0, 165, 125, W, H, x, y);   // inside the dead zone
  CHECK(x == 0 && y == 0);
  // Relative to the current angle, and clamped.
  touch_look_target(-20, 0, 0, 120, W, H, x, y);
  CHECK(x == -TOUCH_LIMIT_X);
  touch_look_target(-20, -10, 240, 60, W, H, x, y);   // half-right, half-up from (-20,-10)
  CHECK(x == -20 + 13 && y == -10 - 8);
  int cx = 0, cy = 0;
  for (int i = 0; i < 10; i++) touch_look_target(cx, cy, 0, 0, W, H, cx, cy);   // keep tapping top-left
  CHECK(cx == -TOUCH_LIMIT_X && cy == TOUCH_LIMIT_UP);
  for (int i = 0; i < 10; i++) touch_look_target(cx, cy, 319, 239, W, H, cx, cy);
  CHECK(cx == TOUCH_LIMIT_X && cy == TOUCH_LIMIT_DOWN);
}

static void test_idle_timing() {
  using namespace logic;
  CHECK(idle_energy_scale(1) == 1.5f);
  CHECK(idle_energy_scale(10) > 0.49f && idle_energy_scale(10) < 0.51f);
  CHECK(idle_energy_scale(0) == idle_energy_scale(1) && idle_energy_scale(99) == idle_energy_scale(10));
  CHECK(idle_interval_ms(4, 12, 5, 0) >= 4000 * 0.9 && idle_interval_ms(4, 12, 5, 0) <= 4000 * 1.1);
  CHECK(idle_interval_ms(4, 12, 1, 8) == 18000);             // 12 s x 1.5
  CHECK(idle_interval_ms(4, 12, 10, 99) <= 12 * 1000 / 2 + 1); // r clamped to the span
  CHECK(idle_interval_ms(1, 1, 10, 0) == IDLE_MIN_INTERVAL_MS);   // floor
  CHECK(idle_interval_ms(10, 2, 5, 0) == idle_interval_ms(10, 10, 5, 0));   // max < min
  // More energy is never slower.
  bool mono = true;
  for (int e = 1; e < 10; e++) if (idle_interval_ms(6, 6, e + 1, 0) > idle_interval_ms(6, 6, e, 0)) mono = false;
  CHECK(mono);
}

static void test_idle_head() {
  using namespace logic;
  IdleHead s;
  Lcg rnd(7);
  idle_head_update(s, false, 0, 4000, rnd);
  CHECK(!s.active && s.x == 0 && s.y == 0);
  idle_head_update(s, true, 1000, 4000, rnd);          // first call only schedules
  CHECK(s.active && s.x == 0 && s.y == 0 && s.nextAt == 5000);
  idle_head_update(s, true, 4999, 4000, rnd);
  CHECK(s.nextAt == 5000);                             // not yet
  bool inRange = true, moved = false, schedOk = true;
  int centres = 0, glances = 0;
  uint32_t now = 5000;
  for (int i = 0; i < 2000; i++, now += 4000) {
    int px = s.x, py = s.y;
    idle_head_update(s, true, now, 4000, rnd);
    if (s.x < -IDLE_HEAD_MAX_X || s.x > IDLE_HEAD_MAX_X || s.y < -IDLE_HEAD_MAX_UP || s.y > IDLE_HEAD_MAX_DOWN) inRange = false;
    if (s.x != px || s.y != py) moved = true;
    if (s.nextAt != now + 4000) schedOk = false;
    if (s.x == 0 && s.y == 0) centres++;
    if (s.x == IDLE_HEAD_GLANCE_X || s.x == -IDLE_HEAD_GLANCE_X) glances++;
  }
  CHECK(inRange);
  CHECK(moved);
  CHECK(schedOk);
  CHECK(centres > 2000 / 20);      // ~10 % recentre
  CHECK(glances > 2000 / 20);      // ~10 % glance
  idle_head_update(s, false, now, 4000, rnd);          // turning it off recentres
  CHECK(!s.active && s.x == 0 && s.y == 0);
}

int main() {
  test_touch_look();
  test_idle_head();
  test_idle_timing();
  test_easing();
  test_speak_motion();
  test_device_levels();
  test_servo_safety();
  std::printf("%d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
