# Buno Project Status

**Current Milestone:** `M7` (two-mic left/right DOA implemented, pushed, and CI green; G1 hardware test pending)
**Active Phase:** M5 software/CI is green on the pushed baseline. M6 camera is deferred by user request; an EMO-style procedural face renderer for ESP-B is implemented in `4b4580c`/`66c9684` and CI-green on run `51987370684`. M7 adds two INMP441 microphones at the left/right headphone-circle positions without changing GPIO assignments. M7 commits `6c32e87`, `bfb64b6`, `fd5bcaf`, `9c55b28`, and the build fix `506fead` are pushed to `origin/main`; GitHub CI run `50832156187` for `506fead` passed `Host Tests, Protocol Sync & Secret Scan`, `Build ESP-A (buno-mind)`, and `Build ESP-B (buno-body)` (the earlier run `50830521681` failed ESP-A on a narrowing warning, fixed by the `uint32_t` cast in `506fead`). The ESP-A link-up crash from the Dec 21 build was decoded and fixed in `3bd6c89`; CI run `51975343041` passed all jobs. Hardware tests including the new face retest and G1 are NOT passed. The visual pin PDF is still v1.2 and must be manually regenerated to reflect the updated two-mic wiring; no PDF source/editor is available in this workspace.
**Last Updated:** 2026-12-27

## ESP-B EMO-Style Procedural Face Renderer (2026-12-27)

- Added a clean-room, host-testable renderer in `firmware_body/main/face_render.c/.h` (pure C11, no ESP-IDF or libm dependency, integer SDF rasterization): pure black (`0x0000`) background, two large glowing cyan rounded-rectangle eyes, no pupils, no mouth, and no status text/lines in normal/idle expressions. Palette stays cyan `(0,229,255)` by default with subtle per-expression shifts (love pink hearts, shock yellow X, warm angry/annoyed, lavender-cyan dizzy, light cyan tears).
- Bench geometry at 240x240 is parametric in canvas fractions: neutral square eyes ~84x84 px, corner radius ~28 px, centres x≈68/172 px, vertical centre y≈108 px, glow ~10 px; the same fractions scale to the planned 296x240 landscape panel. This matches the reference's large, softly rounded cyan eye panels rather than tall rectangular eyes. All 36 expression bases keep their existing base/intensity/modifier semantics, with shape-only variants for happy arcs, hearts, X, rotating spiral, tears, and thinking dots; clips and `SOUND_REQ` mapping are unchanged.
- Motion is eased and target ≥30 fps (display loop 30 ms): 220 ms expression spring transitions with anticipation/overshoot plus old/new shape crossfade; randomised blinks every 2.5–5 s (thin rounded line, ~40 ms hold, reopen overshoot, ~20% double-blink); shared eased idle saccades/gaze with squash-stretch returning to centre every ~1.5–4 s; sleepy long close; subtle speaking eye-height pulse from `MOUTH_LEVEL` (no mouth). Tears/think dots are rare symbol overlays.
- Rewrote `firmware_body/main/display.c` to wrap the renderer: native RGB565 PSRAM framebuffer rendered by `buno_face_render()`, byte-swapped per 24-line strip during DMA flush to keep the previous known-good ST7789 wire order; boot color bars remain. `display.h` now takes `(expr_base, intensity, modifier, gaze_x, gaze_y, blink_pulse, mouth_level, now_ms)`; `app_main.c` no longer uses the legacy `buno_idle_*` display path. Legacy `expression.c/.h` APIs remain untouched for existing clip/link tests.
- Verification: added `tools/tests/test_face_render.py` (pixel-level C harness for pure-black background, 240x240 and 296x240 geometry, all 36 base shapes/colours, no mouth/status pixels, 220 ms transition anticipation/overshoot, blink timing/squash/reopen/double-blink, shared idle saccades/gaze easing, speaking pulse, modifiers, invalid input fallback, and NULL safety, plus wiring/lib-dependency checks). Local: `python tools/gen_protocol.py --check` OK; `python -m unittest discover -s tools/tests` 76 tests OK (9 Windows App Control skips depending on policy; `test_face_render` harness passed in a local execution); `face_render.c` and `expression.c` compile cleanly with `gcc -std=c11 -Wall -Wextra -Wshadow -Werror`.
- CI: GitHub Actions run `51987370684` for `66c9684` passed `Host Tests, Protocol Sync & Secret Scan`, `Build ESP-A (buno-mind)`, and `Build ESP-B (buno-body)`; artifacts `buno-body-firmware` ID `17927507830` (`https://github.com/010-MAHADI/Buno_firmware/actions/runs/51987370684/artifacts/17927507830`) and `buno-mind-firmware` ID `17927108317` (`https://github.com/010-MAHADI/Buno_firmware/actions/runs/51987370684/artifacts/17927108317`).
- Next hardware retest (Mahadi, pending; not hardware-verified): flash the new `buno-body-firmware` artifact to ESP-B and power on. Expect the short boot color-bar self-test (~1.2 s) followed by a pure black screen with two glowing cyan softly rounded square eyes (`~84×84 px`, radius ≈28 px, centres ≈`(68,108)` / `(172,108)`), no mouth, no pale blue-grey background, and no two white status lines; watch ~10 s for eased blinks (roughly every 2.5–5 s) and shared calm gaze saccades, and trigger expressions from the PC server/clip path to confirm eased shape/colour changes and `SOUND_REQ` behaviour are unchanged. No pin or voice-reference changes; no release tag created.

