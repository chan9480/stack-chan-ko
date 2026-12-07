#include "StatusLed.h"
#include <Arduino.h>
#include <M5Unified.h>
#include "Robot.h"
#include "IdleMotion.h"
#include "CameraVision.h"
#if defined(REALTIME_API)
#include "llm/RealtimeLLMBase.h"
#endif

#define LED_COUNT 12
#define LED_PIN   13      // PY32 IO13 = RGB data (same as the original firmware)

static bool     g_ready = false;
static uint32_t g_shown = 0xFFFFFFFF;   // last colour written (0xRRGGBB)

#if defined(USE_SERVO)
static m5::PY32IOExpander_Class* expander() {
  return (robot && robot->servo) ? robot->servo->ioExpander() : nullptr;
}
#else
static m5::PY32IOExpander_Class* expander() { return nullptr; }
#endif

static void show(uint32_t rgb) {
  auto* io = expander();
  if (!io) return;
  for (int i = 0; i < LED_COUNT; i++)
    io->setLedColor((uint8_t)i, (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb);
  io->refreshLeds();
  g_shown = rgb;
}

void status_led_init() {
  auto* io = expander();
  if (!io) { Serial.println("[led] no IO expander (servo_type is not M5_SCS) - LED ring off"); return; }
  io->setDirection(LED_PIN, true);    // output
  io->setPullMode(LED_PIN, true);
  io->setDriveMode(LED_PIN, false);   // push-pull
  io->setLedCount(LED_COUNT);
  delay(50);
  show(0);
  g_ready = true;
  Serial.println("[led] LED ring ready");
}

void status_led_tick() {
  if (!g_ready || camera_is_busy()) return;
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 100) return;
  last = now;

  uint32_t want = 0;   // off
#if defined(REALTIME_API)
  if (idle_motion_led_status() && robot && robot->llm) {
    RealtimeLLMBase* rt = (RealtimeLLMBase*)robot->llm;
    if (rt->thinking)                     want = 0x180020;   // purple
    else if (rt->isRealtimeRecording())   want = 0x000828;   // blue
    else if (rt->isSpeaking())            want = 0x001E08;   // green
  }
#endif
  if (want != g_shown) show(want);
}
