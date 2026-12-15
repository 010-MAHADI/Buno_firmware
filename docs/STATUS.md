# Buno Project Status

**Current Milestone:** `M0` (Repo Setup + Talking Assistant Foundation + Board Self-Test)
**Active Phase:** M0 (software foundation ready; waiting for CI build / hardware flash & Mahadi's M0 Test Report)
**Last Updated:** 2026-12-16

## Gate Status (G1–G8)

| Gate | Description | Status | Notes |
|---|---|---|---|
| G1 | ESP-A 4-mic capture + DOA ±30° | Pending (M7) | M0 uses 1 front mic first |
| G2 | A↔B UART1 921,600 link soak + lip-sync | Pending (M1–M4) | Protocol schema & host tests ready |
| G3 | Bangla/English cloud server accuracy ≥85% | Pending (M5) | Own `xiaozhi-esp32-server` config ready |
| G4 | ESP-A concurrent workload 30 min | Pending (Phase 0a/M6) | — |
| G5 | INA226 power budget measurement | Pending (M8) | — |
| G6 | Mobility ballast walk test (350–400g) | Pending (M9) | — |
| G7 | Charging/Qi/thermal test (IP2312 + dock) | Pending (M10) | — |
| G8 | USB UVC camera enumeration & recognition | Pending (M6) | — |

## Milestone Progress

- [x] Sync all `Plans/*.md` files with locked v1.2 pin diagram & v2.2 coding plan
- [x] Create `AGENTS.md`, `docs/`, `shared/protocol/protocol.yaml`, `tools/gen_protocol.py` + host tests
- [ ] Verify CI firmware builds (`buno-mind` & `buno-body`) on GitHub Actions
- [ ] Mahadi flashes M0 to ESP-A (`COM` port) and ESP-B (`COM` port) and reports both MAC addresses for `docs/BOARDS.md`
- [ ] M0 hardware verification ("Hi ESP" test on ESP-A + role/MAC self-test on ESP-B)