## ESP-B `0.6.0` Reboot-Loop Fix

## ESP-B `0.6.0` Reboot-Loop Fix

- Run #38 (`50834182008`) built `buno-body` `0.6.0`; its merged binary was retained, but the CI artifact does not include the ELF/map needed to symbolize the old PCs exactly. Source-level backtrace attribution: the unconditional `reflex_task` reaches `vTaskDelayUntil` with `BUNO_REFLEX_TICK_MS=5`.
- ESP-IDF v6.1 defaults `CONFIG_FREERTOS_HZ` to 100 unless overridden; `firmware_body/sdkconfig.defaults` does not override it. `pdMS_TO_TICKS(5)` truncates to 0 ticks, matching the FreeRTOS `xTimeIncrement > 0U` assertion. The reflex task starts regardless of display or ESP-A/UART availability.
- Fixed by making the reflex cadence 10 ms and replacing every `pdMS_TO_TICKS` conversion in `firmware_body` with a shared conversion that clamps to at least one tick. Added a host C test for 100 Hz and 1000 Hz conversion behavior.
- Local verification: all 74 `tools/tests` ran successfully (61 passed; 13 compiled C/C++ harnesses skipped at execution by Windows App Control); protocol/clip generation checks and laptop/fake-body self-tests passed.
- CI for this fix: run `51968421115` for `851542b` passed `Host Tests, Protocol Sync & Secret Scan`, `Build ESP-A (buno-mind)`, and `Build ESP-B (buno-body)`. No GPIO assignments or voice references changed; physical reboot/soak verification remains pending.

## ESP-A M7 Link-Up Crash Fix (Opus Sound Task Stack)

