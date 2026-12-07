#ifndef _PET_REACTION_H
#define _PET_REACTION_H

#include <Arduino.h>

// "쓰다듬으면 반응" — petting is detected ONLY by the StackChan head sensor
// (HeadSensor.cpp). Reaction: Happy expression + wiggle gesture + "pet" sound,
// and optionally a short delighted remark.
//
// Every setting here applies to the head sensor: enabled, sensitivity (1..10,
// mapped to the sensor level), speak-on-pet and the remark lines. Tunable from
// the web UI (/pet_get, /pet_set), persisted to SPIFFS (/petreaction.json).
// Lifting / shaking the body is a separate reaction (BodyShake.h).

void   pet_reaction_init();
bool   pet_reaction_fire();          // run the happy reaction now (head sensor only);
                                     // respects enabled + cooldown. Returns true if it fired.
void   pet_reaction_tick();          // poll from loop(): plays the delayed "pet" sound
int    pet_reaction_sensitivity();   // 1..10, for the head sensor level
int    pet_reaction_min_level();     // 1..3, minimum zone level that counts as contact
String pet_reaction_get_json();
bool   pet_reaction_set_json(const String& json);

#endif  // _PET_REACTION_H
