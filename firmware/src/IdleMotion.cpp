#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <Avatar.h>
#include "IdleMotion.h"
#include "logic/IdleTiming.h"
#include "Gesture.h"
#include "Robot.h"
#if defined(REALTIME_API)
#include "llm/RealtimeLLMBase.h"
#endif

using namespace m5avatar;

extern Avatar avatar;
extern volatile uint32_t gesture_suppress_until;   // from Gesture.cpp

#define IDLE_SPIFFS_PATH  "/idlemotion.json"

// Expression order matches expressions_table[] in main.cpp:
//   0 Neutral, 1 Happy, 2 Sleepy, 3 Doubt, 4 Sad, 5 Angry
static const Expression IDLE_EXPR[] = {
    Expression::Neutral, Expression::Happy, Expression::Sleepy,
    Expression::Doubt,   Expression::Sad,   Expression::Angry,
};
#define IDLE_EXPR_COUNT 6

struct IdleConfig {
    // Web "혼자 움직임 (표정)": faceEnabled — expressions + eye wander + breathing
    //   (screen only) with energy / min|maxIntervalSec.
    // Web "혼자 움직임 (행동)", each independent:
    //   motionEnabled  — "아무 일 없을 때 움직이기": the head looks around on its
    //                    own (logic/IdleHead.h, servo task) with motionEnergy /
    //                    motionMin|MaxIntervalSec. Off = head front while idle.
    //   speakMotion    — "말할 때 고개 같이 움직이기".
    //   torqueRelease  — release servo torque when still.
    // Web "페르소나": gestureEnabled ("표정에 맞춰 고개 제스처", Gesture.cpp
    //   gesture_follow_expression_tick) and ledStatus.
    bool faceEnabled    = true;
    bool motionEnabled  = true;
    int  minIntervalSec = 4;     // 표정: min seconds between expression changes
    int  maxIntervalSec = 12;    // 표정: max seconds
    int  energy         = 5;     // 표정: 1..10, higher = more frequent
    int  motionMinIntervalSec = 4;    // 행동: min seconds between gestures
    int  motionMaxIntervalSec = 12;   // 행동: max seconds
    int  motionEnergy   = 5;          // 행동: 1..10
    int  quietAfterSec  = 3;     // stay calm this long after speech ends (both)
    bool gestureEnabled = true;  // 페르소나: head gesture whenever the expression changes
    bool speakMotion    = true;  // small nods / look shifts while talking (independent)
    bool gazeWander     = true;  // random on-screen eye gaze drift
    bool blinkEnabled   = true;  // occasional blink
    int  blinkMinSec    = 3;
    int  blinkMaxSec    = 9;
    bool breath         = true;  // on-screen eye breathing + micro-saccades (no servo)
    bool torqueRelease  = true;  // release servo torque when the head is still (SCS only)
    bool ledStatus      = true;  // body LED ring shows listening / thinking / speaking
    // weights for [Neutral, Happy, Sleepy, Doubt, Sad, Angry]
    int  exprWeights[IDLE_EXPR_COUNT] = { 5, 6, 2, 3, 1, 1 };
};

static IdleConfig g_cfg;
static portMUX_TYPE g_cfgMux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t g_holdUntil = 0;

void idle_motion_hold(uint32_t ms) {
    uint32_t until = millis() + ms;
    if (until > g_holdUntil) g_holdUntil = until;
}

