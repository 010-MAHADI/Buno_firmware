# Buno M3 Hardware Test Report — Sensors, Reflex, Touch-to-Talk, LDR/Sleep

**Status:** PENDING formal M3 hardware report and gate. M3 software/CI is green; Mahadi verified informal Dec 27 hardware checks (A↔B communication, display face/animation long run with no ESP restart, server communication), but formal M3/M1+M2 checklists and soak are still pending and mic/speaker conversation remains unverified.
**Target firmware:** `buno-mind 0.4.0` and `buno-body 0.4.0` (protocol `1.0`). Software changes on 2027-01-02 removed BH1750/auto-brightness, added the ESP-A bare-LDR light/idle/sleep logic, and added ESP-B soft-sleep/servo-twitch support; version tags were not bumped.
**Release rule:** Do **not** create/publish the `v0.4.0` tag or claim M3/G2/G3 passed until Mahadi records this report. M3 testing does **not** replace the pending M1+M2 hardware verification or the G2 UART soak.
**2027-01-02 code note:** BH1750 (`0x23`) and auto-brightness are **removed** from both firmwares; ESP-B no longer probes `0x23` and sends no `LIGHT` message. The final light sensor is the bare **LDR on ESP-A `GPIO10`** (ADC1_CH9), implemented with filtering/hysteresis/startle/dark-sleep/idle-soft-sleep logic. Real-room LDR threshold calibration and all light/sleep timings below are **pending hardware**. ESP-B `GPIO1` is reserved for headset sense (design unconfirmed, never LDR). DVP camera fallback is dropped (USB UVC only). The display driver is still the 240×240 bench module; the final 240×296 panel migration is a later task.

## 1. Preparation and safety

1. Build the matching artifacts from the latest green `main` CI run:
   - ESP-A: `buno-mind-firmware` → `firmware_mind/build/merged-binary.bin`
   - ESP-B: `buno-body-firmware` → `firmware_body/build/merged-binary.bin`
2. Flash both boards through the **COM** USB-C port with the merged binary at `0x0`. Record both git SHAs and the CI run ID.
3. Keep the current development guard setting (`CONFIG_BUNO_ALLOW_ANY_BOARD=y`) until the strict MAC guard is verified; do not drive peripherals on a mismatched board.
4. Wire sensors only with 3.3 V power and common ground:
   - Shared I2C (ESP-B): `SDA=GPIO8`, `SCL=GPIO9`, 400 kHz, external pull-ups required (typically 4.7 kΩ–10 kΩ to 3.3 V). Verify no 5 V reaches I2C.
   - MPU6050 `0x68`, VL53L0X `0x29`, BMP280 `0x76` (BMP280 has **no humidity channel**; `ENV_DATA` sends `0xFFFF` unavailable). **No BH1750 is connected or probed.**
   - **ESP-A bare LDR on `GPIO10` (ADC1_CH9):** `3.3V -> LDR -> GPIO10 node -> 10 kΩ -> GND`, LDR facing up; more light = higher raw ADC value. Do not use ESP-B `GPIO1` (headset sense reserved) and do not move the mic pins (`GPIO6`/`GPIO15`) or `GPIO16` `AMP_SD`.
   - TTP223 OUT → `GPIO16` (ESP-B); 4× bare TCRT5000L → `GPIO39` FL, `GPIO40` FR, `GPIO41` BL, `GPIO42` BR, each with the locked `220 Ω` + `10 kΩ` network.
   - UART1: ESP-A TX/RX ↔ ESP-B RX/TX at `921,600` baud; keep the 1 kΩ series resistors.
5. Servos are optional for the first M3 pass. If connected, use the correct 5 V rail/common ground and watch for unexpected motion during lift/edge/obstacle/link-loss tests and the brief light-startle twitch. `SERVO_EN` (`GPIO2`) must be low except during the 320 ms startle twitch and must go low on reflex safety events.
6. Power off before changing wiring. Never connect 9 V PD to the IP2312 charger; use its 5 V input.

## 2. ESP-B sensor checklist

