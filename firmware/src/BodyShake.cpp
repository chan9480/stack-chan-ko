#include "BodyShake.h"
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
#include "IdleTalk.h"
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
    bool speak       = true;
    std::vector<String> prompts;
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

static float jerk_threshold(int sensitivity) {
    // 1..10 -> per-sample jerk threshold 0.45 g (hard) .. 0.18 g (easy)
    return 0.45f - (sensitivity - 1) * 0.03f;
}

static void set_defaults(ShakeConfig& c) {
    c.prompts.clear();
    c.prompts.push_back("누가 나를 들어 올렸어! 깜짝 놀란 듯 '우와, 높다!' 하고 아주 짧게 말해줘.");
    c.prompts.push_back("몸이 흔들렸어. '어어, 어지러워~' 하고 귀엽게 짧게 말해줘.");
}

static void clamp_config(ShakeConfig& c) {
    if (c.sensitivity < 1) c.sensitivity = 1;
    if (c.sensitivity > 10) c.sensitivity = 10;
}

static void read_prompts(JsonArray pa, ShakeConfig& c) {
    if (pa.isNull()) return;
    c.prompts.clear();
    for (JsonVariant v : pa) { String s = v.as<String>(); s.trim(); if (s.length()) c.prompts.push_back(s); }
}

static void build_json(const ShakeConfig& c, String& out) {
    DynamicJsonDocument doc(2048);
    doc["enabled"]     = c.enabled;
    doc["sensitivity"] = c.sensitivity;
    doc["speak"]       = c.speak;
    doc["detected"]    = g_detected;
    JsonArray pa = doc.createNestedArray("prompts");
    for (auto& s : c.prompts) pa.add(s);
    serializeJson(doc, out);
}

static void load_from_spiffs() {
    ShakeConfig c;
    set_defaults(c);
    if (SPIFFS.exists(SHAKE_SPIFFS_PATH)) {
        File f = SPIFFS.open(SHAKE_SPIFFS_PATH, "r");
        if (f) {
            DynamicJsonDocument doc(2048);
            if (!deserializeJson(doc, f)) {
                c.enabled     = doc["enabled"]     | c.enabled;
                c.sensitivity = doc["sensitivity"] | c.sensitivity;
                c.speak       = doc["speak"]       | c.speak;
                read_prompts(doc["prompts"].as<JsonArray>(), c);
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
    DynamicJsonDocument doc(2048);
    if (deserializeJson(doc, json)) return false;
    ShakeConfig c;
    lock(); c = g_cfg; unlock();
    if (doc.containsKey("enabled"))     c.enabled     = doc["enabled"];
    if (doc.containsKey("sensitivity")) c.sensitivity = doc["sensitivity"];
    if (doc.containsKey("speak"))       c.speak       = doc["speak"];
    read_prompts(doc["prompts"].as<JsonArray>(), c);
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
    char buf[400];
    snprintf(buf, sizeof(buf),
        "{\"t\":%lu,\"samples\":%lu,\"active\":%lu,\"fired\":%lu,"
        "\"blockGesture\":%lu,\"blockServo\":%lu,\"blockSpeak\":%lu,\"blockAfterSpeak\":%lu,"
        "\"score\":%.2f,\"maxScore\":%.2f,\"maxGyro\":%.1f,\"maxAcc\":%.3f,\"maxJerk\":%.3f,\"jerkThreshold\":%.2f}",
        (unsigned long)millis(), (unsigned long)d.samples, (unsigned long)d.active, (unsigned long)d.fired,
        (unsigned long)d.blockGesture, (unsigned long)d.blockServo, (unsigned long)d.blockSpeak, (unsigned long)d.blockAfterSpeak,
        d.score, d.maxScore, d.maxGyro, d.maxAcc, d.maxJerk, jerk_threshold(sens));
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

// Surprised reaction. 5 s cooldown; speech at most every 15 s.
static bool shake_fire() {
    static uint32_t lastFireMs = 0, lastSpeakMs = 0;
    if (!g_inAiMod) return false;   // AI 대화 모드에서만
    bool speak; String prompt;
    lock();
    speak = g_cfg.speak;
    if (speak && !g_cfg.prompts.empty()) prompt = g_cfg.prompts[random(g_cfg.prompts.size())];
    unlock();

    uint32_t now = millis();
    if (now - lastFireMs < 5000) return false;
    if (llm_speaking()) return false;
    lastFireMs = now;

    Serial.println("[shake] reaction fired");
    reaction_expression(Expression::Doubt);   // "어?" surprised look, back to Neutral after
    gesture_play(Expression::Doubt);
    g_shakeSfxAt = now + 350;   // sound after the face has changed (MP3 playback pauses drawing)
    idle_motion_hold(2500);
    idle_talk_note_activity();

    if (speak && !isOffline && prompt.length() && (now - lastSpeakMs > 15000)) {
#if defined(REALTIME_API)
        if (robot && robot->llm) {
            ((RealtimeLLMBase*)(robot->llm))->pushUserText(prompt);
            lastSpeakMs = now;
        }
#endif
    }
    return true;
}

void body_shake_tick() {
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

    bool enabled; int sensitivity;
    lock(); enabled = g_cfg.enabled; sensitivity = g_cfg.sensitivity; unlock();
    if (!enabled) return;

    float gx, gy, gz, ax, ay, az;
    if (!M5.Imu.getAccel(&ax, &ay, &az)) return;
    static float lastAx = 0, lastAy = 0, lastAz = 0;
    static bool haveLast = false;
    float jerk = haveLast ? sqrtf((ax - lastAx) * (ax - lastAx) + (ay - lastAy) * (ay - lastAy) + (az - lastAz) * (az - lastAz)) : 0.0f;
    lastAx = ax; lastAy = ay; lastAz = az; haveLast = true;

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
    if (now - lastSpeakEndMs < 2000)  { g_dbg.blockAfterSpeak++; score *= 0.7f; return; }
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
