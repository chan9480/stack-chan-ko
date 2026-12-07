#include "ServoCustom.h"
#include "ServoTrim.h"   // g_servoTrimX/Y — 홈 보정 오프셋(모든 이동에 더함)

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

void ServoCustom::moveToOrigin(){
  beginMove();
  moveXY(_init_param.servo[AXIS_X].start_degree + g_servoTrimX,
         _init_param.servo[AXIS_Y].start_degree + g_servoTrimY, 1000);
  endMove();
}

void ServoCustom::moveTo(int degX, int degY){
  beginMove();
  moveXY(_init_param.servo[AXIS_X].start_degree + g_servoTrimX + degX,
         _init_param.servo[AXIS_Y].start_degree + g_servoTrimY + degY, 1000);
  endMove();
}

void ServoCustom::moveTo(int degX, int degY, uint32_t millis_for_move){
  beginMove();
  moveXY(_init_param.servo[AXIS_X].start_degree + g_servoTrimX + degX,
         _init_param.servo[AXIS_Y].start_degree + g_servoTrimY + degY, millis_for_move);
  endMove();
}
