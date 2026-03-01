#include "rc_input.h"

static volatile uint32_t g_throttleRiseUs = 0;
static volatile uint32_t g_throttleWidthUs = 0;
static volatile uint32_t g_rudderRiseUs = 0;
static volatile uint32_t g_rudderWidthUs = 0;

static void IRAM_ATTR throttleISR() {
    uint32_t now = micros();
    if (digitalRead(RC_THROTTLE_PIN) == HIGH) {
        g_throttleRiseUs = now;
    } else {
        if (g_throttleRiseUs != 0) {
            uint32_t width = now - g_throttleRiseUs;
            if (width >= PWM_MIN_US && width <= PWM_MAX_US) {
                g_throttleWidthUs = width;
            }
        }
    }
}

static void IRAM_ATTR rudderISR() {
    uint32_t now = micros();
    if (digitalRead(RC_RUDDER_PIN) == HIGH) {
        g_rudderRiseUs = now;
    } else {
        if (g_rudderRiseUs != 0) {
            uint32_t width = now - g_rudderRiseUs;
            if (width >= PWM_MIN_US && width <= PWM_MAX_US) {
                g_rudderWidthUs = width;
            }
        }
    }
}

bool rcInit() {
    pinMode(RC_THROTTLE_PIN, INPUT_PULLUP);
    pinMode(RC_RUDDER_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(RC_THROTTLE_PIN), throttleISR, CHANGE);
    attachInterrupt(digitalPinToInterrupt(RC_RUDDER_PIN), rudderISR, CHANGE);
    return true;
}

bool rcGet(RcState& out) {
    uint32_t now = micros();
    uint32_t throttleUs = g_throttleWidthUs;
    uint32_t rudderUs = g_rudderWidthUs;

    bool recentThrottle = (now - g_throttleRiseUs) < (RC_TIMEOUT_MS * 1000);
    bool recentRudder   = (now - g_rudderRiseUs)   < (RC_TIMEOUT_MS * 1000);

    out.valid = recentThrottle && recentRudder && (throttleUs != 0) && (rudderUs != 0);
    out.lastUpdateUs = now;
    out.throttleUs = throttleUs;
    out.rudderUs   = rudderUs;

    return out.valid;
}