bool idle_motion_face_enabled() {
    portENTER_CRITICAL(&g_cfgMux); bool v = g_cfg.faceEnabled; portEXIT_CRITICAL(&g_cfgMux); return v;
}
bool idle_motion_motion_enabled() {
    portENTER_CRITICAL(&g_cfgMux); bool v = g_cfg.motionEnabled; portEXIT_CRITICAL(&g_cfgMux); return v;
}
bool idle_motion_gaze_wander() {
    portENTER_CRITICAL(&g_cfgMux); bool v = g_cfg.faceEnabled && g_cfg.gazeWander; portEXIT_CRITICAL(&g_cfgMux); return v;
}
bool idle_motion_held() { return (int32_t)(millis() - g_holdUntil) < 0; }
bool idle_motion_breath() {
    portENTER_CRITICAL(&g_cfgMux); bool v = g_cfg.faceEnabled && g_cfg.breath; portEXIT_CRITICAL(&g_cfgMux); return v;
}
uint32_t idle_motion_head_gap_ms() {
    int mn, mx, en;
    portENTER_CRITICAL(&g_cfgMux);
    mn = g_cfg.motionMinIntervalSec; mx = g_cfg.motionMaxIntervalSec; en = g_cfg.motionEnergy;
    portEXIT_CRITICAL(&g_cfgMux);
    return logic::idle_interval_ms(mn, mx, en, (uint32_t)random(mx - mn + 1));
}
bool idle_motion_gesture_enabled() {
    portENTER_CRITICAL(&g_cfgMux); bool v = g_cfg.gestureEnabled; portEXIT_CRITICAL(&g_cfgMux); return v;
}
bool idle_motion_speak_motion() {
    portENTER_CRITICAL(&g_cfgMux); bool v = g_cfg.speakMotion; portEXIT_CRITICAL(&g_cfgMux); return v;
}
bool idle_motion_led_status() {
    portENTER_CRITICAL(&g_cfgMux); bool v = g_cfg.ledStatus; portEXIT_CRITICAL(&g_cfgMux); return v;
}
bool idle_motion_torque_release() {
    portENTER_CRITICAL(&g_cfgMux); bool v = g_cfg.torqueRelease; portEXIT_CRITICAL(&g_cfgMux); return v;
}
bool idle_motion_blink(int* minSec, int* maxSec) {
    portENTER_CRITICAL(&g_cfgMux);
    bool v = g_cfg.blinkEnabled;   // blinking is silent and looks alive: not tied to 표정/행동
    if (minSec) *minSec = g_cfg.blinkMinSec;
    if (maxSec) *maxSec = g_cfg.blinkMaxSec;
    portEXIT_CRITICAL(&g_cfgMux);
    return v;
}

static void clampConfig(IdleConfig& c) {
    if (c.minIntervalSec < 1)  c.minIntervalSec = 1;
    if (c.maxIntervalSec < c.minIntervalSec) c.maxIntervalSec = c.minIntervalSec;
    if (c.maxIntervalSec > 600) c.maxIntervalSec = 600;
    if (c.quietAfterSec < 0)   c.quietAfterSec = 0;
    if (c.energy < 1)  c.energy = 1;
    if (c.energy > 10) c.energy = 10;
    if (c.motionMinIntervalSec < 1) c.motionMinIntervalSec = 1;
    if (c.motionMaxIntervalSec < c.motionMinIntervalSec) c.motionMaxIntervalSec = c.motionMinIntervalSec;
    if (c.motionMaxIntervalSec > 600) c.motionMaxIntervalSec = 600;
    if (c.motionEnergy < 1)  c.motionEnergy = 1;
    if (c.motionEnergy > 10) c.motionEnergy = 10;
    if (c.blinkMinSec < 1) c.blinkMinSec = 1;
    if (c.blinkMaxSec < c.blinkMinSec) c.blinkMaxSec = c.blinkMinSec;
    int wsum = 0;
    for (int i = 0; i < IDLE_EXPR_COUNT; i++) { if (c.exprWeights[i] < 0) c.exprWeights[i] = 0; wsum += c.exprWeights[i]; }
    if (wsum == 0) c.exprWeights[0] = 1;  // never all-zero
}

static void load_from_spiffs() {
    if (!SPIFFS.exists(IDLE_SPIFFS_PATH)) {
        Serial.println("[idle] no idlemotion.json — using defaults");
        return;
    }
    File f = SPIFFS.open(IDLE_SPIFFS_PATH, "r");
    if (!f) return;
    String body = f.readString();
    f.close();
    DynamicJsonDocument doc(2048);
    if (deserializeJson(doc, body)) {
        Serial.println("[idle] idlemotion.json parse error — using defaults");
        return;
    }
    IdleConfig c;
    // Older files have a single "enabled" (자동 움직임): it seeds both switches.
    bool legacy      = doc["enabled"]        | true;
    c.faceEnabled    = doc["faceEnabled"]    | legacy;
    c.motionEnabled  = doc["motionEnabled"]  | legacy;
    c.minIntervalSec = doc["minIntervalSec"] | c.minIntervalSec;
    c.maxIntervalSec = doc["maxIntervalSec"] | c.maxIntervalSec;
    c.quietAfterSec  = doc["quietAfterSec"]  | c.quietAfterSec;
    c.energy         = doc["energy"]         | c.energy;
    // Older files had one energy/interval for both: they seed the 행동 values.
    c.motionMinIntervalSec = doc["motionMinIntervalSec"] | c.minIntervalSec;
    c.motionMaxIntervalSec = doc["motionMaxIntervalSec"] | c.maxIntervalSec;
    c.motionEnergy   = doc["motionEnergy"]   | c.energy;
    c.speakMotion    = doc["speakMotion"]    | c.speakMotion;
    c.gestureEnabled = doc["gestureEnabled"] | c.gestureEnabled;
    c.gazeWander     = doc["gazeWander"]     | c.gazeWander;
    c.blinkEnabled   = doc["blinkEnabled"]   | c.blinkEnabled;
    c.blinkMinSec    = doc["blinkMinSec"]    | c.blinkMinSec;
    c.blinkMaxSec    = doc["blinkMaxSec"]    | c.blinkMaxSec;
    c.breath         = doc["breath"]         | c.breath;
    c.torqueRelease  = doc["torqueRelease"]  | c.torqueRelease;
    c.ledStatus      = doc["ledStatus"]      | c.ledStatus;
    JsonArray w = doc["exprWeights"].as<JsonArray>();
    if (!w.isNull()) {
        for (int i = 0; i < IDLE_EXPR_COUNT && i < (int)w.size(); i++) c.exprWeights[i] = w[i];
    }
    clampConfig(c);
    portENTER_CRITICAL(&g_cfgMux);
    g_cfg = c;
    portEXIT_CRITICAL(&g_cfgMux);
    Serial.println("[idle] loaded config from SPIFFS");
}

