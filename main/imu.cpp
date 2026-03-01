#include "imu.h"

static float g_gyroZOffsetDegPerSec = 0.0f;
static bool g_imuHealthy = false;

static void i2cScan() {
  Serial.println("Scanning I2C bus...");
  byte error, address;
  int nDevices = 0;
  for (address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();
    if (error == 0) {
      Serial.printf("I2C device found at 0x%02X\n", address);
      nDevices++;
    }
  }
  if (nDevices == 0) {
    Serial.println("No I2C devices found");
  } else {
    Serial.printf("Found %d device(s)\n", nDevices);
  }
}

static bool writeReg(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return (Wire.endTransmission() == 0);
}

static uint8_t readReg(uint8_t addr, uint8_t reg) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return 0xFF;
    Wire.requestFrom(addr, (uint8_t)1);
    return Wire.read();
}

bool imuInit() {
    Wire.begin();
    delay(200);
    Wire.setClock(100000);

    uint8_t who = 0xFF;
    for (int attempt = 0; attempt < 3; ++attempt) {
        who = readReg(MPU9250_ADDR, WHO_AM_I);
        Serial.printf("Attempt %d: WHO_AM_I @0x%02X = 0x%02X (expected 0x%02X)\n",
                      attempt+1, MPU9250_ADDR, who, WHO_AM_I_VAL);
        if (who == WHO_AM_I_VAL) break;
        delay(100);
    }

    if (who != WHO_AM_I_VAL) {
        const uint8_t altAddr = 0x69;
        for (int attempt = 0; attempt < 3; ++attempt) {
            who = readReg(altAddr, WHO_AM_I);
            Serial.printf("Attempt %d: WHO_AM_I @0x%02X = 0x%02X (expected 0x%02X)\n",
                          attempt+1, altAddr, who, WHO_AM_I_VAL);
            if (who == WHO_AM_I_VAL) break;
            delay(100);
        }

        if (who != WHO_AM_I_VAL) {
            Serial.println("MPU9250 not detected on 0x68 or 0x69 after retries");
            return false;
        }

        Serial.println("Detected MPU9250 at 0x69 (AD0 high). Update address if needed.");
        return false; // still failing intentionally
    }

    if (!writeReg(MPU9250_ADDR, PWR_MGMT_1, 0x00)) {
        Serial.println("Failed to reset PWR_MGMT_1");
        return false;
    }
    delay(20);

    if (!writeReg(MPU9250_ADDR, GYRO_CONFIG, 0x00)) {
        Serial.println("Failed to set GYRO_CONFIG");
        return false;
    }
    delay(20);

    g_imuHealthy = true;
    Serial.println("IMU init OK");

    imuCalibrate();
    return true;
}

void imuCalibrate() {
    const int N = 256;
    float sum = 0.0f;

    Serial.printf("Calibrating gyro Z (%d samples)...", N);

    for (int i = 0; i < N; ++i) {
        int16_t gz = 0;

        Wire.beginTransmission(MPU9250_ADDR);
        Wire.write(GYRO_Z_OUT_H);

        if (Wire.endTransmission() != 0) break;

        Wire.requestFrom(MPU9250_ADDR, (uint8_t)2);

        if (Wire.available() >= 2) {
            gz = (Wire.read() << 8) | Wire.read();
        }

        sum += (float)gz / 131.0f;
        delay(1);
    }

    g_gyroZOffsetDegPerSec = sum / N;

    Serial.printf(" done. Offset = %.2f deg/s\n",
                  g_gyroZOffsetDegPerSec);
}

bool imuRead(ImuSample& out) {

    if (!g_imuHealthy) {
        out.valid = false;
        return false;
    }

    Wire.beginTransmission(MPU9250_ADDR);
    Wire.write(GYRO_Z_OUT_H);

    if (Wire.endTransmission() != 0) {
        out.valid = false;
        return false;
    }

    Wire.requestFrom(MPU9250_ADDR, (uint8_t)2);

    if (Wire.available() < 2) {
        out.valid = false;
        return false;
    }

    int16_t gz = (Wire.read() << 8) | Wire.read();

    out.gyroZDegPerSec =
        (float)gz / 131.0f - g_gyroZOffsetDegPerSec;

    out.valid = true;
    return true;
}

bool imuIsHealthy() {
    return g_imuHealthy;
}