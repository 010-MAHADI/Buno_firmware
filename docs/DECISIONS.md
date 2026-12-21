# Locked Engineering Decisions (`docs/DECISIONS.md`)

All decisions below are locked by Mahadi and mirrored in `Plans/Buno_Coding_Plan.md`, `Plans/Buno_Pin_Diagram.md`, and `Plans/Buno_Pin_Diagram_Visual.pdf`. The visual pin PDF is currently v1.2 and needs manual regeneration to match the two-microphone decision below.

| Date | Area | Decision | Notes |
|---|---|---|---|
| 2026-12-14 | Architecture | Dual ESP32-S3 N16R8 (`ESP-A Mind` + `ESP-B Body`) | No mini-PC brain; reflexes & display isolated on ESP-B (no Wi-Fi/BT compiled on ESP-B). |
| 2026-12-14 | Environment Sensor | `BMP280` (I2C `0x76`) | Purchased; temp + pressure only (no humidity). |
| 2026-12-15 | ESP-IDF Version | `release/v6.1` (`>= 6.0.1`) | Required by upstream `78/xiaozhi-esp32`. Both boards use ESP-IDF v6.x. |
| 2026-12-15 | AI Server & LLM | **Main:** own `xiaozhi-esp32-server` (PC test → small VPS, not Lagbe prod VPS); Gemini default / GPT switchable; Bangla + English + custom voice. **Backup:** `xiaozhi.me` (English-only). | Runtime-switchable via XiaoZhi config/NVS. |
| 2026-12-15 | Wi-Fi Provisioning | XiaoZhi built-in hotspot / BluFi provisioning | No custom Phase-2 captive portal. |
| 2026-12-15 | Display Reset Pin | ESP-B `DISP_RES = GPIO 14` | Matches visual pin diagram v1.2. |
| 2026-12-15 | Servos | 4× MG90S directly on ESP-B `GPIO 15, 7, 6, 5` (LEDC PWM + 10kΩ pull-down each), `SERVO_EN = GPIO 2` | **PCA9685 NOT used** unless servo count grows to 6–8. |
| 2026-12-15 | Power & Gauge | `IP2312` charger (5V USB-C / 5V Qi dock, **never 9V PD**); `INA226` at `0x40` | No PCA9685 on I2C, so INA226 stays at default `0x40`. |
| 2026-12-15 | Drop Sensors | 4× bare `TCRT5000L` on `GPIO 39, 40, 41, 42` | Each needs `220Ω` (IR LED) + `10kΩ` (collector pull-up). |
| 2026-12-15 | Removed Parts | Buzzer and MQ-2 removed | No pins assigned. |
| 2026-12-15 | Camera Wiring | Plugs directly into ESP-A native `'USB'` Type-C port (`GPIO 19/20`), `USB-OTG` pad closed on ESP-A only, power via `'COM'` pigtail | `GPIO 14` remains spare (`CAM_EN` only if falling back to DVP/USB-A breakout). |
| 2026-12-21 | ESP-A Microphones | Two `INMP441`, left/right at the headphone-circle positions; GPIO6/I2S0 RX left, GPIO15/I2S1 slave RX right; BCLK GPIO5 and WS GPIO4 shared | GPIO assignments unchanged. GPIO6 mono PCM remains the AFE/wake-word/ASR input; I2S1 right channel is used for left/right DOA and gaze. No 360-degree direction claim. |
