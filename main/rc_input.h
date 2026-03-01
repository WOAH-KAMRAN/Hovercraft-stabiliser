#pragma once
#include <Arduino.h>

#define RC_THROTTLE_PIN 34
#define RC_RUDDER_PIN   35
#define RC_TIMEOUT_MS   50
#define PWM_MIN_US      1000
#define PWM_MAX_US      2000
#define PWM_CENTER_US   1500

struct RcState {
    bool valid;
    uint32_t lastUpdateUs;
    uint16_t throttleUs;
    uint16_t rudderUs;
};

bool rcInit();
bool rcGet(RcState& out);
