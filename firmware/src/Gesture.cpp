#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "Gesture.h"
#include "Robot.h"
#include "IdleMotion.h"   // idle_motion_face_enabled — resting face when idle 표정 is off

using namespace m5avatar;

extern volatile uint32_t g_servoManualUntil;   // main.cpp — 웹 조이스틱 수동 머리 제어 중

volatile uint32_t gesture_suppress_until = 0;
static QueueHandle_t gestureQueue = NULL;

struct GestureStep {
  int degX;
  int degY;
  uint32_t ms;
};

static void play_sequence(const GestureStep* steps, int n, uint32_t tail_pad_ms) {
  if(robot == nullptr || robot->servo == nullptr){
    Serial.println("[gesture] ABORT: robot/servo null");
    return;
  }
  if(millis() < g_servoManualUntil){   // 웹 조이스틱 수동 제어 중엔 제스처로 머리 안 움직임
    Serial.println("[gesture] skip (manual head control)");
    return;
  }

  uint32_t total = 0;
  for(int i = 0; i < n; i++) total += steps[i].ms;
  uint32_t suppress = total + tail_pad_ms + GESTURE_SETTLE_MS;
  gesture_suppress_until = millis() + suppress;
  Serial.printf("[gesture] sequence n=%d total=%ums suppress=%ums\n", n, total, suppress);

  for(int i = 0; i < n; i++){
    Serial.printf("[gesture]   step %d: x=%d y=%d ms=%u\n", i, steps[i].degX, steps[i].degY, steps[i].ms);
    robot->servo->moveTo(steps[i].degX, steps[i].degY, steps[i].ms);
    delay(steps[i].ms);
  }
}

static void gesture_task(void* arg) {
  Expression e;
  for(;;){
    if(xQueueReceive(gestureQueue, &e, portMAX_DELAY) != pdTRUE) continue;

    Serial.printf("[gesture] dequeued expression=%d\n", (int)e);
    switch(e){
      case Expression::Happy: {
        // 긍정/기쁨 = 상하로 빠르게 끄덕끄덕. 좌우 흔들기에서 변경.
        // 범위 살짝 축소(-22→-15) + 속도 향상(160/140→100/85ms).
        const GestureStep s[] = {{0, -15, 100}, {0, 0, 85}, {0, -15, 100}, {0, 0, 85}};
        play_sequence(s, 4, 0);
        break;
      }
      case Expression::Sad: {
        const GestureStep s[] = {{0, -40, 600}};
        play_sequence(s, 1, 1000);
        break;
      }
      case Expression::Angry: {
        const GestureStep s[] = {{30, 0, 150}, {-30, 0, 150}, {0, 0, 200}};
        play_sequence(s, 3, 0);
        break;
      }
      case Expression::Doubt: {
        const GestureStep s[] = {{15, 0, 400}};
        play_sequence(s, 1, 1000);
        break;
      }
      case Expression::Sleepy: {
        const GestureStep s[] = {{0, -30, 1500}};
        play_sequence(s, 1, 1000);
        break;
      }
      case Expression::Neutral:
      default: {
        const GestureStep s[] = {{0, 0, 800}};
        play_sequence(s, 1, 0);
        break;
      }
    }
  }
}

void gesture_init() {
  if(gestureQueue != NULL) return;
  gestureQueue = xQueueCreate(1, sizeof(Expression));
  xTaskCreatePinnedToCore(gesture_task, "gesture", 4096, NULL, 1, NULL, APP_CPU_NUM);
  Serial.println("[gesture] task started");
}

void gesture_play(Expression e) {
  if(gestureQueue == NULL){
    Serial.println("[gesture] play called but queue is NULL");
    return;
  }
  Serial.printf("[gesture] play enqueue expression=%d\n", (int)e);
  xQueueOverwrite(gestureQueue, &e);
}


// ---- Reaction expression with automatic return to Neutral -----------------
#include "Robot.h"
extern m5avatar::Avatar avatar;

static volatile bool     s_reactActive = false;
static volatile int      s_reactExpr = 0;
static volatile uint32_t s_reactUntil = 0;
static volatile int      s_prevExpr = 0;   // expression before the reaction started
static volatile int      s_gestureFor = -1; // reaction asked for its gesture (even if the face didn't change)

void reaction_expression(m5avatar::Expression e, uint32_t holdMs) {
  // Remember what the face was showing before this reaction, so it can go
  // back to it (like the original StackChan's pet reaction). A reaction that
  // interrupts another one keeps the original "before" face.
  if (!s_reactActive) s_prevExpr = (int)avatar.getExpression();
  avatar.setExpression(e);
  s_gestureFor = (int)e;   // a reaction always gets its gesture (gesture_follow_expression_tick)
  if (e == m5avatar::Expression::Neutral) { s_reactActive = false; return; }
  s_reactExpr = (int)e;
  s_reactUntil = millis() + holdMs;
  s_reactActive = true;
}

void reaction_expression_tick() {
  if (!s_reactActive) return;
  uint32_t now = millis();
  // Keep the expression while speaking, then hold it 2 s more.
  if (robot && robot->llm && robot->llm->isSpeaking()) {
    if ((int32_t)(s_reactUntil - (now + 2000)) < 0) s_reactUntil = now + 2000;
    return;
  }
  if ((int32_t)(now - s_reactUntil) < 0) return;
  s_reactActive = false;
  // Only undo our own expression; something else (idle motion, night mode)
  // may have changed it since. Go back to the face shown before the reaction,
  // except: with idle 표정 off the resting face is Neutral (5e00d64), and a
  // leftover Sleepy face becomes Neutral.
  if ((int)avatar.getExpression() != s_reactExpr) return;
  int back = s_prevExpr;
  if (!idle_motion_face_enabled()) back = (int)m5avatar::Expression::Neutral;
  if (back == (int)m5avatar::Expression::Sleepy) back = (int)m5avatar::Expression::Neutral;   // a leftover sleepy face looks odd
  avatar.setExpression((m5avatar::Expression)back);
}

// "표정에 맞춰 고개 제스처" (web 페르소나 → idlemotion gestureEnabled): the head
// plays the matching gesture whenever the face changes, whatever changed it
// (idle 표정, reactions, the model's set_avatar_expression), and once for every
// reaction even if the face was already showing it. Neutral has no gesture.
// One place instead of gesture_play() calls scattered over the reactions.
void gesture_follow_expression_tick() {
  static int last = -1;
  int now = (int)avatar.getExpression();
  int forced = s_gestureFor;
  s_gestureFor = -1;
  bool changed = (now != last);
  last = now;
  if (!changed && forced < 0) return;
  if (!idle_motion_gesture_enabled()) return;
  int e = forced >= 0 ? forced : now;
  if (e == (int)m5avatar::Expression::Neutral) return;
  gesture_play((m5avatar::Expression)e);
}
