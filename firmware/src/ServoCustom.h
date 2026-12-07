#ifndef _SERVO_CUSTOM_H
#define _SERVO_CUSTOM_H

#include <Stackchan_servo.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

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

private:
    void beginMove();
    void endMove();
    bool supportsTorque() const { return _servo_type == ServoType::SCS || _servo_type == ServoType::M5_SCS; }

    SemaphoreHandle_t _mux = nullptr;
    volatile int      _inFlight = 0;
    volatile uint32_t _lastMoveEnd = 0;
    volatile bool     _torqueOff = false;
};

#endif  //_SERVO_CUSTOM_H
