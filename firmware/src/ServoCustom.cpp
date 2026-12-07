#include "ServoCustom.h"
#include "ServoTrim.h"   // g_servoTrimX/Y — 홈 보정 오프셋(모든 이동에 더함)
#include "logic/Easing.h"
#include "logic/ServoSafety.h"

static int scs_raw(int degree) { return logic::scs_raw_from_deg(degree); }

// SCS moves up to 500 ms are a single WritePos in the library (the servo's
// own linear profile: abrupt start/stop). Split them into 25 ms slices on a
// smoothstep curve so the head starts and stops softly. Longer moves are
// already eased by the library.
static const uint32_t EASE_SLICE_MS = 25;
static const uint32_t EASE_MIN_MS   = 120;

void ServoCustom::beginMove(){
  xSemaphoreTake(_mux, portMAX_DELAY);
  _inFlight++;
  if (_torqueOff) {
    setTorque(true);
    _torqueOff = false;
  }
  xSemaphoreGive(_mux);
}

void ServoCustom::endMove(){
  xSemaphoreTake(_mux, portMAX_DELAY);
  if (_inFlight > 0) _inFlight--;
  _lastMoveEnd = millis();
  xSemaphoreGive(_mux);
}

void ServoCustom::releaseTorqueIfIdle(uint32_t idleMs, bool allowed){
  if (!supportsTorque() || _mux == nullptr) return;
  xSemaphoreTake(_mux, portMAX_DELAY);
  if (!allowed) {
    // Setting turned off while released: hold the current pose again.
    if (_torqueOff) { setTorque(true); _torqueOff = false; }
  } else if (!_torqueOff && _inFlight == 0 && millis() - _lastMoveEnd >= idleMs) {
    setTorque(false);
    _torqueOff = true;
  }
  xSemaphoreGive(_mux);
}

// After a move: if the head did not get where it was sent (a hand or object
// is holding it), stop pushing by making where it is the new target. Only
// when no other move is running, inside the mutex, so the SCS bus is not
// used by two tasks at once.
void ServoCustom::checkBlocked(int absX, int absY){
  if (!supportsTorque() || _sc.pSerial == nullptr) return;
  static constexpr int TOL = 25;   // raw steps (~7 deg)
  xSemaphoreTake(_mux, portMAX_DELAY);
  if (_inFlight == 1 && !_torqueOff) {
    const int ids[2]  = { AXIS_X + 1, AXIS_Y + 1 };
    const int tgt[2]  = { scs_raw(absX + _init_param.servo[AXIS_X].offset),
                          scs_raw(absY + _init_param.servo[AXIS_Y].offset) };
    for (int a = 0; a < 2; a++) {
      int pos = _sc.ReadPos(ids[a]);
      if (pos < 0 || abs(pos - tgt[a]) <= TOL) continue;
      delay(150);                                  // maybe just slow; look again
      pos = _sc.ReadPos(ids[a]);
      if (pos < 0 || abs(pos - tgt[a]) <= TOL) continue;
      _sc.WritePos(ids[a], pos, 100);              // hold where it is: no more pushing
      int deg = (int)((1023 - pos) * 300L / 1023) - _init_param.servo[a].offset;
      if (a == 0) _last_degree_x = deg; else _last_degree_y = deg;
      _blocked++;
      Serial.printf("[servo] axis %c blocked (target %d, at %d raw) - stopped pushing\n", a == 0 ? 'X' : 'Y', tgt[a], pos);
    }
  }
  xSemaphoreGive(_mux);
}

void ServoCustom::moveAbs(int absX, int absY, uint32_t ms){
  if (supportsTorque()) absY = logic::clamp_pitch_abs(absY);
  beginMove();
  if (supportsTorque() && ms >= EASE_MIN_MS && ms <= 500 &&
      (absX != _last_degree_x || absY != _last_degree_y)) {
    const int fromX = _last_degree_x, fromY = _last_degree_y;
    const int n = logic::ease_step_count(ms, EASE_SLICE_MS);
    for (int i = 1; i <= n; i++) {
      moveXY(logic::ease_position(fromX, absX, i, n), logic::ease_position(fromY, absY, i, n), EASE_SLICE_MS);
    }
  } else {
    moveXY(absX, absY, ms);
  }
  // Short moves (joystick 60 ms, nods, Angry's 150 ms shake) are still settling when
  // moveXY returns; checking them would only find false "blocked" heads.
  if (ms >= 200) checkBlocked(absX, absY);
  endMove();
}

void ServoCustom::moveToOrigin(){
  moveAbs(_init_param.servo[AXIS_X].start_degree + g_servoTrimX,
          _init_param.servo[AXIS_Y].start_degree + g_servoTrimY, 1000);
}

void ServoCustom::moveTo(int degX, int degY){
  moveTo(degX, degY, 1000);
}

void ServoCustom::moveTo(int degX, int degY, uint32_t millis_for_move){
  moveAbs(_init_param.servo[AXIS_X].start_degree + g_servoTrimX + degX,
          _init_param.servo[AXIS_Y].start_degree + g_servoTrimY + degY, millis_for_move);
}
