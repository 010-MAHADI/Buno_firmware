# Buno Project Status

**Current Milestone:** `M2` (Expressions + 30 Hz Lip-Sync — Mapped Procedural Faces)
**Active Phase:** M2 CI Green (`40eff9bc`, Actions run `50072421650`); hardware verification for M1+M2 pending (sensors/servo parts not arrived; only 2 ESP32-S3 boards in hand)
**Last Updated:** 2026-12-17

## Gate Status (G1–G8)

| Gate | Description | Status | Notes |
|---|---|---|---|
| G1 | ESP-A 4-mic capture + DOA ±30° | Pending (M7) | M0 uses 1 front mic (`GPIO 6`) first |
| G2 | A↔B UART1 921,600 link soak + lip-sync | Started (M1+M2) | `HELLO`, 5 Hz `HEARTBEAT` + state hash, `PING/PONG`, `STATE_SYNC`, 1.5s safe state, `B_RESET`/`A_RESET`; M2 adds `EXPR_SET`/`GAZE_SET`/`BRIGHTNESS`/`SPEAKING_STATE` and 30 Hz `MOUTH_LEVEL` with 100 ms stale-drop |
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

- **M2 (CI Green — run `50072421650`, commit `40eff9bc`):**
  - `Host Tests, Protocol Sync & Secret Scan` — **success** (protocol sync, 13 host tests, XiaoZhi script tests, `laptop_mind` + `fake_body` self-tests, secret scan)
  - `Build ESP-A (buno-mind)` — **success** (artifact `buno-mind-firmware`, ~1.6 MB)
  - `Build ESP-B (buno-body)` — **success** (artifact `buno-body-firmware`, ~183 KB)
  - `shared/protocol/protocol.yaml` + `tools/gen_protocol.py`: Added `mouth_level_hz: 30`, `mouth_stale_ms: 100`, `expr_base` (21 IDs: `NEUTRAL`..`OFFLINE`), `expr_modifier` (`NONE=0`, `TALKING=1`), `*_COUNT` enum sentinels, and generated `BUNO_MOUTH_LEVEL_HZ` / `BUNO_MOUTH_STALE_MS` + Python `MOUTH_LEVEL_HZ` / `MOUTH_STALE_MS`.
  - `firmware_mind/` (`buno-mind` `0.3.0`): Added `buno/emotion_map.*` (21 primary XiaoZhi emotions + 10 extra UI/network names -> Buno base/intensity), `buno/link_display.*` (`Display` subclass mapping status/emotion/power-save to `EXPR_SET`/`SPEAKING_STATE`/`BRIGHTNESS`, preserving device-state faces), `buno/buno_audio_codec.*` (RMS PCM mouth level 0..100 in `OutputData`), and extended `buno/link.*` to a 30 Hz TX loop (edge-triggered `SPEAKING_STATE`, 30 Hz `MOUTH_LEVEL` with 100 ms audio freshness, 5 Hz `HEARTBEAT`, 1 Hz `EXPR_SET` repeat, 5 s `PING`, 10 s `HELLO` retry) plus `self.buno.set_expression` / `self.buno.set_brightness` MCP tools. No upstream XiaoZhi files modified (`docs/PATCHES.md` unchanged).
  - `firmware_body/` (`buno-body` `0.3.0`): Added `expression.h/.c` (21 clean-room procedural presets, intensity scaling, deterministic idle blink/saccade, lip-sync frame validation + 100 ms staleness), rewrote `display.c` into vector renderer v1 (12 eye shapes, brows, 11 mouth types, talking mouth from `MOUTH_LEVEL`, accents, link status bar), and hardened `link.c` validation/clamping (`EXPR_SET`, `STATE_SYNC` keeps old expr on invalid, gaze `[-10,10]`, brightness `[0,100]`, `SPEAKING_STATE`/mouth reset on transitions and safe state, `buno_link_get_mouth_level`).
  - Host tooling/tests: `tools/laptop_mind.py` and `tools/fake_body.py` extended with M2 builders, `BodySim` state/lip-sync model, and self-tests; added `tools/tests/test_m2_host.py` and `tools/tests/test_m2_logic.py` (compiles real `emotion_map.cc` / `expression.c` into C/C++ harnesses; locally on this Windows PC the compiled binaries are blocked by App Control `WinError 4551` after successful compilation, so those 2 tests self-skip locally while CI Ubuntu executes them for real).

## Hardware Verification Still Needed (M1 + M2)

- Flash latest `buno-mind-firmware` and `buno-body-firmware` from run `50072421650` (via `'COM'`, merged bin at `0x0`; `CONFIG_BUNO_ALLOW_ANY_BOARD=y` still enabled).
- M1: ST7789 color bars, blinking eyes, link status bar green (`LINK OK`), disconnect/reconnect and reset behavior.
- M2: all 21 expressions visually readable on the 240×240 panel; emotion changes from XiaoZhi server reflected on ESP-B; `MOUTH_LEVEL` lip-sync moves the mouth during TTS and closes within ≤100 ms on stop/stale; gaze and brightness (`SetPowerSaveMode` dims to 10%) verified; UART link soak with 30 Hz mouth frames.

## Exact Next Steps

1. Benchmark M1+M2 hardware when ready (display + UART link only needs the two ESP32-S3 boards; mics/speaker still pending).
2. Part 2: run local PC `xiaozhi-esp32-server` (Bangla + English, Gemini default / GPT switchable, Whisper/Gemini ASR for Bangla) and report latency/errors; currently blocked by no Docker/WSL2 and missing local API keys (`server/.env` absent).
3. Part 3: generate 3–4 Bangla + English TTS voice sample pairs (English male/not female, pitch raised without speed-up) for Mahadi to pick; final voice not locked yet.
