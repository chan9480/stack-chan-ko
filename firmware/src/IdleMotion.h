#ifndef _IDLE_MOTION_H
#define _IDLE_MOTION_H

#include <Arduino.h>

// Idle "alive & cute" behaviour engine.
//
// When the robot is idle (not speaking, no gesture in progress, no recent
// conversation audio), this periodically picks a random expression + matching
// head gesture + on-screen gaze wander + blinks, so Stack-chan looks lively to
// watch even when nobody is interacting. After a conversation, this also breaks
// the "last expression stays frozen" behaviour by drifting back to life.
//
// Everything is tunable from the web UI (/idle_get, /idle_set) and persisted to
// SPIFFS (/idlemotion.json). Reads config live on each action, so edits apply
// immediately (no reboot needed).

void   idle_motion_init();              // load config + start task (call after avatar/robot ready)
String idle_motion_get_json();          // current config as JSON (served by /idle_get)
bool   idle_motion_set_json(const String& json);  // apply + persist (served by /idle_set)

// Lets conversation / reaction code temporarily yield idle motion (e.g. while
// speaking or reacting). millis() timestamp until which idle motion stays quiet.
void   idle_motion_hold(uint32_t ms);
bool   idle_motion_face_enabled();   // web "표정": idle changes on the screen only
bool   idle_motion_motion_enabled(); // web "행동": idle head/servo motion
bool   idle_motion_gaze_wander();   // 표정 + "시선 두리번거림" (eyes wander on screen)
bool   idle_motion_held();          // a reaction/touch asked to keep the current gaze
bool   idle_motion_breath();        // 표정 + "눈 숨쉬기" (on-screen only)
bool   idle_motion_torque_release();// release servo torque while the head is still
bool   idle_motion_led_status();    // body LED ring shows conversation state
bool   idle_motion_speak_motion();  // "말할 때 고개 같이 움직이기"
bool   idle_motion_gesture_enabled();  // "표정에 맞춰 고개 제스처" (페르소나)
uint32_t idle_motion_head_gap_ms();  // next "아무 일 없을 때 움직이기" interval (행동 활발함/간격)
bool   idle_motion_blink(int* minSec, int* maxSec);  // face autoblink on ("눈 깜빡임" only) + interval range

#endif  // _IDLE_MOTION_H
