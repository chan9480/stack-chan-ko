#ifndef _STATUS_LED_H
#define _STATUS_LED_H

// Body LED ring (12 x WS2812C on the M5Stack StackChan body, driven through the
// PY32 IO expander at 0x6F on the internal I2C bus) used as a conversation
// state light: thinking = purple, listening = blue, speaking = green, else off.
// Dim on purpose. Web switch: "혼자 움직임" → ledStatus (/idlemotion.json).
//
// Polled from loop() so its I2C writes stay serialized with the other
// internal-I2C users; writes only when the colour changes.

void status_led_init();   // after the robot/servos are set up
void status_led_tick();

#endif  // _STATUS_LED_H
