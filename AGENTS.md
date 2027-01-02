# AGENTS.md — Buno Project AI Agent Instructions

This repository builds **Buno**, a dual-ESP32-S3 smart desktop companion robot (`ESP-A "Mind"` + `ESP-B "Body"`).
Every AI agent (Antigravity, Codex, Claude Code, etc.) working in this repository **MUST** read and obey these instructions before modifying any file or running any build.

---

## 1. Mandatory Session Startup Protocol ("Understand First, Then Act")

Before planning, editing, or running commands, **read and cross-check** these files:
1. `Plans/Buno_Coding_Plan.md` (authoritative coding & milestone plan — currently v2.4, 2026-12-31)
2. `Plans/Buno_Pin_Diagram.md` (authoritative wiring & pin text map — currently v1.4, 2026-12-31)
3. `Plans/Buno_Pin_Diagram_Visual.pdf` (visual pin diagram — still v1.2 and manual regeneration pending; must match `Buno_Pin_Diagram.md` and `Buno_Coding_Plan.md`)
4. `Plans/Buno_plan.md`, `Plans/prototype_plan_phase_1.md`, `Plans/buno-final-goal-plan.md` (product & final architecture specs)
5. `docs/STATUS.md` (current milestone, blockers, last verified commit/tag)
6. `docs/DECISIONS.md` & `docs/BOARDS.md` (locked hardware/software decisions & board MAC addresses)

**Pre-action verification commands / checks:**
- Check current state: `git status` and read `docs/STATUS.md`.
- Check installed ESP32 skills in `.agents/skills/` (`esp32-firmware-engineer` and `esp32-development`) before doing ESP-IDF or hardware bring-up work.
- Never guess APIs, pin numbers, `sdkconfig` options, or hardware behavior. Inspect actual files and official docs/repos first.

---

## 2. Non-Negotiable Engineering Rules

1. **One Milestone at a Time (M0 -> M10) & Gate Discipline (G1–G8):**
   - Follow the exact milestone table in `Plans/Buno_Coding_Plan.md` §9.
   - Make small, clean, reviewable commits per milestone.
   - Do **not** skip ahead past an unpassed Gate (`G1`–`G8`) or unverified hardware test report.
   - Do **not** claim hardware behavior works from host compilation alone; give Mahadi clear step-by-step test instructions using the Test Report format in `Plans/Buno_Coding_Plan.md` §2.

2. **Three-File Pin Lock Rule:**
   - Pins across `Plans/Buno_Pin_Diagram.md`, `Plans/Buno_Pin_Diagram_Visual.pdf`, `Plans/Buno_Coding_Plan.md` (§5.1 / §6.1), `firmware_mind/main/boards/buno-mind/config.h`, and `firmware_body/main/board_pins.h` **MUST stay 100% identical**.
   - Never change a GPIO in code without updating all pin plan files together (and flag `Buno_Pin_Diagram_Visual.pdf` if manual PDF regeneration is needed).
   - Never use forbidden pins: `GPIO 0` (BOOT), `3/45/46` (strapping), `35/36/37` (octal PSRAM), `43/44` (UART0 COM console), `48` (RGB LED).
   - Remember locked v1.4/v2.4 hardware decisions (2026-12-31): no PCA9685 (4 servos direct LEDC PWM on ESP-B `GPIO 15, 7, 6, 5`), `DISP_RES = GPIO 14`, `BMP280` (`0x76`), `INA226` (`0x40`), 4x bare `TCRT5000L` (`220 ohm` + `10k ohm` each), no buzzer, no MQ-2, camera directly in ESP-A `'USB'` Type-C port (`USB-OTG` pad closed, powered via `'COM'`, USB UVC only — DVP fallback dropped), `IP2312` 5V charger (never 9V PD; coil/skateboard dock is normal charging, USB-C backup/fast, exact Qi module unconfirmed), two INMP441 mics on ESP-A left `GPIO6`/I2S0 and right `GPIO15`/I2S1 (GPIO6 is NOT free and NOT the LDR pin; `GPIO16` stays `AMP_SD`), bare LDR on ESP-A `GPIO10` ADC node implemented 2027-01-02 with filtering/hysteresis/startle/dark/idle soft-sleep logic (`firmware_mind/main/buno/light_logic.h` named constants; raw/filtered serial logs; real-room calibration pending hardware), BH1750/auto-brightness code removed (no `LIGHT` protocol message; `BRIGHTNESS` value-only; soft sleep via `SLEEP_CMD`/`STATE_SYNC.sleep_mode`), final display bare 2.01" `240x296` ST7789P3 landscape behind black acrylic (240x240 bench module is prototype only; display driver migration pending; FPC details still `[VERIFY]`), ESP-B `GPIO1` reserved for headset sense (design unconfirmed, never LDR), final body uses stacked custom PCB (main PCB target `64x57 mm`, max `65x58 mm`, corners `R>=4 mm`; Emo-size depth `64.81 mm`, height `65.6 mm`, width `72 mm`) with mandatory bulk+decoupling capacitors on both ESP rails, servo rail and amp. Light behaviour: sudden light/dark = scared/startled + small sound + limb movement (15 s cooldown); prolonged dark = yawn, sleepy slow-blink, gradual sleep (~3 min / ~5 min); idle 12 min (10–15 min window) no talk/activity = display off + IMU/ToF/BMP280 quiet (touch/drop direct reads stay live); wake by `"Buno"` or top touch even in dark; soft sleep, not deep sleep. Expression + matching sound together; `sound_id` is append-only and never renumbered. Wake word is the implemented single English MultiNet phrase `"buno"` (`mn6_en`, threshold 20) with `"Hi ESP"` fallback; hardware acoustic verification remains pending. Voice uses only the four locked reference files (`docs/voice_samples/reference/`), `clone_test/` was rejected Dec 27, approval withheld, EdgeTTS Bengali audio blocked (service/IP route); never delete the references or voice README. Own-server setup is easiest UI with no Docker requirement for Mahadi; smart home is wanted later with route unchosen (Home Assistant proposed). M5 is not closed (`CUSTOM`/`OFFICIAL` switch exists; auto-fallback/auto-return decided but NOT implemented); M6 deferred; M7 CI-green, hardware/G1 pending; M8 battery, M9 walking, M10 final.

