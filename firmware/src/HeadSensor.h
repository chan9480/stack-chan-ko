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
// Polled from loop() so internal-I2C access stays serialized with M5.update(),
// the IMU and the proximity sensor.

void   head_sensor_init();
void   head_sensor_tick();
bool   head_sensor_is_detected();
// 1..10 (higher = more sensitive) -> Si12T middle-sensitivity level 7..0.
// 6 maps to level 3, the original StackChan setting. Applied immediately.
void   head_sensor_set_sensitivity(int sensitivity);
String head_sensor_debug_json();   // peaks since the last call (tuning)
String head_sensor_get_json();   // {"detected":..,"left":0-3,"middle":0-3,"right":0-3,"strokes":n}

#endif  // _HEAD_SENSOR_H
