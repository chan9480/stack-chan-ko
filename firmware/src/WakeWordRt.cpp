#include "WakeWordRt.h"

#if defined(REALTIME_API) && defined(ENABLE_WAKEWORD)

#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <M5Unified.h>
#include "driver/WakeWord.h"
#include "llm/RealtimeLLMBase.h"
#include "llm/ChatGPT/FunctionCall.h"   // register_wakeword_required / wakeword_enable_required
#include "share/Mutex.h"
#include "Robot.h"
#include "NightMode.h"
#include "IdleTalk.h"
#include "CameraVision.h"

#define WAKEWORD_RT_SPIFFS_PATH "/wakeword_rt.json"

extern volatile bool g_inAiMod;   // RealtimeAiMod.cpp
extern bool isOffline;
extern void sw_tone();

static const uint32_t REGISTER_TIMEOUT_MS = 10000;

static bool     g_built = false;        // module active (realtime build with wake word)
static bool     g_ready = false;        // SimpleVox engine allocated
static bool     g_enabled = false;
static bool     g_registerPending = false;
static uint32_t g_registerStartMs = 0;
static uint32_t g_lastMatchMs = 0;
static uint32_t g_matchCount = 0;

static RealtimeLLMBase* rt() {
  return (robot && robot->llm) ? (RealtimeLLMBase*)robot->llm : nullptr;
}

static void save_config() {
  File f = SPIFFS.open(WAKEWORD_RT_SPIFFS_PATH, "w");
  if (!f) return;
  f.printf("{\"enabled\":%s}", g_enabled ? "true" : "false");
  f.close();
}

static void load_config() {
  if (!SPIFFS.exists(WAKEWORD_RT_SPIFFS_PATH)) return;
  File f = SPIFFS.open(WAKEWORD_RT_SPIFFS_PATH, "r");
  if (!f) return;
  DynamicJsonDocument doc(256);
  if (!deserializeJson(doc, f)) g_enabled = doc["enabled"] | false;
  f.close();
}

// The SimpleVox engine takes tens of KB of internal RAM, which TLS reconnects
// also need (a reconnect during MP3 playback failed with "SSL - Memory
// allocation failed" when it was always allocated). Allocate it only once the
// wake word is actually used.
static bool ensure_engine() {
  if (g_ready) return true;
  size_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  wakeword_init();   // allocates SimpleVox buffers and loads /spiffs/wakewordN.bin
  g_ready = true;
  Serial.printf("[wake] engine ready (templates=%d, internal heap %u -> %u)\n", wakeword_count(),
                (unsigned)before, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  return true;
}

static int stored_template_count() {
  int n = 0;
  for (int i = 0; i < REGISTER_MAX; i++) {
    if (SPIFFS.exists(String(filename_base) + String(i) + ".bin")) n++;
  }
  return n;
}

void wakeword_rt_init() {
  g_built = true;
  load_config();
  if (g_enabled && stored_template_count() > 0) ensure_engine();
  Serial.printf("[wake] init (enabled=%d, engine=%d)\n", g_enabled ? 1 : 0, g_ready ? 1 : 0);
}

bool wakeword_rt_is_registering() { return g_registerPending; }

void wakeword_rt_request_register() {
  if (!g_built) return;
  ensure_engine();
  g_registerPending = true;
  g_registerStartMs = 0;   // armed when the robot is quiet
  Serial.println("[wake] register requested");
}

void wakeword_rt_clear() {
  if (!g_built) return;
  for (int i = 0; i < REGISTER_MAX; i++) {
    String path = String(filename_base) + String(i) + ".bin";
    if (SPIFFS.exists(path)) SPIFFS.remove(path);
    if (g_ready) delete_mfcc(i);
  }
  g_enabled = false;
  save_config();
  Serial.println("[wake] all templates cleared");
}

String wakeword_rt_get_json() {
  DynamicJsonDocument doc(256);
  doc["supported"] = g_built;
  doc["enabled"] = g_enabled;
  doc["count"] = g_ready ? wakeword_count() : stored_template_count();
  doc["max"] = REGISTER_MAX;
  doc["registering"] = g_registerPending;
  doc["matches"] = g_matchCount;
  String out; serializeJson(doc, out); return out;
}

bool wakeword_rt_set_json(const String& json) {
  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, json)) return false;
  if (doc.containsKey("enabled")) g_enabled = doc["enabled"];
  if (g_enabled && stored_template_count() > 0) ensure_engine();
  save_config();
  return true;
}

// Run one microphone frame through the driver while holding the audio mutex.
// Returns the driver result, or -2 when the microphone is busy.
static int with_mic(int (*fn)()) {
  if (mutexAudio == NULL) return -2;
  if (xSemaphoreTake(mutexAudio, 0) != pdTRUE) return -2;
  int r = fn();
  xSemaphoreGive(mutexAudio);
  return r;
}

void wakeword_rt_tick() {
  if (!g_built || !g_inAiMod) return;
  RealtimeLLMBase* llm = rt();
  if (llm == nullptr) return;

  // Voice tools (register_wakeword / wakeword_enable) only raise flags.
  if (register_wakeword_required) { register_wakeword_required = false; wakeword_rt_request_register(); }
  if (wakeword_enable_required)   { wakeword_enable_required = false; g_enabled = true; save_config(); }
  if (!g_ready) {
    // Enabled but engine not allocated yet: check SPIFFS occasionally, not every loop.
    static uint32_t lastCheckMs = 0;
    if (!g_enabled || millis() - lastCheckMs < 5000) return;
    lastCheckMs = millis();
    if (stored_template_count() == 0) return;
    ensure_engine();
  }

  if (llm->isSpeaking() || camera_is_busy()) return;

  if (g_registerPending) {
    // Take the microphone away from the realtime stream for the recording.
    if (llm->isRealtimeRecording()) llm->stopRealtimeRecord();
    if (g_registerStartMs == 0) {
      g_registerStartMs = millis();
      clear_buff();
      sw_tone();   // cue: say the wake word now
      Serial.println("[wake] say the wake word now");
    }
    if (millis() - g_registerStartMs > REGISTER_TIMEOUT_MS) {
      g_registerPending = false;
      Serial.println("[wake] register timed out");
      return;
    }
    int idx = with_mic(wakeword_regist);   // plays the captured word back on success
    if (idx >= 0) {
      g_registerPending = false;
      g_enabled = true;
      save_config();
      Serial.printf("[wake] registered template #%d\n", idx);
    }
    return;
  }

  if (!g_enabled || wakeword_count() == 0) return;
  if (llm->isRealtimeRecording() || isOffline || night_mode_is_sleeping()) return;
  if (!llm->isSessionReady()) return;
  if (millis() - g_lastMatchMs < 3000) return;   // let the previous turn settle

  int idx = with_mic(wakeword_compare);
  if (idx >= 0) {
    g_lastMatchMs = millis();
    g_matchCount++;
    Serial.printf("[wake] matched #%d -> start listening\n", idx);
    sw_tone();
    idle_talk_note_activity();
    llm->startRealtimeRecord();
  }
}

#else  // wake word not built in

void   wakeword_rt_init() {}
void   wakeword_rt_tick() {}
String wakeword_rt_get_json() { return "{\"supported\":false}"; }
bool   wakeword_rt_set_json(const String&) { return false; }
void   wakeword_rt_request_register() {}
void   wakeword_rt_clear() {}
bool   wakeword_rt_is_registering() { return false; }

#endif
