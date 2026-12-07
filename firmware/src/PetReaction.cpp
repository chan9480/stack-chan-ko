#include <Arduino.h>
#include <math.h>
#include <vector>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <M5Unified.h>
#include <Avatar.h>
#include "PetReaction.h"
#include "face/RoboEyesView.h"
#include "Gesture.h"
#include "IdleMotion.h"
#include "CameraVision.h"
#include "Robot.h"
#include "Sfx.h"
#include "HeadSensor.h"
#if defined(REALTIME_API)
#include "llm/RealtimeLLMBase.h"
#endif

using namespace m5avatar;
extern Avatar avatar;
extern bool isOffline;

#define PET_SPIFFS_PATH  "/petreaction.json"

// Petting is detected ONLY by the head sensor (HeadSensor.cpp). Every option
// here (enabled, sensitivity, speech, lines) applies to that sensor. Lifting /
// shaking the body is a separate reaction (BodyShake.cpp).
struct PetConfig {
    bool enabled    = true;
    // 1..10 (higher = more sensitive), mapped to the head sensor level. Stored
    // as "headSensitivity": the old "sensitivity" key belonged to the former
    // IMU detector and is ignored. 6 = the original StackChan setting.
    int  sensitivity = 6;
    // Minimum Si12T output level (1..3) that counts as contact. Ghost touches
    // after servo moves / speaker vibration mostly read 1, sometimes 2.
    int  minLevel = 2;
    bool speakOnPet = true;
    std::vector<String> prompts;
};

static PetConfig g_cfg;
static SemaphoreHandle_t g_mux = NULL;

static void lock()   { if (g_mux) xSemaphoreTake(g_mux, portMAX_DELAY); }
static void unlock() { if (g_mux) xSemaphoreGive(g_mux); }

static void set_defaults(PetConfig& c) {
    c.prompts.clear();
    c.prompts.push_back("쓰다듬어줘서 기분 좋아! '헤헤' 하고 행복하게 반응해줘. 아주 짧게.");
    c.prompts.push_back("간지러워~ 하면서 좋아하는 한마디 해줘. 짧게.");
    c.prompts.push_back("관심 받아서 신난 강아지처럼 짧게 좋아해줘.");
}

static void clampConfig(PetConfig& c) {
    if (c.sensitivity < 1) c.sensitivity = 1;
    if (c.sensitivity > 10) c.sensitivity = 10;
    if (c.minLevel < 1) c.minLevel = 1;
    if (c.minLevel > 3) c.minLevel = 3;
}

static bool is_speaking() {
#if defined(REALTIME_API)
    if (robot && robot->llm) return ((RealtimeLLMBase*)(robot->llm))->getAudioLevel() > 200;
#endif
    return false;
}

static void load_from_spiffs() {
    PetConfig c;
    set_defaults(c);
    if (SPIFFS.exists(PET_SPIFFS_PATH)) {
        File f = SPIFFS.open(PET_SPIFFS_PATH, "r");
        if (f) {
            String body = f.readString();
            f.close();
            DynamicJsonDocument doc(2048);
            if (!deserializeJson(doc, body)) {
                c.enabled     = doc["enabled"]     | c.enabled;
                c.sensitivity = doc["headSensitivity"] | c.sensitivity;
                c.minLevel    = doc["minLevel"]    | c.minLevel;
                c.speakOnPet  = doc["speakOnPet"]  | c.speakOnPet;
                JsonArray pa = doc["prompts"].as<JsonArray>();
                if (!pa.isNull()) {
                    c.prompts.clear();
                    for (JsonVariant v : pa) { String s = v.as<String>(); s.trim(); if (s.length()) c.prompts.push_back(s); }
                }
            }
        }
    } else {
        Serial.println("[pet] no petreaction.json — using defaults");
    }
    clampConfig(c);
    lock(); g_cfg = c; unlock();
}

static void buildJson(const PetConfig& c, String& out) {
    DynamicJsonDocument doc(2048);
    doc["enabled"]     = c.enabled;
    doc["headSensitivity"] = c.sensitivity;
    doc["minLevel"]    = c.minLevel;
    doc["speakOnPet"]  = c.speakOnPet;
    doc["detected"]    = head_sensor_is_detected();
    JsonArray pa = doc.createNestedArray("prompts");
    for (auto& s : c.prompts) pa.add(s);
    serializeJson(doc, out);
}