- [ ] Boot log prints the board identity and `SENS` diagnostics about every 5 s; no I2C errors or watchdog resets. `SENS` should show `present=...` without the old light bit and `sleep=0` while awake.
- [ ] Boot log contains **no BH1750 probe at `0x23`** and no `BH1750=` field.
- [ ] MPU6050 reports plausible acceleration at rest (about ±1 g on the mounted vertical axis) and changes when tilted. Record the actual axis/sign so the upright calibration axis can be confirmed.
- [ ] BMP280 temperature is plausible for the room; pressure is near local atmospheric pressure (about 100–102 kPa at low altitude). Confirm `humidity_x100=65535` / `humidity_available=false`.
- [ ] VL53L0X distance tracks a hand/card from about 30 mm to at least 300 mm; readings recover after removing the target.
- [ ] TTP223 reports press/release correctly. Confirm active-high and whether an external pull resistor is required `[VERIFY]`.
- [ ] Each TCRT5000L reports reflection on a surface and loss when lifted. Confirm **LOW = reflection** `[VERIFY]` and that FL/FR/BL/BR map to `GPIO39/40/41/42` correctly.
- [ ] Force an `ENV_REQ` path (sensor MCP call below) and confirm one fresh `ENV_DATA` response; measure/record the forced BMP280 read time (expected about 15 ms `[VERIFY]`).

## 3. ESP-B reflex/display checklist

Use the serial monitor and the 240×240 display. Sounds are not expected yet: M3 emits `SOUND_REQ` IDs, while synthesis/playback is M4.

- [ ] Short tap (<500 ms): Happy face + `SOUND_REQ HAPPY_CHIRP`; no repeated events from one press.
- [ ] Hold ≥500 ms: Love face + `SOUND_REQ PURR_LOVE`; release does not add a spurious tap.
- [ ] Three short taps within 1.2 s: Love face + `SOUND_REQ PURR_LOVE`; record whether the first taps also produce visible tap reactions.
- [ ] Lift while resting: Thinking face + `SERVO_EN` low; set back down: Joy face.
- [ ] Free fall (safe short drop onto a padded surface): Shocked face + `SOUND_REQ STARTLED` + `SERVO_EN` low.
- [ ] Upside-down: Confused face + `SOUND_REQ PUT_ME_DOWN`; restore upright and confirm recovery.
- [ ] Shake 1–2 impulses: Angry 1; 3+ impulses: Angry 3; confirm the 1 s window/cooldown does not retrigger continuously.
- [ ] Partial drop/edge (lift one or two drop sensors while still supported): Surprised face + `EVT_EDGE` + `SERVO_EN` low; return all sensors to the surface and confirm recovery.
- [ ] Obstacle ≤150 mm: Thinking face + `EVT_OBSTACLE` + `SERVO_EN` low; clear >180 mm for 4 samples restores normal behavior. Record actual trigger/clear distances and hysteresis.
- [ ] Local reflex face overrides ESP-A expressions and expires back to the A state. Display brightness changes only on explicit brightness commands (no auto-brightness).
- [ ] Disconnect the UART link: ESP-B enters its safe Confused face, clears the reliable outbox, resets `sleep_mode=AWAKE` (display wakes if it was in soft sleep), and does not drive servos. Reconnect and confirm recovery.

## 4. ESP-A LDR / light / idle soft-sleep checklist

All thresholds and timers are named constants in `firmware_mind/main/buno/light_logic.h` only: sample 100 ms, 4× oversample, 8-sample filter, dark `<=600` raw, bright `>=1200` raw (hysteresis), 15 s startle cooldown, 1.8 s startle restore, dark yawn 3 min, sleepy settle 3.5 s, dark asleep 5 min, sleep-enter delay 2.5 s, idle 12 min. Adjust only those constants if your real-room raw values differ; rebuild/flash both boards when the protocol/source changes.

