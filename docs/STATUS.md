# Buno Project Status

**Current Milestone:** `M1` (Two Boards Talk — UART1 Link + ST7789 Display Bring-Up)
**Active Phase:** M1 CI Green (`24003b93`, Actions run `50045667660`); ready for M0+M1 hardware test when Mahadi is ready, or M2 software work
**Last Updated:** 2026-12-17

## Gate Status (G1–G8)

| Gate | Description | Status | Notes |
|---|---|---|---|
| G1 | ESP-A 4-mic capture + DOA ±30° | Pending (M7) | M0 uses 1 front mic (`GPIO 6`) first |
| G2 | A↔B UART1 921,600 link soak + lip-sync | Started (M1) | `HELLO`, 5 Hz `HEARTBEAT` + state hash, `PING/PONG`, `STATE_SYNC`, 1.5s safe state, `B_RESET`/`A_RESET` implemented |
| G3 | Bangla/English cloud server accuracy ≥85% | Pending (M5) | `server/` Docker minimal config template ready |
| G4 | ESP-A concurrent workload 30 min | Pending (Phase 0a/M6) | — |
| G5 | INA226 power budget measurement | Pending (M8) | — |
| G6 | Mobility ballast walk test (350–400g) | Pending (M9) | — |
| G7 | Charging/Qi/thermal test (IP2312 + dock) | Pending (M10) | — |
| G8 | USB UVC camera enumeration & recognition | Pending (M6) | — |

## Milestone Progress

- **M0 (Foundation):** Software & CI green (`49637404108`). Physical flash/audio test & strict MAC lock (`docs/BOARDS.md`) deferred by Mahadi (`CONFIG_BUNO_ALLOW_ANY_BOARD=y` kept enabled for now).
- **M1 (CI Green — run `50045667660`, commit `24003b93`):**
  - `Host Tests, Protocol Sync & Secret Scan` — **success**
  - `Build ESP-A (buno-mind)` — **success** (`buno-mind-firmware`, `1,671,757` bytes)
  - `Build ESP-B (buno-body)` — **success** (`buno-body-firmware`, `183,604` bytes)
  - `tools/gen_protocol.py` + `protocol_gen.h`: Added shared `buno_frame_encode_with_scratch()` / `buno_frame_decode_with_scratch()` (COBS + CRC16-CCITT, stack-safe for `-Werror=frame-larger-than=1536`).
  - `firmware_body/` (`buno-body` `0.2.0`): Added clean-room ST7789 240×240 SPI2 display driver (`DISP_RES=GPIO14`, `DISP_BL=GPIO21` LEDC PWM, boot color bars, autonomous blinking vector face + link status bar) and UART1 link server (`HELLO`, 5 Hz `HEARTBEAT`, `PING/PONG`, `STATE_SYNC`, 1.5s safe state, `A_RESET` GPIO4).
  - `firmware_mind/` (`buno-mind` `0.2.0`): Added `main/buno/link.*` UART1 client (`HELLO`, 5 Hz `HEARTBEAT`, 1 Hz `EXPR_SET` repeat, `STATE_SYNC` on hash mismatch, 5s `PING/PONG`, 3s warn/retry, 10s `B_RESET` GPIO2, plus `self.buno.link_status`, `self.buno.reset_body`, `self.buno.set_gaze` MCP tools).

## Exact Next Steps (M1 Hardware Test -> M2)

1. Confirm Buno CI (`host-tests`, `build-mind`, `build-body`) passes on `main`.
2. When ready to bench-test M0+M1 together, download `buno-mind-firmware` and `buno-body-firmware` from the latest green CI run and flash via `'COM'` at `0x0`.
3. Wire ST7789 display to ESP-B and UART1 cross-link (`TX17 ↔ RX18` with `1kΩ` series resistors, `B_RESET` `A.GPIO2 → B.RST`, `A_RESET` `B.GPIO4 → A.RST`, common GND).
4. Verify boot color bars + blinking eyes + green link bar (`LINK OK`), test disconnecting/resetting one board (`NO LINK` / safe state), and report back when ready for **Milestone M2** (expression mapping & `MOUTH_LEVEL` lip-sync).