- Reported crash on the Dec 21 ESP-A build (`buno-mind` descriptor `2.6.0`, `elf_sha256=d51fd65111755f414d45fd20d06830dffbb30fb7c70efd7206f6c7c479522542`, matching artifact run `50834182008`) occurred immediately after `ESP-B link UP` (438 ms) with `Guru Meditation LoadProhibited` and `EXCVADDR=0x00007fff`.
- Temporary CI symbol runs `51971969026` and `51973302041` decoded the backtrace: the fault was in the `buno_sound` task inside `buno::SoundPlayer::Run()` at `sound_player.cc:164` (`std::make_unique<AudioStreamPacket>()`) on the first heap allocation after the first successful `esp_opus_enc_process()` call. The allocation chain reached `multi_heap_malloc` -> `multi_heap_internal_lock` with a corrupted heap lock pointer (`0x7fff`), not a null pointer. `buno_sound` used only a 6,144-byte task stack while upstream Opus encode tasks use 24,576–28,672 bytes; the guard-corrupted internal heap metadata is consistent with an Opus encode stack overflow.
- Fixed in commit `3bd6c89`: `SoundPlayer::Start()` now allocates a 28,672-byte task stack (`4096 * 7`) in PSRAM with an internal-DRAM fallback, and creates the worker with `xTaskCreateStatic()` plus an internal `StaticTask_t`. Allocation or task-creation failure frees queue/stack/TCB and returns `false`. No GPIO/pin, voice-reference, server, or upstream XiaoZhi files changed.
- Temporary debugging branch `ci/elf-decode` was deleted locally and remotely; `.github/workflows/ci.yml` on `main` contains no temporary addr2line/disassembly steps.
- Verification: local `python tools/gen_protocol.py --check` and `python -m unittest discover -s tools/tests` passed (74 tests, 13 Windows App Control skips); GitHub Actions CI run `51975343041` for `3bd6c89` passed `Host Tests, Protocol Sync & Secret Scan`, `Build ESP-A (buno-mind)`, and `Build ESP-B (buno-body)`; `buno-mind-firmware` artifact ID `17922828796`, URL `https://github.com/010-MAHADI/Buno_firmware/actions/runs/51975343041/artifacts/17922828796`. Physical board retest remains pending; no hardware, G1, or G2 pass is claimed.

## Gate Status (G1–G8)

| Gate | Description | Status | Notes |
|---|---|---|---|
| G1 | ESP-A 2-mic capture + left/right DOA | Pending (M7 hardware test) | M0 uses 1 mic on `GPIO 6`; synthetic host tests do not pass G1 |
| G2 | A↔B UART1 921,600 link soak + lip-sync | Started; M4 soak pending | `HELLO`, 5 Hz `HEARTBEAT` + state hash, `PING/PONG`, `STATE_SYNC`, 1.5s safe state, `B_RESET`/`A_RESET`; M2 adds `EXPR_SET`/`GAZE_SET`/`BRIGHTNESS`/`SPEAKING_STATE` and 30 Hz `MOUTH_LEVEL` with 100 ms stale-drop; M4 mapped `CLIP_PLAY`/`SOUND_REQ` still needs hardware soak |
| G3 | Bangla/English cloud server accuracy ≥85% | Pending (M5) | PC component checks passed: `GeminiASR` (default) transcribed EN/BN reference + TTS audio through the upstream wrapper (4.6-7.1 s), Gemini REST text replies worked (~1.3-2.4 s), OpenVoice TTS returned valid MP3. Physical ESP-A mic/speaker E2E and representative accuracy/latency/target evaluation are NOT run; OpenAI Whisper is blocked by credits. |
| G4 | ESP-A concurrent workload 30 min | Pending (M7 hardware test; M6 camera portion deferred) | 2-mic + AFE/TTS workload is untested; camera workload remains deferred |
| G5 | INA226 power budget measurement | Pending (M8) | — |
| G6 | Mobility ballast walk test (350–400g) | Pending (M9) | — |
| G7 | Charging/Qi/thermal test (IP2312 + dock) | Pending (M10) | — |
| G8 | USB UVC camera enumeration & recognition | Pending (M6 deferred) | No camera implementation/test in this milestone |

## M6/M7 Current Update

