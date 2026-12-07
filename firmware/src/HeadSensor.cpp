#include "HeadSensor.h"
#include <M5Unified.h>
#include "PetReaction.h"
#include "CameraVision.h"
#include "Robot.h"
#include "Gesture.h"
#if defined(REALTIME_API)
#include "llm/RealtimeLLMBase.h"
#endif

#define SI12T_ADDR      0x68
#define SI12T_FREQ      100000
#define SI12T_REG_SEN1  0x02   // CH1 low nibble, CH2 high nibble
#define SI12T_REG_SEN2  0x03   // CH3 low nibble
#define SI12T_REG_CFG   0x08
#define SI12T_REG_CTRL  0x09
#define SI12T_REG_REF_RST_1 0x0A
#define SI12T_REG_CH_ON_1   0x0C
#define SI12T_REG_CAL_ON_1  0x0E
#define SI12T_REG_OUTPUT_1  0x10   // 2 bits per channel: CH1 0:1, CH2 2:3, CH3 4:5

// Si12T/TSM12 middle-sensitivity level ChxM[2:0]: 0 = most sensitive (detects
// through a 14-16 mm panel) .. 7 = least (3-5 mm). The original StackChan uses
// 3 (8-10 mm); M5Stack notes that more sensitive settings registered head
// movement near the tilt limit as contact. HL bit 0 (+/-20 % thresholds).
static uint8_t level_from_sensitivity(int s) {
  if (s < 1) s = 1;
  if (s > 10) s = 10;
  return (uint8_t)(((10 - s) * 7 + 4) / 9);   // 10->0, 6->3, 1->7
}

static bool     g_detected = false;
static uint8_t  g_level[3] = {0, 0, 0};   // zones 1..3 (front..back per the original firmware); 0 none .. 3 high
static uint32_t g_strokes = 0;
// Diagnostics for /head_sensor_debug: peaks since the last read, so a short
// contact between two polls is still visible.
static uint8_t  g_peak[3] = {0, 0, 0};
static uint8_t  g_lastRaw = 0;
static uint32_t g_reads = 0, g_contactReads = 0;
static int      g_minPos = 0, g_maxPos = 0;

// Runtime re-baselining. The Si12T reference drifts after servo moves and
// speaker vibration, which leaves ghost "touched" readings (reported by other
// StackChan builders; ghosts mostly read level 1, sometimes 2). Re-run the
// init sequence when the pad has been quiet, never while a hand is on it
// (that would learn the hand as the baseline).
#define RECAL_QUIET_MS     3000    // pad must be untouched this long first
#define RECAL_MIN_GAP_MS   30000   // at most one quiet recalibration per 30 s
#define RECAL_STUCK_MS     15000   // contact longer than this = stuck -> force
#define RECAL_LOCKOUT_MS   1500    // ignore the pad right after recalibrating
static bool     g_recalPending = false;
static uint32_t g_recalNotBefore = 0;
static uint32_t g_lastRecalMs = 0;
static uint32_t g_lockoutUntil = 0;
static uint32_t g_recals = 0;

// Tap / double tap: a short contact (<= 350 ms) that barely moves across the
// zones and did not become a pet. Two taps within 600 ms = double tap, which
// starts/stops listening (the screen tap is now only "look where I touched").
#define TAP_MAX_MS         350
#define TAP_MAX_MOVE       30      // of -100..100
#define DOUBLE_TAP_GAP_MS  600     // first tap release -> second tap release
static volatile bool g_doubleTap = false;
static uint32_t g_taps = 0, g_doubleTaps = 0;

static bool wr(uint8_t reg, uint8_t v) {
  return M5.In_I2C.writeRegister8(SI12T_ADDR, reg, v, SI12T_FREQ);
}
static uint8_t rd(uint8_t reg) {
  return M5.In_I2C.readRegister8(SI12T_ADDR, reg, SI12T_FREQ);
}

// Same register sequence as the original firmware's init; also used to
// re-baseline at runtime. Returns the sensitivity level written.
static uint8_t write_init_sequence() {
  for (uint8_t reg = SI12T_REG_REF_RST_1; reg <= SI12T_REG_CAL_ON_1 + 1; reg++) wr(reg, 0x00);   // 0x0A..0x0F
  wr(SI12T_REG_CTRL, 0x0F);
  wr(SI12T_REG_CTRL, 0x07);
  wr(SI12T_REG_CFG, 0x22);
  uint8_t lv = level_from_sensitivity(pet_reaction_sensitivity());
  uint8_t sens = (uint8_t)((lv << 4) | lv);   // 0x33 at the default sensitivity
  for (uint8_t reg = SI12T_REG_SEN1; reg <= SI12T_REG_SEN1 + 4; reg++) wr(reg, sens);            // 0x02..0x06
  return lv;
}

