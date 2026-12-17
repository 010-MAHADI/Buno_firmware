# Buno Project Status

**Current Milestone:** `M2` (Expressions + 30 Hz Lip-Sync — Mapped Procedural Faces)
**Active Phase:** M2 CI Green (`40eff9bc`, Actions run `50072421650`); Part 2 server config renderer + Part 3 voice samples added. M1+M2 hardware verification pending (sensors/servo parts not arrived; only 2 ESP32-S3 boards in hand). Local server cloud E2E still blocked (no Docker/WSL2, no local API keys).
**Last Updated:** 2026-12-17

## Gate Status (G1–G8)

| Gate | Description | Status | Notes |
|---|---|---|---|
| G1 | ESP-A 4-mic capture + DOA ±30° | Pending (M7) | M0 uses 1 front mic (`GPIO 6`) first |
| G2 | A↔B UART1 921,600 link soak + lip-sync | Started (M1+M2) | `HELLO`, 5 Hz `HEARTBEAT` + state hash, `PING/PONG`, `STATE_SYNC`, 1.5s safe state, `B_RESET`/`A_RESET`; M2 adds `EXPR_SET`/`GAZE_SET`/`BRIGHTNESS`/`SPEAKING_STATE` and 30 Hz `MOUTH_LEVEL` with 100 ms stale-drop |
| G3 | Bangla/English cloud server accuracy ≥85% | Pending (M5) | `server/render_config.py` + safe `.env`/override template ready and tested; live local Bangla+English E2E not run yet (blocked by no Docker/WSL2 + no real API keys) |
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

- **Part 2 (Server config tooling — CI Green, run `50076003588`, commit `90735cbe`):**
  - Reworked `server/.env.example` (real-key placeholders, `BUNO_LLM=GeminiLLM` default / `OpenAILLM` GPT switch, model overrides, optional Groq key, EdgeTTS voice/pitch/rate/volume starting defaults) and `server/config/.config.yaml.example` into a safe `${VAR}` template matching upstream `xiaozhi-esp32-server` schema: `OpenaiASR` (Whisper, never SenseVoice/FunASR) + optional `GroqASR`, `GeminiLLM` (type `gemini`, default) / `OpenAILLM` (type `openai`), `GeminiVLLM` (cloud vision), `SileroVAD`, `EdgeTTS`, `nomem`, `function_call`, Buno prompt, `ws://${PC_LAN_IP}:8000/xiaozhi/v1/`, `timezone_offset: +6`.
  - Added `server/render_config.py`: parses simple `KEY=VALUE` `.env`, rejects missing/`your_` placeholder required keys, validates `BUNO_LLM`, auto-detects LAN IP (override `PC_LAN_IP`), substitutes `${VAR}`/`${VAR:-default}` with unresolved-placeholder check, writes gitignored `server/data/.config.yaml`, prints redacted summary. Upstream does NOT expand env vars in YAML (verified in upstream `config_loader.py`), so rendering before `docker compose up -d` is required.
  - Updated `server/docker-compose.yml` (removed misleading env-var key injection; mounts `./data`), `server/README.md` (Docker flow, `.env`→render→compose, source fallback, Gemini/GPT switch, Whisper/Groq Bangla ASR, EdgeTTS pitch independence, current blockers), `.gitignore` (`server/xiaozhi-esp32-server/`, `server/tmp/`, `server/.venv*/`).
  - Added `tools/tests/test_server_config.py` (11 tests): `.env` parsing/quotes/export, required and placeholder key rejection, invalid LLM rejection, Gemini default render, GPT switch render, placeholder-default substitution, selected-module provider blocks exist with correct upstream names/types, redacted end-to-end `main()` render + optional PyYAML parse. Local run: 24 tests OK, 2 skipped (Windows App Control blocks the compiled M2 harness binaries; CI Linux runs them). Rendered template was also merged against upstream `config.yaml` in a temp venv with PyYAML: all selected modules resolve to defined provider blocks with correct types.
  - **Live local server E2E (Bangla + English mic+speaker, latency/errors) NOT YET RUN:** this PC has no Docker, no WSL2, no admin elevation to enable them, and no real `GEMINI_API_KEY`/`OPENAI_API_KEY` exists in env or `server/.env`. No cloud latency/accuracy numbers are claimed. `server/data/.config.yaml` was not created with real keys.

- **Part 3 (Voice samples — CI Green, run `50078643976`, commit `57cef0eb`):**
  - Generated 4 candidate Bangla + English pairs with EdgeTTS into `docs/voice_samples/` (`cand1_clear`, `cand2_cute`, `cand3_bright`, `cand4_multiling`: 8 clips) + 4 pitch-check clips + `docs/voice_samples/README.md` table. All English voices are male (`en-US-BrianNeural`, `en-US-AndrewNeural`, `en-US-BrianMultilingualNeural`); Bangla voices are male (`bn-BD-PradeepNeural`, `bn-IN-BashkarNeural`). Final voice NOT locked.
  - Pitch independence verified by decoding MP3s with `ffmpeg` (mono 24 kHz PCM): `+0Hz` vs `+20Hz` at `rate=+0%` kept duration identical (English 4.152 s vs 4.152 s; Bangla 6.504 s vs 6.504 s) while spectral centroid rose (EN 1396→1547 Hz; BN 1023→1051 Hz), proving pitch raise does not speed up speech.
  - EdgeTTS service intermittently closed connections (WebSocket 1006) during generation; retried until complete, all 12 committed MP3s are non-truncated (sizes verified).

## Hardware Verification Still Needed (M1 + M2)

- Flash latest `buno-mind-firmware` and `buno-body-firmware` from run `50072421650` (via `'COM'`, merged bin at `0x0`; `CONFIG_BUNO_ALLOW_ANY_BOARD=y` still enabled).
- M1: ST7789 color bars, blinking eyes, link status bar green (`LINK OK`), disconnect/reconnect and reset behavior.
- M2: all 21 expressions visually readable on the 240×240 panel; emotion changes from XiaoZhi server reflected on ESP-B; `MOUTH_LEVEL` lip-sync moves the mouth during TTS and closes within ≤100 ms on stop/stale; gaze and brightness (`SetPowerSaveMode` dims to 10%) verified; UART link soak with 30 Hz mouth frames.

## Exact Next Steps

1. Benchmark M1+M2 hardware when ready (display + UART link only needs the two ESP32-S3 boards; mics/speaker still pending).
2. Part 2 live E2E (Mahadi, with real keys): copy `server/.env.example` → `server/.env`, put real `GEMINI_API_KEY`/`OPENAI_API_KEY`, run `python server/render_config.py`, then `cd server && docker compose up -d` (Docker Desktop + WSL2 must be installed first). Run Bangla + English conversations via PC/phone mic+speaker, record latency/errors; switch `BUNO_LLM=OpenAILLM` and re-render to test GPT.
3. Part 3: listen to `docs/voice_samples/cand1..4_{bn,en}.mp3` and choose a favorite (and optional pitch/rate tweak); then we set `EDGE_VOICE`/`EDGE_PITCH`/`EDGE_RATE` and wire the chosen English voice for per-language TTS.