String pet_reaction_get_json() {
    String out;
    lock(); buildJson(g_cfg, out); unlock();
    return out;
}

bool pet_reaction_set_json(const String& json) {
    DynamicJsonDocument doc(2048);
    if (deserializeJson(doc, json)) return false;
    PetConfig c;
    lock(); c = g_cfg; unlock();
    if (doc.containsKey("enabled"))     c.enabled     = doc["enabled"];
    if (doc.containsKey("headSensitivity")) c.sensitivity = doc["headSensitivity"];
    if (doc.containsKey("minLevel"))    c.minLevel    = doc["minLevel"];
    if (doc.containsKey("speakOnPet"))  c.speakOnPet  = doc["speakOnPet"];
    JsonArray pa = doc["prompts"].as<JsonArray>();
    if (!pa.isNull()) {
        c.prompts.clear();
        for (JsonVariant v : pa) { String s = v.as<String>(); s.trim(); if (s.length()) c.prompts.push_back(s); }
    }
    clampConfig(c);
    String out;
    buildJson(c, out);
    File f = SPIFFS.open(PET_SPIFFS_PATH, "w");
    if (!f) { Serial.println("[pet] SPIFFS open(w) failed"); return false; }
    f.print(out);
    f.close();
    lock(); g_cfg = c; unlock();
    head_sensor_set_sensitivity(c.sensitivity);   // apply to the sensor right away
    Serial.println("[pet] saved config to SPIFFS");
    return true;
}

// Cooldown for the head-sensor pet reaction.
static uint32_t g_lastPetMs = 0;
static uint32_t g_lastSpeakMs = 0;
// The face is drawn on the loop task, and MP3 playback from SD pauses drawing
// (shared SPI bus). Playing the sound right away showed the new expression
// only after the sound ended, so the sound is delayed until the eyes have
// had a few frames.
static const uint32_t PET_SFX_DELAY_MS = 350;
static uint32_t g_petSfxAt = 0;

// Run the happy "pet me" reaction now. Respects enabled + a 3s cooldown.
// Called only from head_sensor_tick() (HEAD sensor).
extern volatile bool g_inAiMod;   // defined in RealtimeAiMod.cpp

// Speech (if any) MUST be issued from the main loop context (both callers are).
bool pet_reaction_fire() {
    if (!g_inAiMod) return false;   // 쓰담 반응은 AI 대화 모드에서만 (포토프레임 등에선 끼어들지 않게)
    bool enabled, speakOnPet; String prompt;
    lock();
    enabled = g_cfg.enabled;
    speakOnPet = g_cfg.speakOnPet;
    if (speakOnPet && !g_cfg.prompts.empty()) prompt = g_cfg.prompts[random(g_cfg.prompts.size())];
    unlock();
    if (!enabled) return false;

    uint32_t now = millis();
    if (now - g_lastPetMs < 3000) return false;   // cooldown
    if (is_speaking()) return false;
    g_lastPetMs = now;

    Serial.println("[pet] reaction fired");
    reaction_expression(Expression::Happy);
    roboeyes_view_decorate(ROBOEYES_DECO_BLUSH, 2200);   // 볼 홍조(빗금)
    g_petSfxAt = now + PET_SFX_DELAY_MS;   // "pet" sound after the face has changed (see pet_reaction_tick)
    idle_motion_hold(2500);

    if (speakOnPet && !isOffline && prompt.length() && (now - g_lastSpeakMs > 15000)) {
#if defined(REALTIME_API)
        if (robot && robot->llm) {
            ((RealtimeLLMBase*)(robot->llm))->pushUserText(prompt);
            g_lastSpeakMs = now;
        }
#endif
    }
    return true;
}

void pet_reaction_init() {
    if (g_mux == NULL) g_mux = xSemaphoreCreateMutex();
    load_from_spiffs();
}

void pet_reaction_tick() {
    if (g_petSfxAt != 0 && (int32_t)(millis() - g_petSfxAt) >= 0) {
        g_petSfxAt = 0;
        sfx_play_event("pet");   // optional SD sound bound to the "pet" event; skipped if missing/busy
    }
}

int pet_reaction_sensitivity() {
    int v; lock(); v = g_cfg.sensitivity; unlock(); return v;
}

int pet_reaction_min_level() {
    int v; lock(); v = g_cfg.minLevel; unlock(); return v;
}
