#pragma once
#include <Arduino.h>
#include <Wire.h>

#define MPU9250_ADDR 0x68
#define GYRO_Z_OUT_H 0x47
#define GYRO_CONFIG  0x1B
#define PWR_MGMT_1   0x6B
#define WHO_AM_I     0x75
#define WHO_AM_I_VAL 0x71

struct ImuSample {
    bool valid;
    float gyroZDegPerSec;
};

bool imuInit();
bool imuRead(ImuSample& out);
void imuCalibrate();
bool imuIsHealthy();
