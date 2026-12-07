#ifndef _HEAD_SENSOR_H
#define _HEAD_SENSOR_H

#include <Arduino.h>

// HEAD sensor of the M5Stack StackChan body (not the LCD touch panel; see
// ScreenTouch.h): three capacitive zones
// (left / middle / right) read through a Si12T controller at 0x68 on the
// CoreS3 internal I2C bus. A stroke across the head (or a steady hand)
// triggers the shared pet reaction. Register usage follows M5Stack's ESPHome
// si12t component; the gesture follows the original StackChan firmware
// (contact position moves more than 40 of -100..100 after 100 ms = stroke).
//
// Contact counts only when a zone reaches the pet setting's minLevel (1..3).
// The sensor is re-baselined after boot homing and after speech ends (once the
// pad has been untouched for 3 s, at most every 30 s), and forcibly after 15 s
// of continuous contact; the pad is ignored for 1.5 s after each re-baseline.
//
// Polled from loop() so internal-I2C access stays serialized with M5.update(),
// the IMU and the proximity sensor.

void   head_sensor_init();
void   head_sensor_tick();
bool   head_sensor_is_detected();
// True once per head double tap (two quick taps, <= 350 ms each, within
// 600 ms). loop() hands it to the current mod (AI mode: start/stop listening).
bool   head_sensor_take_double_tap();
// 1..10 (higher = more sensitive) -> Si12T middle-sensitivity level 7..0.
// 6 maps to level 3, the original StackChan setting. Applied immediately.
void   head_sensor_set_sensitivity(int sensitivity);
String head_sensor_debug_json();   // peaks since the last call (tuning)
String head_sensor_get_json();   // {"detected":..,"left":0-3,"middle":0-3,"right":0-3,"strokes":n}

#endif  // _HEAD_SENSOR_H
