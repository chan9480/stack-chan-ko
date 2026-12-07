#ifndef _PROXIMITY_H
#define _PROXIMITY_H

#include <Arduino.h>

// Sensor access only for the M5Stack CoreS3 built-in LTR-553ALS proximity
// sensor (internal I2C, address 0x23). There is intentionally NO reaction and
// NO web UI: the former "가까이 가면 반응" feature (eyes grow / surprise /
// greet on approach) was removed on 2026-12-07 at the user's request. Code
// that needs proximity in the future can call proximity_read_raw().
//
// Internal-I2C access must stay on the loop task (serialized with
// M5.update(), the IMU and the head sensor), and must not run while the
// camera owns the bus (camera_is_busy()).

void proximity_init();             // probe + configure the sensor (PS active mode)
bool proximity_is_detected();
int  proximity_read_raw();         // 0..2047, larger = closer; -1 if absent/busy

#endif  // _PROXIMITY_H
