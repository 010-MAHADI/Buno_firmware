# Buno M3 Hardware Test Report — Sensors, Reflex, Touch-to-Talk

**Status:** PENDING formal M3 hardware report and gate. M3 software/CI is green; Mahadi verified informal Dec 27 hardware checks (A↔B communication, display face/animation long run with no ESP restart, server communication), but formal M3/M1+M2 checklists and soak are still pending and mic/speaker conversation remains unverified.
**Target firmware:** `buno-mind 0.4.0` and `buno-body 0.4.0` (protocol `1.0`).
**Release rule:** Do **not** create/publish the `v0.4.0` tag or claim M3/G2/G3 passed until Mahadi records this report. M3 testing does **not** replace the pending M1+M2 hardware verification or the G2 UART soak.
**2026-12-31 documentation note:** BH1750 is dropped for future hardware in favor of a bare LDR on ESP-A `GPIO10` with no auto-brightness; the existing BH1750/auto-brightness code and tests below remain valid only for the current firmware until a later code task removes/migrates them. ESP-B `GPIO1` is reserved for headset sense (design unconfirmed). DVP camera fallback is dropped (USB UVC only).

## 1. Preparation and safety

1. Build the matching artifacts from the latest green `main` CI run:
   - ESP-A: `buno-mind-firmware` → `firmware_mind/build/merged-binary.bin`
   - ESP-B: `buno-body-firmware` → `firmware_body/build/merged-binary.bin`
2. Flash both boards through the **COM** USB-C port with the merged binary at `0x0`. Record both git SHAs and the CI run ID.
3. Keep the current development guard setting (`CONFIG_BUNO_ALLOW_ANY_BOARD=y`) until the strict MAC guard is verified; do not drive peripherals on a mismatched board.
4. Wire sensors only with 3.3 V power and common ground:
   - Shared I2C: `SDA=GPIO8`, `SCL=GPIO9`, 400 kHz, external pull-ups required (typically 4.7 kΩ–10 kΩ to 3.3 V). Verify no 5 V reaches I2C.
   - MPU6050 `0x68`, VL53L0X `0x29`, BMP280 `0x76` (BMP280 has **no humidity channel**; `ENV_DATA` sends `0xFFFF` unavailable). The current firmware still probes the dropped BH1750 at `0x23` for legacy auto-brightness; final hardware has no BH1750 and instead uses the bare LDR on ESP-A `GPIO10` (no auto-brightness).
   - TTP223 OUT → `GPIO16`; 4× bare TCRT5000L → `GPIO39` FL, `GPIO40` FR, `GPIO41` BL, `GPIO42` BR, each with the locked `220 Ω` + `10 kΩ` network.
   - UART1: ESP-A TX/RX ↔ ESP-B RX/TX at `921,600` baud; keep the 1 kΩ series resistors.
5. Servos are optional for the first M3 pass. If connected, use the correct 5 V rail/common ground and watch for unexpected motion during lift/edge/obstacle/link-loss tests. `SERVO_EN` (`GPIO2`) must go low on reflex safety events.
6. Power off before changing wiring. Never connect 9 V PD to the IP2312 charger; use its 5 V input.

## 2. ESP-B sensor checklist

- [ ] Boot log prints the board identity and `SENS` diagnostics about every 5 s; no I2C errors or watchdog resets.
- [ ] MPU6050 reports plausible acceleration at rest (about ±1 g on the mounted vertical axis) and changes when tilted. Record the actual axis/sign so the upright calibration axis can be confirmed.
- [ ] Current-firmware only (BH1750 is dropped for final hardware): BH1750 lux rises when a light is shone on it and falls when covered; legacy auto-brightness follows the documented steps (`<20→25%`, `<100→40%`, `<300→60%`, `<800→80%`, else `100%`). Final hardware instead uses bare LDR on ESP-A `GPIO10` with no auto-brightness; that code migration is pending.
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
- [ ] Local reflex face overrides ESP-A expressions and expires back to the A state; legacy auto-brightness works in `brightness_mode=auto` only for the current firmware (final hardware drops auto-brightness).
- [ ] Disconnect the UART link: ESP-B enters its safe Confused face, clears the reliable outbox, and does not drive servos. Reconnect and confirm recovery.

