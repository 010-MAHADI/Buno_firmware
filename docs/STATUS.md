# Buno Project Status

**Current Milestone:** `M3` (Sensors + Reflex — in progress, first subtask started; M1+M2 hardware verification still pending)
**Active Phase:** M3 coding started with Mahadi's go-ahead while M1+M2 hardware verification and G2 soak remain pending. M3 subtask 1 (ESP-B `sensors` drivers + pure math/tests, managed `pkolt/vl53l0x` v1.0.0) is CI green on `main` (commit `15a0649`, Actions run `50602838869`; docs update run `50603841027` green). M3 subtask 2 (ESP-B `reflex` FSM, reliable event outbox, link events/ACK/ENV, display override/auto-brightness) is committed and awaiting CI verification. G3 is not passed.
**Last Updated:** 2026-12-20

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

- **M3 (in progress — started 2026-12-20 with Mahadi's go-ahead):**
  - M1 + M2 hardware verification and G2 soak are still pending; M3 software/CI work does not replace them.
  - **M3 subtask 1 (Sensors, ESP-B - CI Green, run `50602838869`, commit `15a0649`):** Added `firmware_body/main/sensors.h/.c` + `sensor_math.h/.c`: shared 400 kHz I2C bus (`SDA=GPIO8`, `SCL=GPIO9`, external pull-ups required), MPU6050 (`0x68`, ±2g, 100 Hz), BH1750 (`0x23`, 1 Hz), BMP280 (`0x76`, temp+pressure forced mode, 2 s refresh; humidity absent/`0xFFFF`), VL53L0X (`0x29`, ~20 Hz single-shot via managed `pkolt/vl53l0x` v1.0.0, logged in `docs/LICENSES.md`), TTP223 (`GPIO16`, active-high `[VERIFY]`), 4× bare TCRT5000L drop sensors (`GPIO39–42`, LOW = reflection `[VERIFY]`). Added `tools/tests/test_m3_logic.py` host harness for conversions/compensation and 5 s `SENS` diagnostics log in `app_main.c`. CI: host tests/protocol/secret scan + ESP-A + ESP-B builds all passed. Hardware polarity/timing/wiring `[VERIFY]` items remain for the M3 Test Report.
  - **M3 subtask 2 (Reflex + link events, ESP-B - CI pending):** Added pure `reflex_logic.h/.c` 5 ms FSM and host harness `tools/tests/test_m3_reflex.py` (touch debounce, TAP/LONG/STROKE, lift/set-down/freefall/upside-down, shake annoyed/angry, edge debounce, obstacle hysteresis, auto brightness, override expiry). Added `reflex.h/.c` task (`GPIO16` touch, drop mask, cached IMU/ToF) driving local faces: tap Happy+chirp; long/stroke Love+purr; lifted Thinking + servo off; set-down Joy; freefall Shocked+startled+servo off; upside-down Confused+put-me-down sound; shake Angry 1/3; edge (partial drop loss, 2 samples/≤~10 ms) Surprised+servo off; obstacle ≤150 mm (clear >180 mm, 4 samples) Thinking+servo off; safe link-lost face Confused. Added `shared/protocol/protocol.yaml` append-only `sound_id` enum (`HAPPY_CHIRP=1`, `PURR_LOVE=2`, `PUT_ME_DOWN=3`, `STARTLED=4`, `ANNOYED=5`, `RELIEVED=6`, `CURIOUS=7`) + regenerated C/Python. Added pure `link_outbox.h/.c` (capacity 8, 16-byte payload, 3 retries every 150 ms with `ACK_REQ` then `ACK_REQ|IS_RETRY`, ACK/NACK removal, drop stats) and link APIs `EVT_TOUCH/MOTION/EDGE/OBSTACLE` (reliable), `SOUND_REQ` (fire-and-forget), `ACK/NACK`, `ENV_REQ` forced BMP280 read (15 ms) -> `ENV_DATA`, periodic `LIGHT` 1 s and `ENV_DATA` 2 s while connected (humidity `0xFFFF`), 200 ms heartbeat, outbox clear on safe state. Display task now applies local override > link-lost safe face > A state and BH1750 auto-brightness when `brightness_mode=auto`. `[VERIFY]` hardware behavior: TTP223 active-high, drop polarity, calibrated IMU axis, touch/shake/edge/obstacle thresholds, and real UART ACK/retry timing; M1+M2/M3 hardware tests and G2 soak still pending. CI result for this commit is recorded after push.

- **Part 2 (Server config tooling — CI Green, run `50076003588`, commit `90735cbe`):**
  - Reworked `server/.env.example` (real-key placeholders, `BUNO_LLM=GeminiLLM` default / `OpenAILLM` GPT switch, model overrides, optional Groq key, EdgeTTS voice/pitch/rate/volume starting defaults) and `server/config/.config.yaml.example` into a safe `${VAR}` template matching upstream `xiaozhi-esp32-server` schema: `OpenaiASR` (Whisper, never SenseVoice/FunASR) + optional `GroqASR`, `GeminiLLM` (type `gemini`, default) / `OpenAILLM` (type `openai`), `GeminiVLLM` (cloud vision), `SileroVAD`, `EdgeTTS`, `nomem`, `function_call`, Buno prompt, `ws://${PC_LAN_IP}:8000/xiaozhi/v1/`, `timezone_offset: +6`.
  - Added `server/render_config.py`: parses simple `KEY=VALUE` `.env`, rejects missing/`your_` placeholder required keys, validates `BUNO_LLM`, auto-detects LAN IP (override `PC_LAN_IP`), substitutes `${VAR}`/`${VAR:-default}` with unresolved-placeholder check, writes gitignored `server/data/.config.yaml`, prints redacted summary. Upstream does NOT expand env vars in YAML (verified in upstream `config_loader.py`), so rendering before `docker compose up -d` is required.
  - Updated `server/docker-compose.yml` (removed misleading env-var key injection; mounts `./data`), `server/README.md` (Docker flow, `.env`→render→compose, source fallback, Gemini/GPT switch, Whisper/Groq Bangla ASR, EdgeTTS pitch independence, current blockers), `.gitignore` (`server/xiaozhi-esp32-server/`, `server/tmp/`, `server/.venv*/`).
  - Added `tools/tests/test_server_config.py` (11 tests): `.env` parsing/quotes/export, required and placeholder key rejection, invalid LLM rejection, Gemini default render, GPT switch render, placeholder-default substitution, selected-module provider blocks exist with correct upstream names/types, redacted end-to-end `main()` render + optional PyYAML parse. Local run: 24 tests OK, 2 skipped (Windows App Control blocks the compiled M2 harness binaries; CI Linux runs them). Rendered template was also merged against upstream `config.yaml` in a temp venv with PyYAML: all selected modules resolve to defined provider blocks with correct types.
  - **Windows source-server prerequisites (2026-12-18):** Installed Xiph `opus.dll` at `F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server\.venv\Scripts\opus.dll` from the PyOgg 0.6.14a1 Windows wheel; installed `imageio-ffmpeg` 0.8.2 and staged FFmpeg at `F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server\.venv\Scripts\ffmpeg.exe`. Both wheel/binary hashes are recorded in `docs/LICENSES.md`. `import opuslib_next` and upstream `check_ffmpeg_installed()` both pass. No DLL or token is in the repository.
  - **Windows server startup fixed (2026-12-18):** the Gemini SDK's native `grpcio`/`cygrpc` import was blocked by Smart App Control. Rendered `BUNO_LLM=GeminiOpenAILLM`, which uses the existing XiaoZhi OpenAI-compatible provider with Google's Gemini REST endpoint and `GEMINI_API_KEY`/`GEMINI_MODEL`. A 17-test renderer suite passed, the provider initialized with `grpc_imported=False`, and the F-drive source server stayed alive for verification. Ports `8000` and `8003` listened on `0.0.0.0`; the logged address is `ws://192.168.1.102:8000/xiaozhi/v1/`. No Smart App Control policy was changed or bypassed. Live mic/speaker and cloud accuracy/latency testing remain pending.

- **ESP-A PC-server address (2026-12-18):** `firmware_mind/main/boards/buno-mind/config.json` is the single firmware source for `CONFIG_OTA_URL=http://192.168.1.102:8003/xiaozhi/ota/`. XiaoZhi receives and saves `websocket.url` from that OTA response; the PC server is configured to return `ws://192.168.1.102:8000/xiaozhi/v1/`. An existing non-empty OTA URL saved in device NVS takes precedence over the compiled default. CI run `50137839426` for commit `1d48c897` passed host tests and both ESP-A/ESP-B builds; artifact `buno-mind-firmware` contains `merged-binary.bin`. Physical flash verification is pending.

- **Part 3 (Voice samples — CI Green, run `50078643976`, commit `57cef0eb`):**
  - Generated 4 candidate Bangla + English pairs with EdgeTTS into `docs/voice_samples/` (`cand1_clear`, `cand2_cute`, `cand3_bright`, `cand4_multiling`: 8 clips) + 4 pitch-check clips + `docs/voice_samples/README.md` table. All English voices are male (`en-US-BrianNeural`, `en-US-AndrewNeural`, `en-US-BrianMultilingualNeural`); Bangla voices are male (`bn-BD-PradeepNeural`, `bn-IN-BashkarNeural`). Final voice NOT locked.
  - Pitch independence verified by decoding MP3s with `ffmpeg` (mono 24 kHz PCM): `+0Hz` vs `+20Hz` at `rate=+0%` kept duration identical (English 4.152 s vs 4.152 s; Bangla 6.504 s vs 6.504 s) while spectral centroid rose (EN 1396→1547 Hz; BN 1023→1051 Hz), proving pitch raise does not speed up speech.
  - EdgeTTS service intermittently closed connections (WebSocket 1006) during generation; retried until complete, all 12 committed MP3s are non-truncated (sizes verified).

- **Part 4 (Four-reference voice provider — updated 2026-12-18, G3 pending):**
  - Only four approved immutable voice sources are allowed: English main `docs/voice_samples/reference/Buno_EMO_English_v1.mp3`, Bangla main `docs/voice_samples/reference/Buno Bangla main voice.mp3`, English secondary `docs/voice_samples/reference/Buno_voice_2_English.mp3`, and Bangla secondary `docs/voice_samples/reference/Buno Bangla secondary.mp3`. Do not modify, delete, or add reference files without Mahadi's approval.
  - `BUNO_VOICE=main|secondary` selects its English+Bangla reference pair. OpenVoice conversion is mandatory for every generated response and uses the matching language-and-role sample. EdgeTTS `bn-BD-PradeepNeural` / `en-US-BrianNeural` is an intermediate base only; no unconverted EdgeTTS or library voice can be served. Renderer locks all four configured reference paths to the approved filenames.
  - Six test outputs under `docs/voice_samples/clone_test/` use main and secondary in both languages (one English and two Bangla lines each). Mahadi reports the reference timbre does not match the generated voice; no voice is approved or locked.
  - **Routing issue found and corrected locally (2026-12-18):** the existing ignored `server/data/.config.yaml` still selected direct `EdgeTTS`, and ignored `server/.env` had no `BUNO_VOICE_TOKEN`, preventing config regeneration. Generated a local-only random token and re-rendered; the YAML now selects `BunoVoice` (`custom`, `engine: openvoice`). The token and rendered config are gitignored and were not committed.
  - Started the OpenVoice adapter on localhost and verified all six test lines through its authenticated HTTP endpoint; every request returned HTTP 200 `audio/mpeg`. Role/language-specific target embeddings are distinct. However, OpenVoice is tone-color conversion, not full speaker fine-tuning, so it cannot guarantee an exact match to the short reference recordings (about 5.0–7.8 seconds each); source prosody and other voice traits remain.
  - GPT-SoVITS was checked but not installed: its upstream README documents cross-lingual English, Japanese, Korean, Cantonese, and Chinese, not Bengali, so it cannot currently provide the required bilingual same-voice path. Docker is unavailable here; the upstream XiaoZhi server could not be restarted and G3 live cloud accuracy/latency and hardware playback remain unverified. These generated clips are listening samples, not offline phrase-bank assets.

## Wi-Fi-Offline Voice and Behavior Plan (M10 phrase-bank assets)

Without Wi-Fi, ESP-A keeps local wake-word detection (the custom “Buno” model remains **[VERIFY]**), and ESP-B continues autonomous expressions, touch response, and reflex behavior. ESP-A may play cached/pre-recorded phrases in the **main voice**; fresh TTS and cloud conversation are unavailable. Keep audio on ESP-A—never send audio over the A↔B UART link. Package approved phrases as compressed Opus/ADPCM assets in the M10 phrase bank (flash/SD), after Mahadi approves the main voice:

1. “হ্যালো! আমি বুনো।”
2. “হ্যাঁ, আমি শুনছি।”
3. “তোমাকে দেখে খুব ভালো লাগছে!”
4. “আমি এখন অফলাইনে আছি।”
5. “ইন্টারনেট নেই, পরে আবার চেষ্টা করি।”
6. “একটু অপেক্ষা করো।”
7. “দুঃখিত, আমি বুঝতে পারিনি।”
8. “আবার বলবে, প্লিজ?”
9. “চলো, কিছু একটা খেলি!”
10. “দারুণ!”
11. “ধন্যবাদ!”
12. “আমি একটু বিশ্রাম নিচ্ছি।”
13. “আমাকে জাগাও!”
14. “ব্যাটারি কম, চার্জ দিতে হবে।”
15. “সাবধানে, সামনে কিনারা!”
16. “ওহ! আমাকে তুলে নিয়েছ!”

Record approved phrases dry and clearly, with consistent loudness and no added robot effect; trim silence, normalize, encode/cache, then verify every phrase offline on ESP-A. Add approved English equivalents only if Mahadi wants bilingual offline prompts.

## Hardware Verification Still Needed (M1 + M2)

- Flash latest `buno-mind-firmware` and `buno-body-firmware` from run `50072421650` (via `'COM'`, merged bin at `0x0`; `CONFIG_BUNO_ALLOW_ANY_BOARD=y` still enabled).
- M1: ST7789 color bars, blinking eyes, link status bar green (`LINK OK`), disconnect/reconnect and reset behavior.
- M2: all 21 expressions visually readable on the 240×240 panel; emotion changes from XiaoZhi server reflected on ESP-B; `MOUTH_LEVEL` lip-sync moves the mouth during TTS and closes within ≤100 ms on stop/stale; gaze and brightness (`SetPowerSaveMode` dims to 10%) verified; UART link soak with 30 Hz mouth frames.

## Exact Next Steps

1. Benchmark M1+M2 hardware when ready (display + UART link only needs the two ESP32-S3 boards; mics/speaker still pending).
2. Part 2 live E2E (Mahadi): preserve any existing `server/.env`; only copy `.env.example` if `.env` does not exist, then merge missing voice settings without replacing secrets. If Smart App Control blocks native Gemini gRPC, keep `BUNO_LLM=GeminiOpenAILLM` for Google's REST endpoint. Start the voice service, verify the WebSocket `ws://192.168.1.102:8000/xiaozhi/v1/`, and test Bangla + English via PC/phone mic/speaker. Record latency/errors and switch `BUNO_LLM=OpenAILLM` only if GPT should be tested after REST Gemini verification.
3. Part 4: Mahadi listens to all six files in `docs/voice_samples/clone_test/`. Do not lock either voice. GPT-SoVITS is not a bilingual fallback while Bengali is unsupported; any different model or additional reference recordings require Mahadi's approval and must use only the approved voice identity.
4. Once the voice is approved, add the chosen main-voice recordings to the M10 offline phrase bank; wake word, expressions, touch, and reflex must continue with Wi-Fi off.