- [ ] On ESP-A boot, serial shows `buno_light: LDR monitor starting on GPIO10 (ADC1_CH9): dark<=600 bright>=1200 filter=8 x 100ms, ...`; then `LDR raw=<0..4095> filtered=<0..4095> state=... soft_sleep=... actions(...)` about every 1 s.
- [ ] Calibration readings: record `raw` and `filtered` with the LDR (a) fully covered/dark room, (b) normal room light, (c) bright light/phone torch. Confirm covered raw is near 0 and bright raw rises; if dark/bright thresholds are wrong for the room, edit only the constants in `light_logic.h` and note the chosen values in the report.
- [ ] Sudden light/dark change (cover/uncover LDR quickly): ESP-A logs `actions(startle=1 ...)`; ESP-B shows `SCARED` face, emits the mapped startle clip/sound request, and (with servos connected) performs a brief ~320 ms small limb twitch then `SERVO_EN` returns low. A second cover/uncover within 15 s must **not** startle again; after 15 s it should.
- [ ] Remove the startle face after ~1.8 s: expression returns to neutral if no newer expression took over and nothing is speaking.
- [ ] Prolonged dark (~3 min): ESP-A logs `yawn=1`; ESP-B shows `YAWN` face at about 3 min.
- [ ] ~3.5 s later: ESP-A logs `sleepy=1`; ESP-B shows `SLEEPY` slow-blink face.
- [ ] ~5 min in dark: ESP-A logs `asleep=1`; ESP-B shows `ASLEEP` face.
- [ ] ~2.5 s later: ESP-A logs `sleep=1` (`actions(enter_soft_sleep=1)`) and sends `SLEEP_CMD mode=1`; ESP-B display backlight turns off and logs `Soft sleep ENTER`. Verify IMU/ToF/BMP280 polling stops (`SENS` values/sleep state quiet, no continuous sensor updates), while direct TTP223 touch and drop-sensor GPIO reads still work (`EVT_TOUCH`/edge can still be raised).
- [ ] Idle path (not dark): leave Buno in normal room light with no talking/touch/motion for 12 min. ESP-A logs `enter_soft_sleep=1` with idle reason; ESP-B backlight off + `Soft sleep ENTER`. Touch/motion/edge/obstacle events, talking, or boot-button activity before 12 min must reset the idle timer and prevent sleep.
- [ ] Wake in darkness: from soft sleep in a dark room, tap the top touch or say `"Buno"` (wake word — acoustic availability pending) and confirm ESP-A logs `wake=1`, sends `SLEEP_CMD mode=0`, ESP-B logs `Soft sleep EXIT`, restores the display backlight at its previous brightness, resumes sensor polling, and restores a neutral/current face. A light change (cover→uncover) also wakes from soft sleep.
- [ ] While awake, speaking/talking resets both the idle and dark timers; a touch or motion/edge/obstacle event during the dark countdown restarts the 3/5 min stages.
- [ ] MCP `self.buno.get_sensors` JSON includes local `light.valid`, `light.raw`, `light.filtered`, `light.dark`, `light.soft_sleep`, `light.sleep_reason`, and no `light.lux`; `self.buno.set_brightness` accepts `value` only (no `auto_mode`), and brightness stays fixed until an explicit command.
- [ ] Servo safety: during the startle twitch only, `SERVO_EN` goes high for the short twitch and returns low; link-loss/reflex safety events stop any twitch (`SERVO_EN` low). No walking gait motion should occur in M3.

## 5. ESP-A touch-to-talk and sensor MCP checklist

