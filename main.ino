#include <Arduino.h>
#include <Preferences.h>
#include "rc_input.h"
#include "imu.h"
#include "control.h"
#include "webserver.h"

#define CONTROL_LOOP_HZ 250
#define CONTROL_PERIOD_US (1000000 / CONTROL_LOOP_HZ)

static Settings g_settings;
static Telemetry g_telemetry;
static portMUX_TYPE g_telemMux = portMUX_INITIALIZER_UNLOCKED;

static void controlTask(void* arg) {
  uint32_t lastWake = micros();
  uint32_t lastPrint = 0;
  uint32_t lastLog = 0;
  for (;;) {
    uint32_t now = micros();
    uint32_t dt = now - lastWake;
    lastWake = now;

    RcState rc;
    ImuSample imu;
    rcGet(rc);
    imuRead(imu);

    controlUpdate(rc, imu, g_settings, g_telemetry);
    g_telemetry.loopDtUs = dt;
    g_telemetry.loopHz = dt > 0 ? 1e6f / (float)dt : 0.0f;

    taskENTER_CRITICAL(&g_telemMux);
    Telemetry telCopy = g_telemetry;
    taskEXIT_CRITICAL(&g_telemMux);

    if (now - lastPrint > 1000000) {
      Serial.printf("Loop: %.1f Hz, dt %u us, RC %s, IMU %s, L %u R %u\n",
        telCopy.loopHz, telCopy.loopDtUs,
        telCopy.rcValid ? "OK" : "LOST",
        telCopy.imuValid ? "OK" : "FAIL",
        telCopy.pwmLeftUs, telCopy.pwmRightUs);
      lastPrint = now;
    }

    if (now - lastLog > 500000) {
      webserverLog("IMU raw %.2f filt %.2f corr %.2f L %u R %u",
        telCopy.gyroZRaw, telCopy.gyroZFilt, telCopy.correction,
        telCopy.pwmLeftUs, telCopy.pwmRightUs);
      lastLog = now;
    }

    taskYIELD();
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(1));
  }
}

static void webTask(void* arg) {
  uint32_t lastBroadcast = 0;
  for (;;) {
    webserverLoop();
    uint32_t now = millis();
    if (now - lastBroadcast >= 50) {
      taskENTER_CRITICAL(&g_telemMux);
      Telemetry telCopy = g_telemetry;
      taskEXIT_CRITICAL(&g_telemMux);
      webserverBroadcastTelemetry(telCopy);
      lastBroadcast = now;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== Hovercraft Stabilizer ===");
  Serial.printf("Chip rev %d, cores %d, CPU freq %d MHz\n",
    ESP.getChipRevision(), ESP.getChipCores(), ESP.getCpuFreqMHz());

  Preferences prefs;
  prefs.begin("hover", false);
  g_settings.kd = prefs.getFloat("kd", 0.0f);
  g_settings.filterAlpha = prefs.getFloat("alpha", 0.1f);
  g_settings.stabilizerEnabled = prefs.getBool("stab", false);
  prefs.end();

  Serial.printf("Settings: Kd=%.2f alpha=%.2f stab=%s\n",
    g_settings.kd, g_settings.filterAlpha, g_settings.stabilizerEnabled ? "ON" : "OFF");

  if (!rcInit()) {
    Serial.println("RC init failed");
  } else {
    Serial.println("RC init OK");
  }

  if (!imuInit()) {
    Serial.println("IMU init failed — continuing without IMU");
  } else {
    Serial.println("IMU init OK");
  }

  if (!controlInit(g_settings)) {
    Serial.println("Control init failed");
  } else {
    Serial.println("Control init OK");
  }

  if (!webserverInit(g_settings)) {
    Serial.println("Webserver init failed");
  } else {
    Serial.println("Webserver init OK");
  }

  webserverLog("System initialized. Control loop target %.0f Hz", (float)CONTROL_LOOP_HZ);
  webserverLog("IMU status: %s", imuIsHealthy() ? "OK" : "FAILED");

  xTaskCreatePinnedToCore(controlTask, "Control", 4096, nullptr, 2, nullptr, 0);
  xTaskCreatePinnedToCore(webTask, "Web", 8192, nullptr, 1, nullptr, 1);

  Serial.println("Tasks started");
}

void loop() {
  vTaskDelete(nullptr);
}
