#include "Brightness.h"
#include <Arduino.h>
#include <M5Unified.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include "logic/DeviceLevels.h"
#include "CameraVision.h"

#define BRIGHTNESS_PATH "/display.json"

static volatile int  g_brightness = 180;
static volatile bool g_pending = false;

void brightness_init() {
  if (SPIFFS.exists(BRIGHTNESS_PATH)) {
    File f = SPIFFS.open(BRIGHTNESS_PATH, "r");
    if (f) {
      DynamicJsonDocument d(128);
      if (!deserializeJson(d, f)) g_brightness = logic::clamp_int(d["brightness"] | 180, logic::BRIGHTNESS_MIN, 255);
      f.close();
    }
  }
  M5.Display.setBrightness(g_brightness);
  Serial.printf("[display] brightness %d\n", g_brightness);
}

int brightness_get() { return g_brightness; }

void brightness_request(int raw) {
  g_brightness = logic::clamp_int(raw, logic::BRIGHTNESS_MIN, 255);
  g_pending = true;
}

void brightness_tick() {
  if (!g_pending || camera_is_busy()) return;
  g_pending = false;
  int b = g_brightness;
  M5.Display.setBrightness(b);
  File f = SPIFFS.open(BRIGHTNESS_PATH, "w");
  if (f) {
    DynamicJsonDocument d(128);
    d["brightness"] = b;
    serializeJson(d, f);
    f.close();
  }
  Serial.printf("[display] brightness -> %d (saved)\n", b);
}
