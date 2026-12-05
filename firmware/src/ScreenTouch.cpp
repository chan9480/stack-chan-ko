#include <Arduino.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <M5Unified.h>
#include <Avatar.h>
#include "ScreenTouch.h"
#include "IdleMotion.h"
#include "IdleTalk.h"
#include "PetReaction.h"
#include "CameraVision.h"

using namespace m5avatar;
extern Avatar avatar;

// SCREEN touch config. File name kept from before the rename so saved
// settings survive the update.
#define SCREEN_TOUCH_SPIFFS_PATH  "/touch.json"

// Config is only touched from the loop task — no mutex needed.
static bool g_lookEnabled    = true;
static bool g_strokeEnabled  = true;
static int  g_strokeThreshold = 120;   // accumulated drag pixels to count as a stroke
// Drag distance above which a release is no longer a tap (well below the
// stroke threshold, so a short rub never toggles listening).
static const int TAP_MAX_DRAG_PX = 40;
static bool g_releaseWasDrag = false;

bool screen_touch_release_was_drag() { return g_releaseWasDrag; }

static void load_from_spiffs() {
    if (!SPIFFS.exists(SCREEN_TOUCH_SPIFFS_PATH)) {
        Serial.println("[screen] no touch.json — using defaults");
        return;
    }
    File f = SPIFFS.open(SCREEN_TOUCH_SPIFFS_PATH, "r");
    if (!f) return;
    String body = f.readString();
    f.close();
    DynamicJsonDocument doc(512);
    if (deserializeJson(doc, body)) { Serial.println("[screen] parse error — defaults"); return; }
    g_lookEnabled     = doc["lookEnabled"]     | g_lookEnabled;
    g_strokeEnabled   = doc["strokeEnabled"]   | g_strokeEnabled;
    g_strokeThreshold = doc["strokeThreshold"] | g_strokeThreshold;
    if (g_strokeThreshold < 20) g_strokeThreshold = 20;
    Serial.println("[screen] loaded config from SPIFFS");
}

String screen_touch_get_json() {
    DynamicJsonDocument doc(512);
    doc["lookEnabled"]     = g_lookEnabled;
    doc["strokeEnabled"]   = g_strokeEnabled;
    doc["strokeThreshold"] = g_strokeThreshold;
    String out; serializeJson(doc, out); return out;
}

bool screen_touch_set_json(const String& json) {
    DynamicJsonDocument doc(512);
    if (deserializeJson(doc, json)) return false;
    if (doc.containsKey("lookEnabled"))     g_lookEnabled     = doc["lookEnabled"];
    if (doc.containsKey("strokeEnabled"))   g_strokeEnabled   = doc["strokeEnabled"];
    if (doc.containsKey("strokeThreshold")) g_strokeThreshold = doc["strokeThreshold"];
    if (g_strokeThreshold < 20) g_strokeThreshold = 20;
    File f = SPIFFS.open(SCREEN_TOUCH_SPIFFS_PATH, "w");
    if (!f) { Serial.println("[screen] SPIFFS open(w) failed"); return false; }
    f.print(screen_touch_get_json());
    f.close();
    Serial.println("[screen] saved config to SPIFFS");
    return true;
}

extern volatile bool g_inAiMod;     // defined in RealtimeAiMod.cpp

void screen_touch_tick() {
    g_releaseWasDrag = false;   // per-iteration flag; clear before any early return
#if defined(ARDUINO_M5STACK_Core2) || defined(ARDUINO_M5STACK_CORES3)
    if (!g_inAiMod) return;         // 쓰담/시선은 AI 대화 모드에서만 — 포토프레임 등 스와이프 오인 방지
    if (camera_is_busy()) return;   // camera owns the internal I2C during capture
    static int strokeAccum = 0;

    auto count = M5.Touch.getCount();
    if (!count) return;
    auto t = M5.Touch.getDetail();
    int W = M5.Display.width();
    int H = M5.Display.height();
    if (W <= 0 || H <= 0) return;

    if (t.wasPressed()) strokeAccum = 0;

    if (t.isPressed()) {
        if (g_lookEnabled) {
            float h = ((float)t.x / (W * 0.5f)) - 1.0f;   // -1 (left) .. 1 (right)
            float v = ((float)t.y / (H * 0.5f)) - 1.0f;   // -1 (top)  .. 1 (bottom)
            if (h < -1) h = -1; if (h > 1) h = 1;
            if (v < -1) v = -1; if (v > 1) v = 1;
            avatar.setGaze(v, h);
            idle_motion_hold(1000);     // don't let idle yank the gaze away mid-touch
        }
        strokeAccum += abs(t.deltaX()) + abs(t.deltaY());   // also used to tell drags from taps
    }

    if (t.wasReleased()) {
        g_releaseWasDrag = strokeAccum > TAP_MAX_DRAG_PX;
        // A real stroke = enough accumulated drag, and NOT a quick flick (which
        // the mod uses to switch screens) — so we don't fight that gesture.
        if (g_strokeEnabled && !t.wasFlicked() && strokeAccum > g_strokeThreshold) {
            Serial.printf("[screen] stroke (%dpx) -> pet\n", strokeAccum);
            idle_talk_note_activity();
            pet_reaction_fire();
        }
        strokeAccum = 0;
    }
#endif
}

void screen_touch_init() {
    load_from_spiffs();
    Serial.println("[screen] ready (polled from loop)");
}