- [ ] TAP on TTP223 starts/stops chat according to XiaoZhi `ToggleChatState()` for the current state; serial log shows `touch TAP -> ToggleChatState`.
- [ ] Two TAPs inside 350 ms do not double-toggle; a 3-tap stroke does not leave chat unexpectedly toggled. LONG/STROKE alone do not toggle chat.
- [ ] Verify touch gestures and debounce UX on the real device; record any latency or accidental toggles `[VERIFY]`.
- [ ] Ask the AI for the current temperature/pressure (or invoke `self.buno.get_sensors` through MCP). The JSON includes plausible `env.temp_c`, `env.pressure_pa`, local `light` raw/filtered/dark/soft_sleep/sleep_reason, latest touch/motion/edge/obstacle values, `age_ms`, and `humidity_available=false`.
- [ ] Confirm the MCP call requests a fresh `ENV_REQ` when connected; a subsequent call/response reflects the new reading. Record cache age if the value is not fresh.
- [ ] `self.buno.link_status` shows `ack_rx`, `nack_rx`, and `events_rx` increasing as reliable ESP-B events arrive.
- [ ] Reliable event flow: ESP-B events are ACKed by ESP-A; if an ACK is withheld, retries use the same sequence with `IS_RETRY` and stop after the configured attempts. Record observed retry timing (150 ms `[VERIFY]`).
- [ ] M1+M2 regression: display still shows faces/status, A expressions still reach ESP-B, and lip-sync still works during TTS.

## 6. Items still marked `[VERIFY]`

- LDR divider wiring/ADC raw values on the real `GPIO10` node, chosen dark/bright thresholds for the real room, filter noise behavior, and all dark/idle/startle timings on hardware.
- Soft-sleep behavior on the real display/backlight and sensor quiet mode (touch/drop still live; wake by touch/wake word/light).
- Startle limb twitch safety and `SERVO_EN` pulse on the real servo rail.
- TTP223 active-high/pull behavior and real gesture classification.
- TCRT5000L `LOW = reflection` polarity, resistor values, and FL/FR/BL/BR mapping.
- MPU6050 mount orientation, calibration samples, shake/free-fall/upside-down thresholds.
- Edge debounce, obstacle trigger/clear distances and hysteresis on the actual body.
- BMP280 forced-read latency, pressure plausibility, and humidity-unavailable reporting.
- VL53L0X timing/accuracy in the final enclosure.
- Real UART ACK/retry timing and outbox behavior at 921,600 baud, including new `SLEEP_CMD`/`MOVE TWITCH`/9-field `STATE_SYNC`.
- Touch-to-talk debounce UX, especially the first taps of a stroke gesture.
- Servo-off safety behavior with the actual servo rail; no servo motion on lift/edge/obstacle/link loss.
- External I2C pull-ups and bus stability with all sensors connected.

## 7. Test report template

Paste this into the session or a follow-up issue after testing:

```
Milestone: M3
Firmware: mind-v0.4.0 (git SHA: __________)  body-v0.4.0 (git SHA: __________)
CI run: __________
Date/time: __________
Boards: ESP-A __________ / ESP-B __________
Power: USB / battery (voltage: ______)   Wi-Fi: connected / offline
Sensors connected: MPU6050 / VL53L0X / BMP280 / TTP223 / 4x TCRT5000L / ESP-A LDR GPIO10
Servos connected: yes / no
LDR calibration raw/filtered: dark=____/____  room=____/____  bright=____/____
Chosen constants (if changed in light_logic.h): dark=____ bright=____ filter=____ startle_cooldown=____ dark_yawn=____ dark_sleep=____ idle=____
Observed timings: startle=____s yawn=____s sleepy=____s asleep=____s soft_sleep=____s wake=____s

Per-checklist result:
  ESP-B sensors: PASS / FAIL / N/A  notes:
  ESP-B reflex: PASS / FAIL / N/A   notes:
  ESP-A LDR/light/sleep: PASS / FAIL / N/A  notes:
  ESP-A touch-to-talk: PASS / FAIL / N/A  notes:
  Sensor MCP/ENV flow: PASS / FAIL / N/A  notes:
  Link ACK/retry/safe state: PASS / FAIL / N/A  notes:
  Servo startle twitch safety: PASS / FAIL / N/A  notes:

Failures/retries:
Serial log excerpts (both boards; redact Wi-Fi passwords/tokens/API keys):
Observed thresholds/timings:
Overall: PASS / FAIL (do not tag v0.4.0 until PASS and M1+M2/G2 are closed)
```

Keep raw serial logs outside the repository if they contain credentials, Wi-Fi names/passwords, tokens, or API keys.
