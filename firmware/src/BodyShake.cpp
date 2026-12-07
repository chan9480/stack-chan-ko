#include "BodyShake.h"
#include "face/RoboEyesView.h"
#include <math.h>
#include <vector>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <M5Unified.h>
#include <Avatar.h>
#include "Gesture.h"
#include "IdleMotion.h"
#include "CameraVision.h"
#include "Robot.h"
#include "Sfx.h"
#if defined(REALTIME_API)
#include "llm/RealtimeLLMBase.h"
#endif

using namespace m5avatar;
extern Avatar avatar;
extern bool isOffline;
extern volatile bool g_inAiMod;                    // RealtimeAiMod.cpp
extern volatile uint32_t gesture_suppress_until;  // Gesture.cpp — servo is moving the head
extern volatile uint32_t g_servoSelfMoveUntil;    // main.cpp — gaze-follow servo move in progress

#define SHAKE_SPIFFS_PATH "/bodyshake.json"

struct ShakeConfig {
    bool enabled     = false;   // opt-in
    int  sensitivity = 5;       // 1..10 (higher = easier to trigger)
    // Shake: face + gesture + sound only (no speech, 2026-12-07).
    // Fall (knocked over / upside down → "fallen", set back → "upright").
    bool fallEnabled = true;
    bool fallSpeak   = true;
    std::vector<String> fallPrompts, uprightPrompts;
};

static ShakeConfig g_cfg;
static SemaphoreHandle_t g_mux = NULL;
static bool g_detected = false;
static uint32_t g_shakeSfxAt = 0;

static void lock()   { if (g_mux) xSemaphoreTake(g_mux, portMAX_DELAY); }
static void unlock() { if (g_mux) xSemaphoreGive(g_mux); }

// Live detector statistics for tuning; reset on every /shake_debug read.
struct ShakeDebug {
    uint32_t samples, active, fired;
    uint32_t blockGesture, blockServo, blockSpeak, blockAfterSpeak;
    float score, maxScore, maxGyro, maxAcc, maxJerk;
};
static ShakeDebug g_dbg = {};

// Fall detector state (see fall_update below).
enum FallState { FALL_UPRIGHT = 0, FALL_FALLEN = 1 };
static int      g_fallState = FALL_UPRIGHT;
static bool     g_haveBase = false;
static float    g_bx = 0, g_by = 0, g_bz = 0;   // learned upright gravity (unit)
static float    g_tiltDeg = 0;

static float jerk_threshold(int sensitivity) {
    // 1..10 -> per-sample jerk threshold 0.45 g (hard) .. 0.18 g (easy)
    return 0.45f - (sensitivity - 1) * 0.03f;
}

static void set_defaults(ShakeConfig& c) {
    c.fallPrompts.clear();
    c.fallPrompts.push_back("너는 방금 넘어졌어. '으앗, 넘어졌어! 일으켜 줄래?' 하고 아주 짧게 도움을 청해줘.");
    c.uprightPrompts.clear();
    c.uprightPrompts.push_back("누가 넘어진 너를 다시 세워 줬어. '고마워!' 하고 아주 짧게 기뻐해줘.");
}

static void clamp_config(ShakeConfig& c) {
    if (c.sensitivity < 1) c.sensitivity = 1;
    if (c.sensitivity > 10) c.sensitivity = 10;
}

static void read_lines(JsonArray pa, std::vector<String>& out) {
    if (pa.isNull()) return;
    out.clear();
    for (JsonVariant v : pa) { String s = v.as<String>(); s.trim(); if (s.length()) out.push_back(s); }
}
static void read_fall(JsonDocument& doc, ShakeConfig& c) {
    if (doc.containsKey("fallEnabled")) c.fallEnabled = doc["fallEnabled"];
    if (doc.containsKey("fallSpeak"))   c.fallSpeak   = doc["fallSpeak"];
    read_lines(doc["fallPrompts"].as<JsonArray>(), c.fallPrompts);
    read_lines(doc["uprightPrompts"].as<JsonArray>(), c.uprightPrompts);
}
static void add_lines(JsonDocument& doc, const char* key, const std::vector<String>& v) {
    JsonArray a = doc.createNestedArray(key);
    for (auto& s : v) a.add(s);
}

static void build_json(const ShakeConfig& c, String& out) {
    DynamicJsonDocument doc(4096);
    doc["enabled"]     = c.enabled;
    doc["sensitivity"] = c.sensitivity;
    doc["detected"]    = g_detected;
    doc["fallEnabled"] = c.fallEnabled;
    doc["fallSpeak"]   = c.fallSpeak;
    add_lines(doc, "fallPrompts", c.fallPrompts);
    add_lines(doc, "uprightPrompts", c.uprightPrompts);
    serializeJson(doc, out);
}