static void buildJson(const IdleConfig& c, String& out) {
    DynamicJsonDocument doc(2048);
    doc["faceEnabled"]    = c.faceEnabled;
    doc["motionEnabled"]  = c.motionEnabled;
    doc["minIntervalSec"] = c.minIntervalSec;
    doc["maxIntervalSec"] = c.maxIntervalSec;
    doc["quietAfterSec"]  = c.quietAfterSec;
    doc["energy"]         = c.energy;
    doc["motionMinIntervalSec"] = c.motionMinIntervalSec;
    doc["motionMaxIntervalSec"] = c.motionMaxIntervalSec;
    doc["motionEnergy"]   = c.motionEnergy;
    doc["speakMotion"]    = c.speakMotion;
    doc["gestureEnabled"] = c.gestureEnabled;
    doc["gazeWander"]     = c.gazeWander;
    doc["blinkEnabled"]   = c.blinkEnabled;
    doc["blinkMinSec"]    = c.blinkMinSec;
    doc["blinkMaxSec"]    = c.blinkMaxSec;
    doc["breath"]         = c.breath;
    doc["torqueRelease"]  = c.torqueRelease;
    doc["ledStatus"]      = c.ledStatus;
    JsonArray w = doc.createNestedArray("exprWeights");
    for (int i = 0; i < IDLE_EXPR_COUNT; i++) w.add(c.exprWeights[i]);
    serializeJson(doc, out);
}

String idle_motion_get_json() {
    IdleConfig c;
    portENTER_CRITICAL(&g_cfgMux);
    c = g_cfg;
    portEXIT_CRITICAL(&g_cfgMux);
    String out;
    buildJson(c, out);
    return out;
}

