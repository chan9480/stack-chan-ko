#ifndef _GESTURE_H
#define _GESTURE_H

#include <Avatar.h>

extern volatile uint32_t gesture_suppress_until;

// After a head move ends, how long the servo/IMU need to settle before idle
// motion, gaze-follow and body-shake detection resume. A gesture that should
// hold its end pose longer (e.g. Sad's bowed head) adds its own tail pad.
#define GESTURE_SETTLE_MS 500

void gesture_init();
void gesture_play(m5avatar::Expression e);

// Show a reaction expression (pet, shake, battery, the model's
// set_avatar_expression) and, once it has been shown for holdMs and Stack-chan
// is no longer speaking (+2 s), return to the face shown before the reaction
// (Neutral when idle motion is off, or instead of Sleepy outside night mode).
// Without this the face kept the last reaction forever whenever idle motion
// was off.
void reaction_expression(m5avatar::Expression e, uint32_t holdMs = 3000);
void reaction_expression_tick();   // poll from loop()

#endif  //_GESTURE_H