static void load_from_spiffs() {
    ShakeConfig c;
    set_defaults(c);
    if (SPIFFS.exists(SHAKE_SPIFFS_PATH)) {
        File f = SPIFFS.open(SHAKE_SPIFFS_PATH, "r");
        if (f) {
            DynamicJsonDocument doc(4096);
            if (!deserializeJson(doc, f)) {
                c.enabled     = doc["enabled"]     | c.enabled;
                c.sensitivity = doc["sensitivity"] | c.sensitivity;
                c.fallSpeak   = doc["speak"]       | c.fallSpeak;   // older files: one shared "speak"
                read_fall(doc, c);
            }
            f.close();
        }
    }
    clamp_config(c);
    lock(); g_cfg = c; unlock();
}

String body_shake_get_json() {
    String out;
    lock(); build_json(g_cfg, out); unlock();
    return out;
}

bool body_shake_set_json(const String& json) {
    DynamicJsonDocument doc(4096);
    if (deserializeJson(doc, json)) return false;
    ShakeConfig c;
    lock(); c = g_cfg; unlock();
    if (doc.containsKey("enabled"))     c.enabled     = doc["enabled"];
    if (doc.containsKey("sensitivity")) c.sensitivity = doc["sensitivity"];
    read_fall(doc, c);
    clamp_config(c);
    String out;
    build_json(c, out);
    File f = SPIFFS.open(SHAKE_SPIFFS_PATH, "w");
    if (!f) return false;
    f.print(out);
    f.close();
    lock(); g_cfg = c; unlock();
    Serial.println("[shake] saved config to SPIFFS");
    return true;
}

String body_shake_debug_json() {
    ShakeDebug d = g_dbg;
    g_dbg = ShakeDebug{};
    g_dbg.score = d.score;
    int sens = g_cfg.sensitivity;
    char buf[512];
    snprintf(buf, sizeof(buf),
        "{\"t\":%lu,\"samples\":%lu,\"active\":%lu,\"fired\":%lu,"
        "\"blockGesture\":%lu,\"blockServo\":%lu,\"blockSpeak\":%lu,\"blockAfterSpeak\":%lu,"
        "\"score\":%.2f,\"maxScore\":%.2f,\"maxGyro\":%.1f,\"maxAcc\":%.3f,\"maxJerk\":%.3f,\"jerkThreshold\":%.2f,"
        "\"tiltDeg\":%.1f,\"fallState\":%d,\"haveBase\":%s}",
        (unsigned long)millis(), (unsigned long)d.samples, (unsigned long)d.active, (unsigned long)d.fired,
        (unsigned long)d.blockGesture, (unsigned long)d.blockServo, (unsigned long)d.blockSpeak, (unsigned long)d.blockAfterSpeak,
        d.score, d.maxScore, d.maxGyro, d.maxAcc, d.maxJerk, jerk_threshold(sens),
        g_tiltDeg, g_fallState, g_haveBase ? "true" : "false");
    return String(buf);
}

static bool llm_speaking() {
#if defined(REALTIME_API)
    if (robot && robot->llm) {
        RealtimeLLMBase* rt = (RealtimeLLMBase*)robot->llm;
        return rt->isSpeaking() || rt->getAudioLevel() > 200;
    }
#endif
    return false;
}

// Surprised reaction (face + gesture + sound, no speech). 5 s cooldown.
static bool shake_fire() {
    static uint32_t lastFireMs = 0;
    if (!g_inAiMod) return false;   // AI 대화 모드에서만

    uint32_t now = millis();
    if (now - lastFireMs < 5000) return false;
    if (llm_speaking()) return false;
    lastFireMs = now;

    Serial.println("[shake] reaction fired");
    reaction_expression(Expression::Doubt);   // "어?" surprised look, back to Neutral after
    roboeyes_view_decorate(ROBOEYES_DECO_DIZZY, 2500);
    g_shakeSfxAt = now + 350;   // sound after the face has changed (MP3 playback pauses drawing)
    idle_motion_hold(2500);
    return true;
}

// ---- Fallen over / upside down -------------------------------------------
// The IMU is in the CoreS3, which tilts with the head (pitch servo), so the
// "upright" gravity direction is learned only while the head is idle (no
// gesture, no gaze move) and the body is still, and only from samples close
// to the current baseline. Thresholds leave room for the deepest head tilt
// (Sad bows -40 deg): fallen (incl. upside down) > 70 deg for 2 s, back
// upright < 30 deg for 2 s.

