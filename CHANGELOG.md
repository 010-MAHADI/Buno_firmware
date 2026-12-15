# Changelog

All notable changes to the Buno project are documented in this file.

## [Unreleased] — Milestone M0 Foundation (2026-12-16)

### Added & Fixed
- Initialized monorepo layout (`AGENTS.md`, `docs/`, `shared/protocol/`, `tools/`, `firmware_mind/`, `firmware_body/`, `server/`, `.github/workflows/`).
- Synchronized all plan files in `Plans/` (`Buno_plan.md`, `prototype_plan_phase_1.md`, `buno-final-goal-plan.md`, `Buno_Coding_Plan.md`) with locked v1.2 pin diagram and v2.2 coding decisions (ESP-IDF `release/v6.1`, direct GPIO servo PWM 15/7/6/5, `DISP_RES` GPIO14, `BMP280`, `INA226` `0x40`, bare `TCRT5000L`, `IP2312` 5V charger, own `xiaozhi-esp32-server` main / `xiaozhi.me` backup).
- Created `shared/protocol/protocol.yaml` and `tools/gen_protocol.py` generating `protocol_gen.h` (for both firmwares) and `tools/buno_protocol.py` with COBS + CRC16-CCITT framing and unit tests (`tools/tests/`).
- Added `tools/laptop_mind.py`, `tools/fake_body.py`, and `tools/flash_helper.md`.
- Set up `firmware_mind/` (XiaoZhi pinned upstream + `buno-mind` board + `main/buno/` MAC guard & protocol module) and `firmware_body/` (`buno-body` M0 self-test firmware with MAC guard & safe boot pin state).
- Set up `server/` minimal Docker template (`xiaozhi-esp32-server`) and `.github/workflows/ci.yml` for dual firmware builds, host tests, secret scanning, and release bundles.
- Fixed `firmware_body` ESP-IDF v6.1 build (`stddef.h`, `esp_app_format`, `esp_driver_spi`, `esp_driver_uart`) and CI `idf.py merge-bin` output path; verified green CI run `49637404108` on `main` (`7fea69a8`).