static void recalibrate(const char* why) {
  write_init_sequence();   // no delay here: the lockout below covers settling
  uint32_t now = millis();
  g_lastRecalMs = now;
  g_lockoutUntil = now + RECAL_LOCKOUT_MS;
  g_recalPending = false;
  g_recals++;
  Serial.printf("[head] recalibrated (%s)\n", why);
}

static bool robot_speaking() {
#if defined(REALTIME_API)
  if (robot && robot->llm) {
    RealtimeLLMBase* rt = (RealtimeLLMBase*)robot->llm;
    return rt->isSpeaking() || rt->getAudioLevel() > 200;
  }
#endif
  return false;
}

void head_sensor_init() {
  if (!M5.In_I2C.scanID(SI12T_ADDR, SI12T_FREQ)) {
    Serial.println("[head] Si12T not found at 0x68 — head sensor disabled");
    return;
  }
  // Same sequence and values as M5Stack's original StackChan firmware
  // (hal_head_sensor / Si12T driver): enable reference calibration and
  // sensing on every channel, software reset + sleep mode, CTRL1 = auto mode,
  // first-contact 10 s, medium/high output, response 4 cycles, then the
  // low-sensitivity table at level 3 (0x33) on all sensitivity registers.
  // An earlier partial setup (only CH1..CH3 bits, different order) left the
  // middle and back zones silent.
  uint8_t lv = write_init_sequence();
  delay(200);   // the original waits before the first read

  g_detected = true;
  // First re-baseline once the boot-time servo homing has settled.
  g_recalPending = true;
  g_recalNotBefore = millis() + 2000;
  Serial.printf("[head] Si12T head sensor ready (3 zones, level %u)\n", lv);
}

bool head_sensor_is_detected() { return g_detected; }

bool head_sensor_take_double_tap() {
  if (!g_doubleTap) return false;
  g_doubleTap = false;
  return true;
}

void head_sensor_set_sensitivity(int sensitivity) {
  if (!g_detected) return;
  uint8_t lv = level_from_sensitivity(sensitivity);
  uint8_t sens = (uint8_t)((lv << 4) | lv);
  for (uint8_t reg = SI12T_REG_SEN1; reg <= SI12T_REG_SEN1 + 4; reg++) wr(reg, sens);
  Serial.printf("[head] sensitivity %d -> level %u\n", sensitivity, lv);
}