// A fall line is not pushed into the conversation while Stack-chan is talking
// (it would cut its own reply); it waits here and is dropped after 10 s.
static String   g_fallPending;
static uint32_t g_fallPendingUntil = 0;

static void fall_pending_tick() {
    if (!g_fallPending.length()) return;
    uint32_t now = millis();
    if ((int32_t)(now - g_fallPendingUntil) >= 0) { g_fallPending = String(); return; }
    if (llm_speaking()) return;
#if defined(REALTIME_API)
    if (robot && robot->llm) ((RealtimeLLMBase*)(robot->llm))->pushUserText(g_fallPending);
#endif
    g_fallPending = String();
}

static void fall_react(int state) {
    if (!g_inAiMod) return;   // same gate as the shake reaction
    static uint32_t lastSpeakMs[2] = {0, 0};   // per state, so "thanks" isn't blocked by "help"
    bool speak; String prompt;
    lock();
    speak = g_cfg.fallSpeak;
    const std::vector<String>& v = state == FALL_FALLEN ? g_cfg.fallPrompts : g_cfg.uprightPrompts;
    if (!v.empty()) prompt = v[random(v.size())];
    unlock();

    reaction_expression(state == FALL_FALLEN ? Expression::Sad : Expression::Happy, 4000);
    roboeyes_view_decorate(state == FALL_FALLEN ? ROBOEYES_DECO_SWEAT : ROBOEYES_DECO_BLUSH,
                           state == FALL_FALLEN ? 4000 : 2000);
    Serial.printf("[fall] state -> %s\n", state == FALL_FALLEN ? "fallen" : "upright");

    uint32_t now = millis();
    if (speak && !isOffline && prompt.length() &&
        (lastSpeakMs[state] == 0 || now - lastSpeakMs[state] > 20000)) {
        lastSpeakMs[state] = now;
        g_fallPending = prompt;              // replaces an older, not yet spoken line
        g_fallPendingUntil = now + 10000;
        fall_pending_tick();                 // push now unless speaking
    }
}

// Runs on every IMU sample, before the shake detector's self-motion filters,
// so a fall is noticed even while Stack-chan is talking or moving its head.
static void fall_update(float ax, float ay, float az, float jerk, uint32_t now) {
    float mag = sqrtf(ax * ax + ay * ay + az * az);
    if (mag < 0.7f || mag > 1.3f) return;   // being moved: no clean gravity reading
    float ux = ax / mag, uy = ay / mag, uz = az / mag;

    bool headIdle = now >= gesture_suppress_until && now >= g_servoSelfMoveUntil;
#if defined(USE_SERVO)
    if (robot && robot->servo && robot->servo->moveInFlight()) headIdle = false;   // gaze move in progress
#endif
    bool still = jerk < 0.03f;

    // Initial baseline: average of ~2 s of still, head-idle samples.
    static float sx = 0, sy = 0, sz = 0;
    static int   sn = 0;
    if (!g_haveBase) {
        if (!(headIdle && still)) { sx = sy = sz = 0; sn = 0; return; }
        sx += ux; sy += uy; sz += uz;
        if (++sn >= 50) {
            float m = sqrtf(sx * sx + sy * sy + sz * sz);
            g_bx = sx / m; g_by = sy / m; g_bz = sz / m;
            g_haveBase = true;
            Serial.printf("[fall] upright baseline (%.2f, %.2f, %.2f)\n", g_bx, g_by, g_bz);
        }
        return;
    }

    float dot = ux * g_bx + uy * g_by + uz * g_bz;
    if (dot > 1) dot = 1; else if (dot < -1) dot = -1;
    g_tiltDeg = acosf(dot) * 57.2958f;

    // Slow re-learning (head tilt from gaze stays well inside 30 deg).
    if (g_fallState == FALL_UPRIGHT && headIdle && still && g_tiltDeg < 30.0f) {
        const float k = 0.01f;
        g_bx += (ux - g_bx) * k; g_by += (uy - g_by) * k; g_bz += (uz - g_bz) * k;
        float m = sqrtf(g_bx * g_bx + g_by * g_by + g_bz * g_bz);
        g_bx /= m; g_by /= m; g_bz /= m;
    }

    int want = g_tiltDeg > 70.0f ? FALL_FALLEN
             : g_tiltDeg < 30.0f ? FALL_UPRIGHT : g_fallState;   // 30..70: keep current
    static int      candidate = FALL_UPRIGHT;
    static uint32_t candidateSince = 0;
    if (want == g_fallState) { candidate = want; candidateSince = 0; }
    else {
        if (want != candidate || candidateSince == 0) { candidate = want; candidateSince = now; }
        if (now - candidateSince >= 2000) {
            g_fallState = want;
            candidateSince = 0;
            fall_react(want);
        }
    }
    if (g_fallState != FALL_UPRIGHT) idle_motion_hold(500);   // no idle gestures while lying down
}