- **M6 camera/face:** explicitly skipped/deferred at the user's request. No camera code or G8 test is included; G8 remains pending, not passed.
- **M7 microphone design:** two INMP441 microphones at the left/right headphone-circle positions. GPIO6/I2S0 is left and remains the mono XiaoZhi AFE/wake-word/ASR stream; GPIO15/I2S1 slave is right for left/right DOA. GPIO5/4 shared clocks and every GPIO number remain unchanged.
- **M7 implementation:** ESP-A I2S1 slave RX captures GPIO15 right-mic blocks; the existing GPIO6 left mono stream remains the AFE/wake-word/ASR input. Mean-normalized cross-correlation searches ±8 samples (confidence ≥0.55); low-confidence/boundary results do not update gaze, and two consecutive stable blocks are required before `GAZE_SET` (`x=-10` left, `+10` right, `0` center). These parameters are provisional pending physical calibration.
- **M7 host verification:** `tools/tests` ran 73 tests successfully; compiled C++ harnesses, including the new DOA test, compile but Windows App Control blocks their execution, so synthetic runtime confirmation still needs CI/Linux. Protocol and clip-generation checks passed. `idf.py` is unavailable locally; GitHub CI run `50832156187` for commit `506fead` passed host tests (including the compiled DOA harness on Linux), ESP-A build, and ESP-B build. The separate XiaoZhi tooling suite also cannot be validated in this Windows environment (local compiler lacks C++23, cJSON headers are absent, and some temporary-directory cleanup hit Windows file locks).
- **M7 hardware:** physical capture, channel alignment, acoustic classification, gaze response, and 30-minute stability remain pending. See [M7_HARDWARE_TEST.md](./M7_HARDWARE_TEST.md); G1 is not passed.
- **Pin document sync:** `Plans/Buno_Pin_Diagram.md` v1.3, `Plans/Buno_Coding_Plan.md` v2.3, and `config.h` are updated. `Plans/Buno_Pin_Diagram_Visual.pdf` remains v1.2 and needs manual regeneration.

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
  - **M3 subtask 2 (Reflex + link events, ESP-B - CI Green, run `50604749974`, commit `65dada1`):** Added pure `reflex_logic.h/.c` FSM and host harness `tools/tests/test_m3_reflex.py` (touch debounce, TAP/LONG/STROKE, lift/set-down/freefall/upside-down, shake annoyed/angry, edge debounce, obstacle hysteresis, auto brightness, override expiry). Added `reflex.h/.c` task (`GPIO16` touch, drop mask, cached IMU/ToF) driving local faces: tap Happy+chirp; long/stroke Love+purr; lifted Thinking + servo off; set-down Joy; freefall Shocked+startled+servo off; upside-down Confused+put-me-down sound; shake Angry 1/3; edge (partial drop loss, 2 samples/≤20 ms) Surprised+servo off; obstacle ≤150 mm (clear >180 mm, 4 samples) Thinking+servo off; safe link-lost face Confused. Added `shared/protocol/protocol.yaml` append-only `sound_id` enum (`HAPPY_CHIRP=1`, `PURR_LOVE=2`, `PUT_ME_DOWN=3`, `STARTLED=4`, `ANNOYED=5`, `RELIEVED=6`, `CURIOUS=7`) + regenerated C/Python. Added pure `link_outbox.h/.c` (capacity 8, 16-byte payload, 3 retries every 150 ms with `ACK_REQ` then `ACK_REQ|IS_RETRY`, ACK/NACK removal, drop stats) and link APIs `EVT_TOUCH/MOTION/EDGE/OBSTACLE` (reliable), `SOUND_REQ` (fire-and-forget), `ACK/NACK`, `ENV_REQ` forced BMP280 read (15 ms) -> `ENV_DATA`, periodic `LIGHT` 1 s and `ENV_DATA` 2 s while connected (humidity `0xFFFF`), 200 ms heartbeat, outbox clear on safe state. Display task now applies local override > link-lost safe face > A state and BH1750 auto-brightness when `brightness_mode=auto`. CI run `50604749974`: `Host Tests, Protocol Sync & Secret Scan` success, `Build ESP-A (buno-mind)` success, `Build ESP-B (buno-body)` success. `[VERIFY]` hardware behavior: TTP223 active-high, drop polarity, calibrated IMU axis, touch/shake/edge/obstacle thresholds, and real UART ACK/retry timing; M1+M2/M3 hardware tests and G2 soak still pending.
  - **M3 subtask 3 (Touch-to-talk + sensor MCP, ESP-A - CI Green, run `50605744408`, commit `ddd6de1`):** Added `firmware_mind/main/buno/touch_talk.h/.cc`: `EVT_TOUCH` TAP toggles chat through thread-safe `Application::ToggleChatState()` (event-group bit); LONG/STROKE are petting/reflex gestures and ignored; 350 ms TAP debounce prevents repeated toggles from multi-tap strokes; pure `TouchKindTriggersTalk` / `TouchTalkDebounceAllows` helpers host-tested. Extended `firmware_mind/main/buno/link.h/.cc`: `SensorCache` protected by `sensor_mutex_`; RX handling for `EVT_TOUCH`, `EVT_MOTION`, `EVT_EDGE` (4-bit mask), `EVT_OBSTACLE`, `LIGHT`, `ENV_DATA`, `ACK`, `NACK`; auto-ACK for B reliable events remains; `RequestEnvironmentUpdate()` sends `ENV_REQ`; `GetSensorsJson()` returns cached BMP280 temp/pressure, humidity-unavailable flag (`0xFFFF`), BH1750 lux, latest touch/motion/edge/obstacle with ages, and ACK/NACK/event counters; `GetStatusJson()` adds `ack_rx`, `nack_rx`, `events_rx`; new MCP tool `self.buno.get_sensors` requests a fresh ENV read when connected and returns the cache JSON. Extended `tools/laptop_mind.py` (`build_env_req/ack/nack`, `MindSim` host model) and `tools/fake_body.py` (`build_ack/nack`, M3 event/light/env builders, `BodySim` ENV_REQ→ENV_DATA response and ACK/NACK counters); added `tools/tests/test_m3_host.py` (protocol/builders, MindSim auto-ACK/cache/debounce, BodySim ENV flow, C++ harness for real `touch_talk.h` helpers). No upstream XiaoZhi files modified (`docs/PATCHES.md` unchanged). `[VERIFY]`: real TTP223 touch gestures and 350 ms debounce UX, BMP280 forced-read latency/pressure, serial `ENV_REQ`/`ENV_DATA`/ACK timing and MCP sensor answers on physical boards; M1+M2 hardware verification and G2 soak unchanged/pending. Local: 52 host tests OK (6 Windows App Control skips for compiled harnesses), `laptop_mind` self-test 11 frames OK, `fake_body` self-test M3 OK, `gen_protocol --check` OK. CI run `50605744408`: Host Tests, ESP-A build, and ESP-B build success.
  - **M3 subtask 4 (Version `0.4.0` + M3 hardware test report, both - CI Green, run `50614989384`, commit `4c443a1`):** Bumped `firmware_body` `PROJECT_VER` and HELLO firmware version to `0.4.0` (`buno_link_init(0,4,0)` plus link defaults), and ESP-A `Link::Start` defaults/board boot to `0,4,0`. Added `docs/M3_HARDWARE_TEST.md` (preparation/safety, ESP-B sensor/reflex checklist, ESP-A touch-to-talk/MCP checklist, link ACK/retry/safe-state checks, `[VERIFY]` list, and report template) and version-wiring assertions in `tools/tests/test_m3_host.py`. CI run `50614989384`: Host Tests, ESP-A build, and ESP-B build success; release bundle skipped as expected for non-tag push. No `v0.4.0` tag yet: tag/release remains blocked on the M3 hardware report plus M1+M2 verification and G2 soak.

