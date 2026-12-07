#include <Arduino.h>
#include <M5Unified.h>
#include "Proximity.h"
#include "CameraVision.h"

// --- LTR-553ALS register map (proximity portion) ----------------------------
#define LTR553_ADDR        0x23
#define LTR553_PS_CONTR    0x81
#define LTR553_PS_LED      0x82
#define LTR553_PS_N_PULSES 0x83
#define LTR553_PS_MEAS     0x84
#define LTR553_PART_ID     0x86   // expect 0x92 (part 0x9, rev 0x2)
#define LTR553_PS_DATA_0   0x8D
#define LTR553_PS_DATA_1   0x8E   // low 3 bits = PS_DATA[10:8]
#define LTR553_I2C_FREQ    100000

static volatile bool g_detected = false;

static bool ltr553_begin() {
    // Probe part id on the internal I2C bus.
    uint8_t part = M5.In_I2C.readRegister8(LTR553_ADDR, LTR553_PART_ID, LTR553_I2C_FREQ);
    Serial.printf("[prox] LTR-553 part id = 0x%02X (expect 0x92)\n", part);
    if (part != 0x92) {
        // Some revisions differ; also accept "present on bus" as a fallback.
        if (!M5.In_I2C.scanID(LTR553_ADDR)) {
            Serial.println("[prox] LTR-553 not found on internal I2C");
            return false;
        }
        Serial.println("[prox] part id mismatch but device answers at 0x23 — continuing");
    }
    // PS LED: 60kHz, current 100% (0x7F default); 8 pulses; 50ms measurement rate.
    M5.In_I2C.writeRegister8(LTR553_ADDR, LTR553_PS_LED,      0x7F, LTR553_I2C_FREQ);
    M5.In_I2C.writeRegister8(LTR553_ADDR, LTR553_PS_N_PULSES, 0x08, LTR553_I2C_FREQ);
    M5.In_I2C.writeRegister8(LTR553_ADDR, LTR553_PS_MEAS,     0x02, LTR553_I2C_FREQ);
    // PS_CONTR = active mode.
    M5.In_I2C.writeRegister8(LTR553_ADDR, LTR553_PS_CONTR,    0x03, LTR553_I2C_FREQ);
    delay(15);  // wakeup time
    return true;
}

void proximity_init() {
    g_detected = ltr553_begin();
    Serial.printf("[prox] sensor %s (access only, no reaction)\n", g_detected ? "ready" : "absent");
}

bool proximity_is_detected() { return g_detected; }

int proximity_read_raw() {
    if (!g_detected || camera_is_busy()) return -1;
    uint8_t lo = M5.In_I2C.readRegister8(LTR553_ADDR, LTR553_PS_DATA_0, LTR553_I2C_FREQ);
    uint8_t hi = M5.In_I2C.readRegister8(LTR553_ADDR, LTR553_PS_DATA_1, LTR553_I2C_FREQ) & 0x07;
    return ((int)hi << 8) | lo;
}
