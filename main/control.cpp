#include "control.h"
#include <ESP32Servo.h>

static Servo escLeft;
static Servo escRight;
static float g_gyroZFilt = 0.0f;

bool controlInit(const Settings& settings) {
    escLeft.attach(ESC_LEFT_PIN);
    escRight.attach(ESC_RIGHT_PIN);
    escLeft.writeMicroseconds(PWM_MIN_US);
    escRight.writeMicroseconds(PWM_MIN_US);
    g_gyroZFilt = 0.0f;
    return true;
}

void escWriteMicroseconds(uint16_t leftUs, uint16_t rightUs) {
    escLeft.writeMicroseconds(leftUs);
    escRight.writeMicroseconds(rightUs);
}

static inline uint16_t constrainPwm(uint16_t us) {
    if (us < PWM_MIN_US) return PWM_MIN_US;
    if (us > PWM_MAX_US) return PWM_MAX_US;
    return us;
}

void controlUpdate(const RcState& rc, const ImuSample& imu, const Settings& settings, Telemetry& tel) {
    tel.rcValid = rc.valid;
    tel.imuValid = imu.valid;
    tel.gyroZRaw = imu.valid ? imu.gyroZDegPerSec : 0.0f;

    if (!rc.valid || !imu.valid) {
        tel.correction = 0.0f;
        tel.pwmLeftUs = PWM_MIN_US;
        tel.pwmRightUs = PWM_MIN_US;
        escWriteMicroseconds(tel.pwmLeftUs, tel.pwmRightUs);
        return;
    }

    g_gyroZFilt += settings.filterAlpha * (tel.gyroZRaw - g_gyroZFilt);
    tel.gyroZFilt = g_gyroZFilt;

    if (settings.stabilizerEnabled) {
        tel.correction = settings.kd * tel.gyroZFilt;
    } else {
        tel.correction = 0.0f;
    }

    float leftF  = (float)rc.throttleUs + (float)(rc.rudderUs - PWM_CENTER_US) - tel.correction;
    float rightF = (float)rc.throttleUs - (float)(rc.rudderUs - PWM_CENTER_US) + tel.correction;

    tel.pwmLeftUs  = constrainPwm((uint16_t)leftF);
    tel.pwmRightUs = constrainPwm((uint16_t)rightF);

    escWriteMicroseconds(tel.pwmLeftUs, tel.pwmRightUs);
}