- **M4 (local implementation; ESP-IDF build, CI, and hardware test pending):**
  - ESP-B retains 36 expression bases × 3 intensities × 5 modifiers, 150 generated clips (144 expression variants plus 6 ambient clips), clip parser/timeline, and existing `MOUTH_LEVEL` lip-sync. `CLIP_PLAY` now causes ESP-B to send the clip's `sound_id` and intensity-derived volume in a fire-and-forget `SOUND_REQ`.
  - ESP-A now handles and validates `SOUND_REQ`, synthesizes short effects locally, encodes them as Opus, and queues them through its audio playback service; no audio payload crosses UART1. `self.buno.set_expression` selects a mood-driven clip, `self.buno.play_clip` exposes the catalog, and `self.buno.get_mood` returns the five 0–100 mood values. Mood inputs are expression, touch, motion, and speech; values decay over elapsed time and influence clip selection with a per-expression cooldown. Person identity and wall-clock/time-of-day effects remain deferred.
  - Sound ID catalog contains 34 append-only effects. Every expression base maps all four variants to one effect; the complete base/clip/sound mapping follows.

| Expression base | Clip IDs (IDLE, REACT, EMPHASIS, SETTLE) | Sound ID | Effect |
|---|---:|---:|---|
| NEUTRAL | 1–4 | 8 | GREETING_CHIRP |
| HAPPY | 5–8 | 1 | HAPPY_CHIRP |
| JOY | 9–12 | 24 | CONTENT_PURR |
| LAUGHING | 13–16 | 11 | GIGGLE |
| LOVE | 17–20 | 2 | PURR_LOVE |
| MISCHIEVOUS | 21–24 | 23 | BOUNCY_BOING |
| EMBARRASSED | 25–28 | 22 | BASHFUL_PEEP |
| SURPRISED | 29–32 | 19 | SURPRISED_POP |
| SHOCKED | 33–36 | 33 | ELECTRIC_SHOCK |
| THINKING | 37–40 | 18 | THINKING_TICK |
| WINK | 41–44 | 9 | CURIOUS_UP |
| SMUG | 45–48 | 6 | RELIEVED |
| PROUD | 49–52 | 1 | HAPPY_CHIRP |
| CONFUSED | 53–56 | 7 | CURIOUS |
| LISTENING | 57–60 | 9 | CURIOUS_UP |
| SAD | 61–64 | 20 | SAD_TONE |
| CRYING | 65–68 | 34 | CRYING_WAIL |
| SLEEPY | 69–72 | 13 | SLEEPY_SIGH |
| ANGRY | 73–76 | 21 | ANGRY_GROWL |
| ALERT | 77–80 | 25 | ALERT_BEEP |
| OFFLINE | 81–84 | 26 | OFFLINE_TONE |
| EXCITED | 85–88 | 23 | BOUNCY_BOING |
| SHY | 89–92 | 22 | BASHFUL_PEEP |
| CURIOUS | 93–96 | 7 | CURIOUS |
| SUSPICIOUS | 97–100 | 18 | THINKING_TICK |
| DISAPPOINTED | 101–104 | 20 | SAD_TONE |
| WORRIED | 105–108 | 10 | CURIOUS_DOWN |
| SCARED | 109–112 | 4 | STARTLED |
| ANNOYED | 113–116 | 5 | ANNOYED |
| BORED | 117–120 | 13 | SLEEPY_SIGH |
| YAWN | 121–124 | 12 | YAWN |
| ASLEEP | 125–128 | 32 | NIGHT_LULLABY |
| WAKING | 129–132 | 14 | WAKING_CHIRP |
| DIZZY | 133–136 | 15 | DIZZY_WOBBLE |
| LOW_BATTERY | 137–140 | 16 | LOW_BATTERY_BEEP |
| CHARGING | 141–144 | 17 | CHARGING_HUM |

