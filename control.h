#pragma once
#include <Arduino.h>
#include "rc_input.h"
#include "imu.h"

#define ESC_LEFT_PIN  25
#define ESC_RIGHT_PIN 26
#define PWM_MIN_US     1000
#define PWM_MAX_US     2000

struct Settings {
    float kd;
    float filterAlpha;
    bool stabilizerEnabled;
};

struct Telemetry {
    float gyroZRaw;
    float gyroZFilt;
    float correction;
    uint16_t pwmLeftUs;
    uint16_t pwmRightUs;
    float loopHz;
    uint32_t loopDtUs;
    bool rcValid;
    bool imuValid;
};

bool controlInit(const Settings& settings);
void controlUpdate(const RcState& rc, const ImuSample& imu, const Settings& settings, Telemetry& tel);
void escWriteMicroseconds(uint16_t leftUs, uint16_t rightUs);
