#ifndef _BRIGHTNESS_H
#define _BRIGHTNESS_H

// Screen brightness, persisted in SPIFFS (/display.json, default 180 of 0..255).
// Set from the web (/brightness_set) or by voice (set_brightness tool).
// The backlight goes over the internal I2C (AXP2101), so changes requested from
// other tasks (WebSocket tool calls, web handlers) are applied and saved on the
// loop task in brightness_tick().

void brightness_init();               // load + apply (setup, loop task)
void brightness_tick();               // apply/save a pending change (loop)
int  brightness_get();                // 0..255 (last requested)
void brightness_request(int raw);     // any task; clamped to logic::BRIGHTNESS_MIN..255

#endif  // _BRIGHTNESS_H