3. **Board Separation & Identity Guard:**
   - `firmware_mind/` -> **ESP-A "Mind"** ONLY (`buno-mind`, XiaoZhi fork + `main/buno/`, Wi-Fi + audio + camera + mood).
   - `firmware_body/` -> **ESP-B "Body"** ONLY (`buno-body`, standalone ESP-IDF v6.x, display + sensors + reflex + servo + power; **NO Wi-Fi/BT compiled**).
   - `server/`, `tools/`, `shared/`, `docs/` -> Host/PC/VPS only; never flashed to boards.
   - Both firmwares enforce the **MAC Board Identity Guard** (`docs/BOARDS.md`): if the chip MAC does not match the expected board (when configured), print `"WRONG BOARD"` and halt without driving any peripheral pins (override only with explicit dev option `CONFIG_BUNO_ALLOW_ANY_BOARD=y`). MAC readout and strict-guard verification are still pending (Mahadi verified informal Dec 27 hardware checks: A↔B communication, display face/animation long run with no ESP restart, server communication; formal gates/soak and mic/speaker conversation remain pending).

4. **Protocol-First Rule (`shared/protocol/protocol.yaml`):**
   - `shared/protocol/protocol.yaml` is the **single source of truth** for the ESP-A <-> ESP-B UART1 (`921,600` baud, COBS + CRC16-CCITT) protocol.
   - Never hand-edit `protocol_gen.h` or `tools/buno_protocol.py`. Always edit `shared/protocol/protocol.yaml` and run `python tools/gen_protocol.py` + `python -m unittest discover -s tools/tests`.
   - No audio ever travels over the A <-> B UART link.

5. **Upstream XiaoZhi Protection Rule:**
   - `firmware_mind/` embeds `78/xiaozhi-esp32` pinned to a known tag/commit documented in `docs/UPSTREAM_PIN.md`.
   - Put all Buno-specific code inside `firmware_mind/main/boards/buno-mind/` and `firmware_mind/main/buno/`.
   - **Never** modify upstream XiaoZhi files directly unless required and explicitly recorded in `docs/PATCHES.md`.
   - Never overwrite an existing XiaoZhi board config; `buno-mind` must keep its unique board type `"buno-mind"` for safe OTA.
   - ESP-IDF target version is **`release/v6.1`** (ESP-IDF >= 6.0.1 for both boards).

6. **License & Clean-Room Rule:**
   - **NEVER copy GPL code** (e.g., ESP32_Faces, StackChan SCServo GPL-3.0). Study concepts only; write clean-room MIT/Apache-compatible code for `firmware_body/` (renderer, gait, drivers).
   - Verify and log every new third-party dependency in `docs/LICENSES.md` before adding it.

7. **Secrets & Privacy Rule:**
   - **NEVER** commit, hardcode, or log API keys, Wi-Fi passwords, device tokens, or `.env` files.
   - Secrets belong only in `.env` (gitignored), GitHub Secrets, or device NVS.
   - Maintain CI secret scanning on every push/PR.

8. **Session Close & Verification Checklist:**
   - Run all relevant host tests (`tools/tests`), protocol generator checks, and lint/build checks before ending a coding session.
   - Update `docs/STATUS.md` and `CHANGELOG.md` with what changed, what was verified, and exact next steps for Mahadi or the next session.