Ambient clips are also mapped: `145 AMBIENT_GLANCE_LEFT → 10 CURIOUS_DOWN`; `146 AMBIENT_GLANCE_RIGHT → 9 CURIOUS_UP`; `147 AMBIENT_BLINK → 1 HAPPY_CHIRP`; `148 AMBIENT_BREATHE → 24 CONTENT_PURR`; `149 AMBIENT_CURIOUS_GLANCE → 9 CURIOUS_UP`; `150 AMBIENT_CONTENT_SIGH → 6 RELIEVED`.

Version wiring is set to `0.5.0`; there is no `v0.5.0` tag. The M4 hardware checklist/report is `docs/M4_HARDWARE_TEST.md`. Required 2-hour soak, speaker mapping, lip-sync, and hardware behavior are pending; no hardware-verification claim is made.

- **M5 (`0.6.0`, software/CI complete on pushed baseline; physical hardware/G3 pending):**
  - **ESP-A provider switch (CI Green, run `50756925428`, commit `ca3921b`):** Added pure `provider_logic.h` and `buno/provider.{h,cc}` with NVS namespace `buno_provider` (`profile`, `custom_url`), `CUSTOM`/`OFFICIAL` profile logic, URL validation, `wifi.ota_url` write, stale `websocket`/`mqtt` cache clearing on URL change, boot apply, and MCP tools `self.buno.get_provider` / `self.buno.set_provider` (optional reboot). Wired into `buno_mind_board.cc`; added `tools/tests/test_m5_provider.py`. No upstream XiaoZhi files modified.
  - **Version `0.6.0` and server fixes:** Commit `2ed0041` bumped both firmware HELLO/build versions to `0.6.0` with version assertions. Commit `3a0c110` (CI `50756868694`) defaulted `BUNO_VOICE_SERVICE_URL` to `http://127.0.0.1:8765/tts`. Commit `cc3712d` (CI `50761299479`) defaulted `GEMINI_MODEL` to `gemini-3.5-flash-lite` after live REST testing showed `gemini-2.5-flash` returns HTTP 404 to new users. CI run `50761299479` for `cc3712d` passed `Host Tests`, `Build ESP-A`, and `Build ESP-B`. No `v0.6.0` tag.
  - **Gemini multimodal ASR is now the default:** Added clean-room `server/asr_providers/gemini_asr_core.py` + `buno_gemini.py` (Gemini `generateContent` inline audio; API key sent in `x-goog-api-key` header), `server/install_asr_provider.py` (copies only the two provider files into the local upstream checkout; Docker Compose mounts them read-only), and `BUNO_ASR=GeminiASR` rendering (switchable to `OpenaiASR`/`GroqASR`; SenseVoice/FunASR forbidden). Added `tools/tests/test_gemini_asr.py` and updated `test_server_config.py`. Committed as `438db70` (provider) and `dbc6042` (CI test stub for missing `requests`); CI run `50794510241` passed `Host Tests`, `Build ESP-A`, and `Build ESP-B`.
  - **F-drive runtime restored (no `C:` package installs):** Rebuilt `F:\Buno-Tools\OpenVoice\.venv` (Python 3.12, CPU torch 2.2.2+cpu, OpenVoice V2 converter checkpoint loaded) and `F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server\.venv` with upstream requirements plus CPU torch/torchaudio; staged `opus.dll` and `ffmpeg.exe` from verified wheels into the venv `Scripts`. Local `server/.env` holds keys/token (never printed/committed); gitignored `server/data/.config.yaml` rendered with `BUNO_LLM=GeminiOpenAILLM`, `BUNO_ASR=GeminiASR`, `BunoVoice`, `SileroVAD`, `nomem`, `function_call`.
  - **Live PC component verification (NOT a G3 or hardware pass):** Source server listened on `0.0.0.0:8000`/`8003`; OTA returned 200 at `http://192.168.1.6:8003/xiaozhi/ota/` with WebSocket `ws://192.168.1.6:8000/xiaozhi/v1/`. Gemini REST text provider returned real `BUNO_OK`, English, and Bangla replies (~1.3-2.4 s). OpenVoice `BunoVoice` through the server TTS provider returned valid MP3 for English (23,196 bytes, 2.90 s) and Bangla (33,018 bytes, 4.13 s). Configured `GeminiASR` transcribed English/Bangla reference clips and TTS outputs correctly through upstream `speech_to_text_wrapper` (4.6-7.1 s per clip). OpenAI Whisper live ASR is blocked by account credits: HTTP 429 `insufficient_quota` (`credit_balance_exhausted`); do not claim Whisper verification. Live ESP-A microphone/speaker conversation, provider-profile hardware tests, M1–M5 hardware tests, and G3 accuracy/latency evaluation remain pending. `docs/M5_SERVER_TEST.md` is the hardware/G3 report.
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

