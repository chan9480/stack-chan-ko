#ifndef _SERVO_CUSTOM_H
#define _SERVO_CUSTOM_H

#include <Stackchan_servo.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "logic/ServoSafety.h"

class ServoCustom : public StackchanSERVO {
public:
    ServoCustom() { _mux = xSemaphoreCreateMutex(); }
    void moveToOrigin();
    void moveTo(int degX, int degY);
    void moveTo(int degX, int degY, uint32_t millis_for_move);

    // Auto torque release (Feetech SCS / M5_SCS only; no-op for PWM etc.).
    // Like the original StackChan firmware, turn torque off once the head has
    // been still for a moment: no holding hum into the mic, and the head can
    // be turned by hand. The next move turns torque back on first.
    // Moves run on several tasks (gaze, gesture, motion playback), so the
    // release decision and every move start share a mutex + in-flight count.
    void releaseTorqueIfIdle(uint32_t idleMs, bool allowed);
    bool torqueReleased() const { return _torqueOff; }
    bool moveInFlight() const { return _inFlight > 0; }
    int  servoType() const { return (int)_servo_type; }   // ServoType: 0 PWM, 1 SCS, 2 DYN_XL330, 3 RT_DYN_XL330, 4 M5_SCS
    uint32_t blockedCount() const { return _blocked; }    // times a move ended blocked (head held / obstructed)

    // PY32 IO expander of the M5Stack StackChan body (servo power, LED ring).
    // nullptr unless servo_type is M5_SCS.
    m5::PY32IOExpander_Class* ioExpander() { return _servo_type == ServoType::M5_SCS ? _ioexpander : nullptr; }

    // Pitch is clamped to logic::PITCH_SAFE_MIN_DEG..MAX_DEG (see
    // logic/ServoSafety.h). M5Stack warns that driving the 90-degree tilt
    // servo to its ends can stall and damage it.

private:
    void beginMove();
    void endMove();
    void moveAbs(int absX, int absY, uint32_t ms);
    void checkBlocked(int absX, int absY);
    bool supportsTorque() const { return _servo_type == ServoType::SCS || _servo_type == ServoType::M5_SCS; }

    SemaphoreHandle_t _mux = nullptr;
    volatile int      _inFlight = 0;
    volatile uint32_t _lastMoveEnd = 0;
    volatile bool     _torqueOff = false;
    volatile uint32_t _blocked = 0;
};

#endif  //_SERVO_CUSTOM_H
