#ifndef _BODY_SHAKE_H
#define _BODY_SHAKE_H

#include <Arduino.h>

// Body shake reaction: the CoreS3 IMU (accelerometer) detects the robot being
// picked up or shaken and Stack-chan reacts with a surprised face (and
// optionally a short line). Separate from petting, which uses only the head
// sensor (PetReaction / HeadSensor).
//
// Detection scores runs of accelerometer jerk; the robot's own head moves,
// gestures and speech are ignored. Off by default.
//
// The shake reaction itself does not speak (face + gesture + sound only).
//
// The same IMU samples also detect being knocked over or turned upside down
// (> 70 deg from the learned upright direction for 2 s) and being set back
// upright (< 30 deg for 2 s), with a face + optional line each ("fallSpeak").
// On by default ("fallEnabled"); runs even while speaking.
// Polled from loop() so IMU I2C reads stay serialized with M5.update().
// Config: /bodyshake.json, web /shake_get, /shake_set, /shake_debug.

void   body_shake_init();
void   body_shake_tick();
String body_shake_get_json();
bool   body_shake_set_json(const String& json);
String body_shake_debug_json();   // detector stats since the last call (tuning)

#endif  // _BODY_SHAKE_H