void body_shake_tick() {
    fall_pending_tick();
    if (g_shakeSfxAt != 0 && (int32_t)(millis() - g_shakeSfxAt) >= 0) {
        g_shakeSfxAt = 0;
        sfx_play_event("shake");   // optional SD sound bound to the "shake" event
    }
    if (!g_detected) return;
    if (camera_is_busy()) return;   // camera owns the internal I2C during capture

    static uint32_t lastReadMs = 0;
    static float score = 0.0f;
    uint32_t now = millis();
    if (now - lastReadMs < 40) return;   // ~25 Hz
    lastReadMs = now;

    bool enabled, fallEnabled; int sensitivity;
    lock(); enabled = g_cfg.enabled; fallEnabled = g_cfg.fallEnabled; sensitivity = g_cfg.sensitivity; unlock();
    if (!enabled && !fallEnabled) return;

    float gx, gy, gz, ax, ay, az;
    if (!M5.Imu.getAccel(&ax, &ay, &az)) return;
    static float lastAx = 0, lastAy = 0, lastAz = 0;
    static bool haveLast = false;
    float jerk = haveLast ? sqrtf((ax - lastAx) * (ax - lastAx) + (ay - lastAy) * (ay - lastAy) + (az - lastAz) * (az - lastAz)) : 0.0f;
    lastAx = ax; lastAy = ay; lastAz = az; haveLast = true;

    if (fallEnabled) fall_update(ax, ay, az, jerk, now);
    else if (g_fallState != FALL_UPRIGHT) g_fallState = FALL_UPRIGHT;
    if (!enabled) return;
    if (g_fallState != FALL_UPRIGHT) { score = 0.0f; return; }   // lying down: not a "shake"

    // Diagnostics before suppression, so the raw signal is visible.
    g_dbg.samples++;
    if (M5.Imu.getGyro(&gx, &gy, &gz)) {
        float gyro = sqrtf(gx * gx + gy * gy + gz * gz);
        if (gyro > g_dbg.maxGyro) g_dbg.maxGyro = gyro;
    }
    float acc = fabsf(sqrtf(ax * ax + ay * ay + az * az) - 1.0f);
    if (acc > g_dbg.maxAcc) g_dbg.maxAcc = acc;
    if (jerk > g_dbg.maxJerk) g_dbg.maxJerk = jerk;

    // Ignore the robot's own motion: gestures, gaze-follow servo moves, and the
    // speaker vibrating the case during and just after speech.
    if (now < gesture_suppress_until) { g_dbg.blockGesture++; score *= 0.7f; return; }
    if (now < g_servoSelfMoveUntil)   { g_dbg.blockServo++;   score *= 0.7f; return; }
    static uint32_t lastSpeakEndMs = 0;
    if (llm_speaking())               { g_dbg.blockSpeak++; lastSpeakEndMs = now; score *= 0.7f; return; }
    if (now - lastSpeakEndMs < 1000)  { g_dbg.blockAfterSpeak++; score *= 0.7f; return; }
    g_dbg.active++;

    // Measured on the robot: jerk ~0.006 g at rest, ~0.2-1.9 g when lifted or
    // shaken. Count runs of spikes; one isolated knock scores 1 and does not fire.
    score = score * 0.85f + (jerk > jerk_threshold(sensitivity) ? 1.0f : 0.0f);
    g_dbg.score = score;
    if (score > g_dbg.maxScore) g_dbg.maxScore = score;

    if (score > 1.8f && shake_fire()) {
        g_dbg.fired++;
        Serial.printf("[shake] (imu) score=%.2f\n", score);
        score = 0.0f;
    }
}

void body_shake_init() {
    if (g_mux == NULL) g_mux = xSemaphoreCreateMutex();
    load_from_spiffs();
    g_detected = M5.Imu.isEnabled();
    Serial.printf("[shake] %s (enabled=%d)\n", g_detected ? "IMU ready" : "no IMU — disabled", g_cfg.enabled ? 1 : 0);
}
