#ifndef _SCREEN_TOUCH_H
#define _SCREEN_TOUCH_H

#include <Arduino.h>

// SCREEN touch (LCD touch panel) interactions — not the head sensor
// (see HeadSensor.h):
//   * look-toward-touch — each tap turns the head toward the touched side,
//     relative to its current angle (screen centre = reference; top-right =
//     right and up), and the eyes look the same way for SCREEN_TOUCH_LOOK_MS,
//   (Petting is detected only by the head sensor, never by the screen.)
//
// Polled from loop(); reads M5.Touch state that M5.update() refreshed. Does NOT
// consume touches — the existing mod tap/flick handling in loop() still runs.
// Config (/touch.json) is only ever read/written from the loop task (web set
// handlers run there too), so no locking is needed.

#define SCREEN_TOUCH_LOOK_MS 3000

void   screen_touch_init();
// Servo task: take the latest tap (screen position + size), if any.
bool   screen_touch_take_look(int& x, int& y, int& w, int& h);
void   screen_touch_tick();
String screen_touch_get_json();
bool   screen_touch_set_json(const String& json);
// True when the touch released in this loop iteration was a drag (stroke or
// rubbing), not a tap. loop() uses it so stroking the face does not also
// toggle listening.
bool   screen_touch_release_was_drag();

#endif  // _SCREEN_TOUCH_H
