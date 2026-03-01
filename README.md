# Hovercraft Differential-Thrust Stabilizer

Modular, dual-core ESP32 firmware for yaw-rate damping stabilization using RC PWM input, MPU9250 IMU, and a WebSocket dashboard.

## Hardware wiring

- **RC PWM inputs (3.3V logic)**:
  - Throttle → GPIO34
  - Rudder   → GPIO35
- **ESC outputs**:
  - Left  → GPIO25
  - Right → GPIO26
- **I2C (MPU9250)**:
  - SDA → GPIO21
  - SCL → GPIO22
  - MPU9250 address 0x68 (AD0 floating)

## Features

- **Real-time control loop** on Core 0 (≥200 Hz, target 250 Hz)
- **Yaw-rate damping**: `correction = Kd * filtered_gyro_Z`
- **Differential thrust mixing**:
  - `Left  = Throttle + Rudder - Correction`
  - `Right = Throttle - Rudder + Correction`
- **Safety**: RC failsafe, IMU failsafe, PWM constraints (1000–2000 µs)
- **Live tuning**: WiFi SoftAP, WebSocket dashboard at `http://192.168.4.1`
  - Sliders for Kd and filter alpha
  - Toggle for stabilization enable/disable
  - Real-time telemetry at ~20 Hz
- **Persistence**: Settings saved in NVS (Preferences)

## Web dashboard

Connect to AP `Hovercraft` (password `hover123`) and open any browser to `http://192.168.4.1`.

Shows:
- RC/IMU status
- Loop frequency and timing
- Gyro raw/filtered and correction
- ESC PWM outputs
- Live tuning sliders

## Tuning guide

1. **Start with stabilization OFF**. Verify manual control works.
2. **Enable stabilization** with `Kd = 0`. Confirm no effect.
3. **Ramp Kd** upward in small steps (e.g., 0.1 → 0.3 → 0.5).  
   - If oscillation appears, reduce Kd.
   - If yaw is still under-damped, increase Kd.
4. **Adjust filter alpha** (0–1).  
   - Lower alpha = more smoothing, more lag.  
   - Higher alpha = less lag, more noise. Typical 0.05–0.2.
5. **Test**: give a quick yaw pulse; the craft should resist and return to straight tracking without overshoot.

## Build and upload

- Use Arduino IDE with ESP32 board support.
- Install libraries: `ESP32Servo`, `ArduinoJson`, `Preferences` (built-in).
- Select Board: `ESP32 Dev Module`.
- Upload and open Serial Monitor (115200) for diagnostics.

## Architecture notes

- **Core 0**: Real-time control loop (RC, IMU, filtering, mixing, ESC PWM).
- **Core 1**: WiFi, HTTP/WebSocket server, telemetry broadcast.
- No `delay()` in control loop; uses `vTaskDelayUntil`.
- Shared telemetry protected by a portMUX critical section.
- Settings persisted via Preferences (NVS).

## Future extensions

- Heading hold mode (add yaw integration)
- Integral term for steady-state bias
- Lift motor stabilization
- Autonomous straight tracking
- Data logging to SPIFFS

## License

MIT