## 4. ESP-A touch-to-talk and sensor MCP checklist

- [ ] TAP on TTP223 starts/stops chat according to XiaoZhi `ToggleChatState()` for the current state; serial log shows `touch TAP -> ToggleChatState`.
- [ ] Two TAPs inside 350 ms do not double-toggle; a 3-tap stroke does not leave chat unexpectedly toggled. LONG/STROKE alone do not toggle chat.
- [ ] Verify touch gestures and debounce UX on the real device; record any latency or accidental toggles `[VERIFY]`.
- [ ] Ask the AI for the current temperature/pressure/light (or invoke `self.buno.get_sensors` through MCP). The JSON includes plausible `env.temp_c`, `env.pressure_pa`, `light.lux`, latest touch/motion/edge/obstacle values, `age_ms`, and `humidity_available=false`.
- [ ] Confirm the MCP call requests a fresh `ENV_REQ` when connected; a subsequent call/response reflects the new reading. Record cache age if the value is not fresh.
- [ ] `self.buno.link_status` shows `ack_rx`, `nack_rx`, and `events_rx` increasing as reliable ESP-B events arrive.
- [ ] Reliable event flow: ESP-B events are ACKed by ESP-A; if an ACK is withheld, retries use the same sequence with `IS_RETRY` and stop after the configured attempts. Record observed retry timing (150 ms `[VERIFY]`).
- [ ] M1+M2 regression: display still shows faces/status, A expressions still reach ESP-B, and lip-sync still works during TTS.

## 5. Items still marked `[VERIFY]`

- TTP223 active-high/pull behavior and real gesture classification.
- TCRT5000L `LOW = reflection` polarity, resistor values, and FL/FR/BL/BR mapping.
- MPU6050 mount orientation, calibration samples, shake/free-fall/upside-down thresholds.
- Edge debounce, obstacle trigger/clear distances and hysteresis on the actual body.
- Legacy BH1750 auto-brightness thresholds only while the current code remains; dropped for final hardware (bare LDR on ESP-A `GPIO10`, no auto-brightness).
- BMP280 forced-read latency, pressure plausibility, and humidity-unavailable reporting.
- VL53L0X timing/accuracy in the final enclosure.
- Real UART ACK/retry timing and outbox behavior at 921,600 baud.
- Touch-to-talk debounce UX, especially the first taps of a stroke gesture.
- Servo-off safety behavior with the actual servo rail; no servo motion on lift/edge/obstacle/link loss.
- External I2C pull-ups and bus stability with all sensors connected.

## 6. Test report template

Paste this into the session or a follow-up issue after testing:

```
Milestone: M3
Firmware: mind-v0.4.0 (git SHA: __________)  body-v0.4.0 (git SHA: __________)
CI run: __________
Date/time: __________
Boards: ESP-A __________ / ESP-B __________
Power: USB / battery (voltage: ______)   Wi-Fi: connected / offline
Sensors connected: MPU6050 / VL53L0X / BH1750 (legacy only; dropped final) / BMP280 / TTP223 / 4x TCRT5000L
Servos connected: yes / no

Per-checklist result:
  ESP-B sensors: PASS / FAIL / N/A  notes:
  ESP-B reflex: PASS / FAIL / N/A   notes:
  ESP-A touch-to-talk: PASS / FAIL / N/A  notes:
  Sensor MCP/ENV flow: PASS / FAIL / N/A  notes:
  Link ACK/retry/safe state: PASS / FAIL / N/A  notes:

Failures/retries:
Serial log excerpts (both boards; redact Wi-Fi passwords/tokens/API keys):
Observed thresholds/timings:
Overall: PASS / FAIL (do not tag v0.4.0 until PASS and M1+M2/G2 are closed)
```

Keep raw serial logs outside the repository if they contain credentials, Wi-Fi names/passwords, tokens, or API keys.