## Hardware Verification Still Needed (M1 + M2 + M3)

- Flash the latest green M3 artifacts from run `50614989384` (`buno-mind-firmware` and `buno-body-firmware`; merged binary at `0x0` via `'COM'`; `CONFIG_BUNO_ALLOW_ANY_BOARD=y` still enabled).
- M3: follow `docs/M3_HARDWARE_TEST.md` end-to-end. Record sensor readings, reflex faces/events, touch-to-talk debounce behavior, sensor MCP JSON, link ACK/retry timing, and safety state. **Do not tag `v0.4.0` until that report is PASS.**
- M1: ST7789 color bars, blinking eyes, link status bar green (`LINK OK`), disconnect/reconnect and reset behavior.
- M2: all 21 expressions visually readable on the 240×240 panel; emotion changes from XiaoZhi server reflected on ESP-B; `MOUTH_LEVEL` lip-sync moves the mouth during TTS and closes within ≤100 ms on stop/stale; gaze and brightness (`SetPowerSaveMode` dims to 10%) verified; UART link soak with 30 Hz mouth frames.
- G2 UART1 921,600 soak and M1+M2 hardware verification are prerequisites for closing M3, even though M3 software/CI is green.
- M4: after a green CI artifact, follow `docs/M4_HARDWARE_TEST.md` end-to-end including the 2-hour soak; keep `v0.5.0` untagged until PASS plus earlier gates.
- M5: follow `docs/M5_SERVER_TEST.md` end-to-end (Gemini/GeminiASR/OpenVoice on PC + provider CUSTOM/OFFICIAL switch + physical ESP-A conversation); keep `v0.6.0` untagged until PASS plus earlier gates and G3 decision.

