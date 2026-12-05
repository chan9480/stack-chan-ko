#ifndef _SCREEN_TOUCH_H
#define _SCREEN_TOUCH_H

#include <Arduino.h>

// SCREEN touch (LCD touch panel) interactions — not the head sensor
// (see HeadSensor.h). Complements the IMU / head-sensor pet reaction:
//   * look-toward-touch — eyes glance toward wherever you touch the screen,
//   * stroke-to-pet — rubbing the screen (accumulated drag distance, not a quick
//     flick or tap) triggers the shared happy "pet" reaction.
//
// Polled from loop(); reads M5.Touch state that M5.update() refreshed. Does NOT
// consume touches — the existing mod tap/flick handling in loop() still runs.
// Config (/touch.json) is only ever read/written from the loop task (web set
// handlers run there too), so no locking is needed.

void   screen_touch_init();
void   screen_touch_tick();
String screen_touch_get_json();
bool   screen_touch_set_json(const String& json);
// True when the touch released in this loop iteration was a drag (stroke or
// rubbing), not a tap. loop() uses it so stroking the face does not also
// toggle listening.
bool   screen_touch_release_was_drag();

#endif  // _SCREEN_TOUCH_H