void head_sensor_tick() {
  if (!g_detected) return;
  if (camera_is_busy()) return;   // camera owns the internal I2C during capture

  static uint32_t lastReadMs = 0;
  uint32_t now = millis();
  if (now - lastReadMs < 50) return;   // 20 Hz, same as the original firmware
  lastReadMs = now;

  uint8_t out = rd(SI12T_REG_OUTPUT_1);
  g_level[0] = out & 0x03;          // left
  g_level[1] = (out >> 2) & 0x03;   // middle
  g_level[2] = (out >> 4) & 0x03;   // right
  g_lastRaw = out;
  g_reads++;
  for (int i = 0; i < 3; i++) if (g_level[i] > g_peak[i]) g_peak[i] = g_level[i];

  int total = g_level[0] + g_level[1] + g_level[2];
  // Contact = at least one zone at or above the configured strength; weaker
  // readings are treated as drift (ghost touches).
  int minLevel = pet_reaction_min_level();
  bool contact = g_level[0] >= minLevel || g_level[1] >= minLevel || g_level[2] >= minLevel;
  int position = contact ? (g_level[2] * 100 - g_level[0] * 100) / total : 0;
  if (contact) {
    if (g_contactReads == 0) { g_minPos = g_maxPos = position; }
    g_contactReads++;
    if (position < g_minPos) g_minPos = position;
    if (position > g_maxPos) g_maxPos = position;
  }

  // --- Re-baselining --------------------------------------------------
  // Any raw reading (even below minLevel) counts as "not quiet", so we never
  // learn a resting hand as the baseline.
  static uint32_t quietSince = 0, rawContactSince = 0;
  static bool wasSpeaking = false;
  bool rawContact = total > 0;
  if (rawContact) { quietSince = 0; if (!rawContactSince) rawContactSince = now; }
  else            { rawContactSince = 0; if (!quietSince) quietSince = now; }

  bool speaking = robot_speaking();
  if (wasSpeaking && !speaking) {            // speech just ended
    g_recalPending = true;
    if ((int32_t)(g_recalNotBefore - now) < 0) g_recalNotBefore = now;
  }
  wasSpeaking = speaking;

  if (rawContactSince && now - rawContactSince >= RECAL_STUCK_MS) {
    rawContactSince = 0;
    recalibrate("stuck contact");
    return;
  }
  if (g_recalPending && !speaking && (int32_t)(now - gesture_suppress_until) >= 0 && quietSince && now - quietSince >= RECAL_QUIET_MS &&
      (int32_t)(now - g_recalNotBefore) >= 0 &&
      (g_lastRecalMs == 0 || now - g_lastRecalMs >= RECAL_MIN_GAP_MS)) {
    recalibrate(g_lastRecalMs == 0 ? "boot" : "after speech");
    return;
  }

  // 0 idle, 1 in contact, 2 stroke already handled for this contact
  static int state = 0;
  static int startPos = 0;
  static uint32_t startMs = 0;
  static int maxMove = 0;
  static uint32_t lastTapMs = 0;

  if ((int32_t)(now - g_lockoutUntil) < 0) { state = 0; lastTapMs = 0; return; }   // settling after recalibration

  switch (state) {
    case 0:
      if (contact) { state = 1; startPos = position; startMs = now; maxMove = 0; }
      break;
    case 1:
      if (contact && abs(position - startPos) > maxMove) maxMove = abs(position - startPos);
      if (!contact) {
        state = 0;
        if (now - startMs <= TAP_MAX_MS && maxMove <= TAP_MAX_MOVE) {
          g_taps++;
          if (lastTapMs && now - lastTapMs <= DOUBLE_TAP_GAP_MS) {
            lastTapMs = 0;
            g_doubleTaps++;
            g_doubleTap = true;
            Serial.println("[head] double tap");
          } else {
            lastTapMs = now;
          }
        }
        break;
      }
      // A stroke moves across the zones; a steady hand resting on the head for
      // a while also counts, since the head is small and strokes can be short.
      if ((now - startMs >= 100 && abs(position - startPos) > 40) || (now - startMs >= 1200)) {
        state = 2;
        lastTapMs = 0;   // a pet is not half of a double tap
        g_strokes++;
        Serial.printf("[head] pet (pos %d -> %d, %ums)\n", startPos, position, (unsigned)(now - startMs));
        pet_reaction_fire();
      }
      break;
    default:
      if (!contact) state = 0;
      break;
  }
}

String head_sensor_debug_json() {
  char buf[280];
  uint32_t now = millis();
  snprintf(buf, sizeof(buf),
           "{\"t\":%lu,\"detected\":%s,\"raw\":%u,\"peakL\":%u,\"peakM\":%u,\"peakR\":%u,"
           "\"reads\":%lu,\"contactReads\":%lu,\"minPos\":%d,\"maxPos\":%d,\"strokes\":%lu,"
           "\"minLevel\":%d,\"recals\":%lu,\"lastRecalAgoMs\":%ld,\"recalPending\":%s,"
           "\"taps\":%lu,\"doubleTaps\":%lu}",
           (unsigned long)now, g_detected ? "true" : "false", g_lastRaw, g_peak[0], g_peak[1], g_peak[2],
           (unsigned long)g_reads, (unsigned long)g_contactReads, g_minPos, g_maxPos, (unsigned long)g_strokes,
           pet_reaction_min_level(), (unsigned long)g_recals,
           g_lastRecalMs ? (long)(now - g_lastRecalMs) : -1L, g_recalPending ? "true" : "false",
           (unsigned long)g_taps, (unsigned long)g_doubleTaps);
  g_peak[0] = g_peak[1] = g_peak[2] = 0;
  g_reads = g_contactReads = 0;
  g_minPos = g_maxPos = 0;
  return String(buf);
}

String head_sensor_get_json() {
  char buf[128];
  snprintf(buf, sizeof(buf), "{\"detected\":%s,\"left\":%u,\"middle\":%u,\"right\":%u,\"strokes\":%lu}",
           g_detected ? "true" : "false", g_level[0], g_level[1], g_level[2], (unsigned long)g_strokes);
  return String(buf);
}
