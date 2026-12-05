#ifndef _WAKEWORD_RT_H
#define _WAKEWORD_RT_H

#include <Arduino.h>

// Wake word for the realtime conversation mod: while Stack-chan is idle (not
// listening, not speaking), the microphone is matched against registered
// voice templates (SimpleVox MFCC + DTW). A match starts listening, so a
// conversation can begin without touching the screen.
//
// Templates are recorded from the user's own voice (web page button or the
// register_wakeword voice tool), so any word works, e.g. "스택짱".
// Polled from loop(); all microphone use is serialized with mutexAudio.

void   wakeword_rt_init();
void   wakeword_rt_tick();
String wakeword_rt_get_json();
bool   wakeword_rt_set_json(const String& json);
void   wakeword_rt_request_register();
void   wakeword_rt_clear();
bool   wakeword_rt_is_registering();

#endif  // _WAKEWORD_RT_H