## Exact Next Steps

1. Use matching artifacts from the latest green CI run on `main`; keep `v0.4.0`, `v0.5.0`, and `v0.6.0` untagged until their hardware reports PASS and prior gates close.
2. Run the M1/M2 display + UART checks, then `docs/M3_HARDWARE_TEST.md`, `docs/M4_HARDWARE_TEST.md` (2-hour soak), and G2 UART1 soak on the physical boards.
3. M5: start the F-drive OpenVoice voice service and source server (or Docker when available), keep `BUNO_ASR=GeminiASR` and `BUNO_LLM=GeminiOpenAILLM` (or test `OpenAILLM` if desired), and run `docs/M5_SERVER_TEST.md`: Bangla + English mic/speaker turns, `self.buno.get_provider`/`set_provider` CUSTOM <-> OFFICIAL switch, portal `ota_url` precedence, latency/error recording, and G3 accuracy evaluation. Do not claim G3 pass from PC component tests alone.
4. OpenAI Whisper (`OpenaiASR`) remains optional and blocked locally by insufficient OpenAI credits (HTTP 429 `insufficient_quota`); do not claim Whisper verification. Use GeminiASR by default, or add a Groq key and set `BUNO_ASR=GroqASR` if Whisper comparison is needed.
5. Mahadi listens to the six files in `docs/voice_samples/clone_test/`; do not lock either voice. After approval, add chosen main-voice recordings to the M10 offline phrase bank; wake word, expressions, touch, and reflex must continue with Wi-Fi off.
6. Keep all runtime/venvs/wheels/logs under `F:\Buno-Tools`, never install packages on `C:`, and never print or commit `server/.env`, rendered configs, API keys, or local tokens.
