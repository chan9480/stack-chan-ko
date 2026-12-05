#ifndef _GESTURE_H
#define _GESTURE_H

#include <Avatar.h>

extern volatile uint32_t gesture_suppress_until;

void gesture_init();
void gesture_play(m5avatar::Expression e);

// Show a reaction expression (pet, shake, battery, the model's
// set_avatar_expression) and return to Neutral once it has been shown for
// holdMs and Stack-chan is no longer speaking (+2 s). Without this the face
// kept the last reaction forever whenever idle motion was off.
void reaction_expression(m5avatar::Expression e, uint32_t holdMs = 3000);
void reaction_expression_tick();   // poll from loop()

#endif  //_GESTURE_H
