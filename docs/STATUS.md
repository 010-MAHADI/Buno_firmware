# Buno Project Status

**Current Milestone:** `M0` (Repo Setup + Talking Assistant Foundation + Board Self-Test)
**Active Phase:** M0 — Software & CI ready; awaiting CI firmware build and Mahadi's M0 hardware flash + Test Report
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

## Verified in Current Session (Host)

- Synchronized `Plans/Buno_plan.md`, `Plans/prototype_plan_phase_1.md`, `Plans/buno-final-goal-plan.md`, and `Plans/Buno_Coding_Plan.md` with locked v1.2 pin diagram (`Buno_Pin_Diagram.md` + `Buno_Pin_Diagram_Visual.pdf`) and v2.2 coding decisions.
- Created `AGENTS.md`, `docs/*`, `shared/protocol/protocol.yaml`, `tools/gen_protocol.py`, `tools/laptop_mind.py`, `tools/fake_body.py`, `tools/flash_helper.md`.
- Embedded `010-MAHADI/Buno_firmware` (`8b51b123bcbc4bd7877f5fcab326fb774bff4f78`, XiaoZhi fork) into `firmware_mind/` via `git subtree` and added `buno-mind` board + `main/buno/board_guard.*`.
- Created standalone M0 `firmware_body/` (`buno-body`) with `board_pins.h`, MAC identity guard, and safe boot pin state (`SERVO_EN` low, `A_RESET` high-Z).
- Host tests passing:
  - `python tools/gen_protocol.py --check`
  - `python -m unittest discover -s tools/tests -v` (7/7)
  - `python tools/laptop_mind.py --self-test` & `python tools/fake_body.py --self-test`
  - XiaoZhi `BoardMenuTests`, `BoardSelectionTests`, `BoardSourceTests`, `InvalidConfigTests` (23/23) + `scripts/build.py --list-boards` includes `buno-mind`
- **Not yet verified on hardware / ESP-IDF compiler:** ESP-IDF toolchain is not installed locally on this Windows machine; CI workflow `.github/workflows/ci.yml` (`espressif/idf:release-v6.1`) will compile both `buno-mind` and `buno-body` on GitHub Actions once pushed.

## Exact Next Steps (M0 -> M1)

1. Push the monorepo to `git@github.com:010-MAHADI/Buno_firmware.git` (either a new branch first, or replace the bare fork `main` since `firmware_mind/` already contains it).
2. Let GitHub Actions CI build `buno-mind` and `buno-body` (`merged-binary.bin`).
3. Follow `Plans/Buno_Pin_Diagram.md` "প্রথম power-on checklist" (multimeter `5Vin`–`3V3` open check, `IN-OUT` open, `USB-OTG` open until camera test).
4. Wire ESP-A M0 bench (`INMP441` front mic + `MAX98357A` + 3W speaker) and flash both boards via their `'COM'` USB-C ports at `0x0`.
5. Send back your M0 Test Report with both boards' factory **MAC addresses** (from serial boot logs `BUNO_ROLE=... MAC=...`) so we can lock them in `docs/BOARDS.md` and proceed to **Milestone M1** (A↔B UART1 link + ST7789 display bring-up).
