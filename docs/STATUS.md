# Buno Project Status

**Current Milestone:** `M0` (Talking Assistant Foundation + Board Self-Test)
**Active Phase:** M0 — CI Builds Green (`7fea69a8`); **waiting on Mahadi's M0 hardware flash & Test Report**
**Last Updated:** 2026-12-16

## Gate Status (G1–G8)

| Gate | Description | Status | Notes |
|---|---|---|---|
| G1 | ESP-A 4-mic capture + DOA ±30° | Pending (M7) | M0 uses 1 front mic (`GPIO 6`) first |
| G2 | A↔B UART1 921,600 link soak + lip-sync | Pending (M1–M4) | `shared/protocol/protocol.yaml` + generator + 7/7 host tests passing |
| G3 | Bangla/English cloud server accuracy ≥85% | Pending (M5) | `server/` Docker minimal config template ready |
| G4 | ESP-A concurrent workload 30 min | Pending (Phase 0a/M6) | — |
| G5 | INA226 power budget measurement | Pending (M8) | — |
| G6 | Mobility ballast walk test (350–400g) | Pending (M9) | — |
| G7 | Charging/Qi/thermal test (IP2312 + dock) | Pending (M10) | — |
| G8 | USB UVC camera enumeration & recognition | Pending (M6) | — |

## Verified in Current Session

- Synchronized `Plans/Buno_plan.md`, `Plans/prototype_plan_phase_1.md`, `Plans/buno-final-goal-plan.md`, and `Plans/Buno_Coding_Plan.md` with locked v1.2 pin diagram (`Buno_Pin_Diagram.md` + `Buno_Pin_Diagram_Visual.pdf`) and v2.2 coding decisions.
- Created `AGENTS.md`, `docs/*`, `shared/protocol/protocol.yaml`, `tools/gen_protocol.py`, `tools/laptop_mind.py`, `tools/fake_body.py`, `tools/flash_helper.md`.
- Embedded `010-MAHADI/Buno_firmware` (`8b51b123bcbc4bd7877f5fcab326fb774bff4f78`, XiaoZhi fork) into `firmware_mind/` via `git subtree` and added `buno-mind` board + `main/buno/board_guard.*`.
- Created standalone M0 `firmware_body/` (`buno-body`) with `board_pins.h`, MAC identity guard, and safe boot pin state (`SERVO_EN` low, `A_RESET` high-Z).
- Host & CI checks passing on commit `7fea69a8` (GitHub Actions run `49637404108`):
  - `Host Tests, Protocol Sync & Secret Scan` — **success**
  - `Build ESP-A (buno-mind)` — **success** (`buno-mind-firmware`, `1,655,866` bytes; `en-US`, wake-word `wn9_hiesp` / `"Hi ESP"`)
  - `Build ESP-B (buno-body)` — **success** (`buno-body-firmware`, `133,878` bytes)
- **Not yet verified on hardware:** Waiting for physical flash, both boards' MAC readout, and `"Hi ESP"` audio smoke test.

## Exact Next Steps (M0 -> M1)

1. Mahadi downloads `buno-mind-firmware` and `buno-body-firmware` from GitHub Actions run `49637404108`.
2. Perform `Plans/Buno_Pin_Diagram.md` first power-on safety checks (`5Vin`–`3V3` multimeter OPEN check, `IN-OUT` & `USB-OTG` pads OPEN).
3. Wire ESP-A M0 bench (`INMP441` front mic + `MAX98357A` + 3W speaker) and flash both boards via their `'COM'` USB-C ports at `0x0`.
4. Submit the M0 Test Report with both boards' factory **MAC addresses** (`BUNO_ROLE=... MAC=...`) and `"Hi ESP"` result.
5. AI locks MAC addresses in `docs/BOARDS.md`, tags `mind-v0.1.0` & `body-v0.0.1`, and begins **Milestone M1** (A↔B UART1 link + ST7789 display bring-up).