bool idle_motion_set_json(const String& json) {
    DynamicJsonDocument doc(2048);
    if (deserializeJson(doc, json)) return false;
    IdleConfig c;
    portENTER_CRITICAL(&g_cfgMux);
    c = g_cfg;
    portEXIT_CRITICAL(&g_cfgMux);
    // apply provided keys over current
    if (doc.containsKey("enabled"))        c.faceEnabled = c.motionEnabled = doc["enabled"];   // legacy clients
    if (doc.containsKey("faceEnabled"))    c.faceEnabled    = doc["faceEnabled"];
    if (doc.containsKey("motionEnabled"))  c.motionEnabled  = doc["motionEnabled"];
    if (doc.containsKey("minIntervalSec")) c.minIntervalSec = doc["minIntervalSec"];
    if (doc.containsKey("maxIntervalSec")) c.maxIntervalSec = doc["maxIntervalSec"];
    if (doc.containsKey("quietAfterSec"))  c.quietAfterSec  = doc["quietAfterSec"];
    if (doc.containsKey("energy"))         c.energy         = doc["energy"];
    if (doc.containsKey("motionMinIntervalSec")) c.motionMinIntervalSec = doc["motionMinIntervalSec"];
    if (doc.containsKey("motionMaxIntervalSec")) c.motionMaxIntervalSec = doc["motionMaxIntervalSec"];
    if (doc.containsKey("motionEnergy"))   c.motionEnergy   = doc["motionEnergy"];
    if (doc.containsKey("speakMotion"))    c.speakMotion    = doc["speakMotion"];
    if (doc.containsKey("gestureEnabled")) c.gestureEnabled = doc["gestureEnabled"];
    if (doc.containsKey("gazeWander"))     c.gazeWander     = doc["gazeWander"];
    if (doc.containsKey("blinkEnabled"))   c.blinkEnabled   = doc["blinkEnabled"];
    if (doc.containsKey("blinkMinSec"))    c.blinkMinSec    = doc["blinkMinSec"];
    if (doc.containsKey("blinkMaxSec"))    c.blinkMaxSec    = doc["blinkMaxSec"];
    if (doc.containsKey("breath"))         c.breath         = doc["breath"];
    if (doc.containsKey("torqueRelease"))  c.torqueRelease  = doc["torqueRelease"];
    if (doc.containsKey("ledStatus"))      c.ledStatus      = doc["ledStatus"];
    JsonArray w = doc["exprWeights"].as<JsonArray>();
    if (!w.isNull()) {
        for (int i = 0; i < IDLE_EXPR_COUNT && i < (int)w.size(); i++) c.exprWeights[i] = w[i];
    }
    clampConfig(c);
    portENTER_CRITICAL(&g_cfgMux);
    g_cfg = c;
    portEXIT_CRITICAL(&g_cfgMux);

    String out;
    buildJson(c, out);
    File f = SPIFFS.open(IDLE_SPIFFS_PATH, "w");
    if (!f) { Serial.println("[idle] SPIFFS open(w) failed"); return false; }
    f.print(out);
    f.close();
    Serial.println("[idle] saved config to SPIFFS");
    return true;
}

// Pick a random expression index by weight.
static int pickExpr(const IdleConfig& c) {
    int wsum = 0;
    for (int i = 0; i < IDLE_EXPR_COUNT; i++) wsum += c.exprWeights[i];
    if (wsum <= 0) return 0;
    int r = (int)random(wsum);
    for (int i = 0; i < IDLE_EXPR_COUNT; i++) {
        r -= c.exprWeights[i];
        if (r < 0) return i;
    }
    return 0;
}

// Is the robot currently speaking (realtime audio playing)?
static bool is_speaking() {
#if defined(REALTIME_API)
    if (robot && robot->llm) {
        int level = ((RealtimeLLMBase*)(robot->llm))->getAudioLevel();
        return level > 200;
    }
#endif
    return false;
}

static void idle_task(void* arg) {
    uint32_t nextFaceAt   = millis() + 2000;
    uint32_t nextMotionAt = millis() + 3000;
    uint32_t lastSpeakMs  = 0;

    for (;;) {
        delay(250);

        IdleConfig c;
        portENTER_CRITICAL(&g_cfgMux);
        c = g_cfg;
        portEXIT_CRITICAL(&g_cfgMux);

        if (!c.faceEnabled && !c.motionEnabled) { lastSpeakMs = millis(); continue; }
        if (robot == nullptr) continue;

        uint32_t now = millis();

        // Yield while speaking / held / a gesture is running.
        if (is_speaking()) { lastSpeakMs = now; continue; }
        if (now < g_holdUntil) continue;
        if (now < gesture_suppress_until) continue;

        // Blinking is not done here: the AI-mode face (RoboEyes) runs its own
        // autoblinker from these settings (idle_motion_blink), and keeps
        // blinking through the post-speech quiet window — it is silent.

        if (now - lastSpeakMs < (uint32_t)c.quietAfterSec * 1000UL) continue;

        // --- 표정 (screen): expression + gaze, own energy/interval ---
        if (c.faceEnabled && (int32_t)(now - nextFaceAt) >= 0) {
            avatar.setExpression(IDLE_EXPR[pickExpr(c)]);
            if (c.gazeWander) {
                float gx = (random(201) - 100) / 100.0f;  // -1.0 .. 1.0
                float gy = (random(201) - 100) / 100.0f;
                avatar.setGaze(gy, gx);
            }
            nextFaceAt = now + logic::idle_interval_ms(c.minIntervalSec, c.maxIntervalSec, c.energy,
                                                       (uint32_t)random(c.maxIntervalSec - c.minIntervalSec + 1));
        }
    }
}

void idle_motion_init() {
    load_from_spiffs();
    xTaskCreatePinnedToCore(idle_task, "idle_motion", 4096, NULL, 1, NULL, APP_CPU_NUM);
    Serial.println("[idle] task started");
}
