# Changelog

All notable changes to the Buno project are documented in this file.

## [Unreleased] — Laptop-only Camera Vision Prototype (2026-12-31)

### Added & Changed
- Added host-only `tools/vision_test/camera_vision_test.py`: laptop webcam frames are checked locally with OpenCV's Haar frontal-face detector and log bounding-box coordinates/sizes or no-face status; only a `V` key press sends one JPEG to the server. No firmware camera code, GPIO, pin plan, or voice reference was changed.
- Added `server/vision_proxy.py`, a localhost-only Gemini `generateContent` proxy. It reads `GEMINI_API_KEY` from `server/.env`, sends the key in the HTTPS header (never the URL), does not log it, rejects empty/echoed answers on the client, and suppresses key-like output. No continuous image upload is implemented.
- The upstream XiaoZhi server already has `/mcp/vision/explain`, but its Gemini VLLM implementation appends a Chinese-only response instruction. The laptop test therefore uses the repo-local proxy to preserve a Bangla prompt/answer without modifying upstream files.
- Added focused unit tests for JPEG validation, Bangla prompt handling, credential isolation/suppression, and real non-empty response requirements. Added `tools/vision_test/README.md` with F-drive installation and run steps.

### Verification
- PyPI install on F: `opencv-python==4.12.0.88` with `numpy==2.2.6`; the packaged Haar cascade loaded successfully. The system Python 3.14 OpenCV wheel did not include that cascade; installation was completed through the existing F-drive Python 3.12 runtime without disabling Smart App Control.
- `python -m unittest tools.tests.test_vision_proxy -v`: 7 tests passed. Laptop camera log included `face detected (1): x=252, y=261, width=109, height=109` and `no face detected` after the face left the frame.
- One camera JPEG was submitted to the local proxy; Gemini returned a non-empty Bengali answer: “এই ছবিটি সম্পূর্ণ কালো বা অন্ধকারময়। এতে কোনো নির্দিষ্ট বস্তু বা দৃশ্য দৃশ্যমান নয়।” (The captured frame appeared dark to Gemini.)
- ESP-A USB UVC enumeration, recognition accuracy, and G8 hardware verification remain pending until the USB camera module arrives. No hardware-verified claim is made.

## [Unreleased] — LDR Light / Idle Soft-Sleep Implementation and BH1750 Removal (2027-01-02)

### Added & Changed
- Removed BH1750 (`0x23`) and all auto-brightness code from ESP-B (`sensors.c/.h`, `sensor_math.c/.h`, `reflex_logic.c/.h`, `app_main.c`, `link.c/.h`), and removed the `LIGHT` protocol message; display brightness now changes only on explicit `BRIGHTNESS {value}` commands.
- Added ESP-A bare LDR on `GPIO10` (ADC1_CH9, `3.3V -> LDR -> GPIO10 -> 10kΩ -> GND`, more light = higher raw): `firmware_mind/main/buno/light_logic.h/.cc` (all named thresholds/timers in one place, oversampling/window filter/hysteresis/startle cooldown/dark stages/idle state machine) and `light_monitor.h/.cc` (100 ms ADC sampling, raw/filtered serial log every 1 s, UART expression/sleep/twitch actions). Defaults: `kLdrSampleIntervalMs=100`, `kLdrOversampleCount=4`, `kLdrFilterSamples=8`, `kLdrDarkThresholdRaw=600`, `kLdrBrightThresholdRaw=1200`, `kLdrLogIntervalMs=1000`, `kLightStartleCooldownMs=15000`, `kStartleRestoreMs=1800`, `kDarkYawnMs=180000`, `kDarkSleepySettleMs=3500`, `kDarkSleepMs=300000`, `kDarkSleepEnterDelayMs=2500`, `kIdleSleepTimeoutMs=720000` (12 min). Real-room calibration remains pending hardware.
- Behaviour: sudden light/dark = `SCARED` expression + matching startle clip/sound + safe 320 ms limb twitch (`MOVE TWITCH`) with 15 s cooldown; prolonged dark = yawn (~3 min), sleepy slow-blink (~3.5 s later), asleep (~5 min), soft sleep 2.5 s later; idle 12 min with no talk/activity = soft sleep; touch/motion/edge/obstacle/talk/wake-word/light change reset timers and wake; soft sleep is not ESP deep sleep.
- Added `SLEEP_CMD (0x4B, A→B) {mode u8}`, `sleep_mode` enum (`AWAKE=0`, `SOFT_SLEEP=1`), 9-field `STATE_SYNC` ending in `sleep_mode` (mind hash + body struct match), `MOVE cmd TWITCH=5`; `BRIGHTNESS` reduced to `{value u8}`; regenerated bindings from `shared/protocol/protocol.yaml`. Added `firmware_body/main/servo.h/.c` (4× direct LEDC 50 Hz on `SERVO_1..4`, `SERVO_EN` only during the 320 ms twitch; walking gaits remain M9), `buno_display_set_power()` (backlight off preserving brightness), and `buno_sensors_set_quiet()` (pauses IMU/ToF/BMP280 polling while direct touch/drop reads stay live).
- Updated ESP-A `link.h/.cc`, `link_display.cc`, `boards/buno-mind/config.h` (`BUNO_LDR_GPIO GPIO_NUM_10`, removed stale `BUNO_CAM_EN_GPIO`), and `buno_mind_board.cc` activity hooks; MCP `self.buno.get_sensors` now reports local `light.{valid,raw,filtered,dark,soft_sleep,sleep_reason}` and `set_brightness` has no `auto_mode`. ESP-B `board_pins.h` records `GPIO1` as reserved headset sense and BH1750 removal.
- Fixed remaining front/back mic wording to left/right mic in `Plans/Buno_Pin_Diagram.md`; synchronized `README.md`, `AGENTS.md`, `docs/STATUS.md`, `docs/DECISIONS.md`, `docs/M3_HARDWARE_TEST.md`, `Plans/Buno_Pin_Diagram.md`, `Plans/Buno_Coding_Plan.md`, `Plans/prototype_plan_phase_1.md`, `Plans/Buno_plan.md`, and `Plans/buno-final-goal-plan.md` with the implemented code, protocol, and pending real-LDR calibration.
- Updated host simulators `tools/fake_body.py` and `tools/laptop_mind.py`; removed legacy BH1750/auto-brightness test assertions and added `tools/tests/test_light_logic.py` (host-compiled real `light_logic.cc` covering filter/hysteresis/cooldown/dark stages/idle/activity/wake).
- No hardware pass is claimed: real LDR wiring/threshold calibration, startle twitch, dark/idle sleep timing, soft-sleep wake, and formal M3 gates remain pending Mahadi's hardware test (`docs/M3_HARDWARE_TEST.md`). Visual pin PDF remains v1.2; final 240×296 display driver migration remains pending.

### Verification
- Local: `python -X utf8 tools/gen_protocol.py --check` OK; `python -X utf8 -m unittest discover -s tools/tests` 87 tests OK (15 Windows App Control skips for compiled C/C++ harnesses; CI Linux executes them); `python -X utf8 tools/laptop_mind.py --self-test` 13 frames OK; `python -X utf8 tools/fake_body.py --self-test` OK; `git diff --check` clean.
- CI: GitHub Actions run `53256636605` for commit `2bfb51c6` passed `Host Tests, Protocol Sync & Secret Scan`, `Build ESP-A (buno-mind)`, and `Build ESP-B (buno-body)`; artifacts `buno-mind-firmware` ID `18449920041`, `buno-body-firmware` ID `18448903302`.

## [Unreleased] — Final Documentation Sync (2026-12-31, documentation-only)

### Changed (docs only; no firmware/server behaviour change)
- Synchronized all plan/status/decision docs to Mahadi's final 2026-12-31 decisions: `Plans/Buno_plan.md` (v3.3), `Plans/prototype_plan_phase_1.md` (v3.3), `Plans/buno-final-goal-plan.md` (v3.3), `Plans/Buno_Coding_Plan.md` (v2.4, 2026-12-31), `Plans/Buno_Pin_Diagram.md` (v1.4, 2026-12-31), `AGENTS.md`, `README.md`, `docs/DECISIONS.md`, `docs/BOARDS.md`, `docs/M3_HARDWARE_TEST.md`, `docs/voice_samples/README.md`.
- **Mics/pins:** exactly two INMP441 on ESP-A (left `GPIO6`/I2S0, right `GPIO15`/I2S1); `GPIO6` not free and not LDR; `GPIO16` remains `AMP_SD`; 4-mic design dropped. Final light sensor **bare LDR on ESP-A `GPIO10`** (`3.3V -> LDR -> GPIO10 -> 10k -> GND`, top-front facing up), **BH1750 dropped**, no auto-brightness; docs state existing BH1750/auto-brightness code remains until a later code task. ESP-B `GPIO1` reserved for headset sense (design unconfirmed, never LDR).
- **Display/body/charging:** final display bare 2.01" `240×296` ST7789P3 landscape behind black acrylic (15-pin FPC, no PCB; bench `240×240` module prototype only; FPC details `[VERIFY]`); DVP camera fallback dropped (USB UVC only, M6 deferred); EMO exact body size (depth 64.81 mm, height 65.6 mm, width 72 mm), stacked custom PCB (target 64×57 mm, max 65×58 mm, R>=4 mm), mandatory bulk+decoupling caps on both ESP rails, servo rail, amp; coil/skateboard dock normal charging, USB-C backup/fast, exact Qi module unconfirmed; IP2312 5V only.
- **Behaviour/sleep:** LDR final behaviour documented (sudden light/dark → scared/startled + small sound + limb movement; prolonged dark → yawn/sleepy slow-blink/gradual sleep; idle 10–15 min → display/some sensors off; wake by `"Buno"` or top touch even in dark; soft sleep, not deep sleep); expression + matching sound together rule; `sound_id` append-only, never renumbered.
- **Milestones/server/voice:** M5 not closed (CUSTOM/OFFICIAL switch exists; auto-fallback/auto-return decided but NOT implemented); M6 deferred; M7 two-mic software CI-green, hardware/G1 pending; M8/M9/M10 noted; own server first with Gemini default/GPT switchable, easiest UI setup with no Docker requirement for Mahadi; smart home wanted later, route unchosen (Home Assistant proposed). Voice: four locked references only, `clone_test/` rejected 2026-12-27, approval withheld, EdgeTTS Bengali blocked (service/IP route). Wake word single `"buno"` MultiNet `mn6_en` threshold 20 + `self.buno.set_emotion` documented; hardware acoustic test pending.
- **Status/boards:** recorded Mahadi's informal Dec 27 hardware checks (A↔B communication, display face/animation long run with no ESP restart, server communication); formal gates/soak and mic/speaker conversation remain pending; MAC readout/strict guard pending. Updated `docs/BOARDS.md` stale "Waiting M0 flash" status.
- **Not updated:** `Plans/Buno_Pin_Diagram_Visual.pdf` remains v1.2; manual regeneration pending to match `Buno_Pin_Diagram.md` v1.4 (two-mic, LDR GPIO10, final display, ESP-B GPIO1 headset sense, DVP removal). Exact Qi module, headset-sense circuit, and display FPC physical details remain unconfirmed/`[VERIFY]`.

## [Unreleased] — ESP-A Single-Phrase MultiNet Wake Word + MCP `set_emotion` (2026-12-30)

### Added & Changed
- Added board-scoped MultiNet English wake word defaults in `firmware_mind/main/boards/buno-mind/sdkconfig.defaults`: single command `"buno"` (display `"Buno"`, language `"en"`, threshold `20` / 0.2), `CONFIG_USE_CUSTOM_WAKE_WORD=y`, `CONFIG_SR_MN_EN_MULTINET6_QUANT=y`. Other boards are unaffected; built-in `"Hi ESP"` WakeNet remains selectable with `--wake-word hiesp` (or `disabled`).
- Updated `scripts/build.py` with `buno`/`multinet`/`mn6_en` aliases restricted to ESP32-S3, `buno-mind` defaulting to `mn6_en`, board-scoped defaults ordering, and `CONFIG_SR_MN_EN_NONE=y` when WakeNet/disabled overrides a board MultiNet default.
- Updated `scripts/build_default_assets.py` to read `CONFIG_CUSTOM_WAKE_WORD_LANGUAGE`, emit single-command English MultiNet metadata, package `mn6_en` + `fst`, and fail if any selected MultiNet model directory is missing.
- Hardened `main/audio/wake_words/custom_wake_word.cc/.h`: re-init resets state and frees owned model/commands via `esp_mn_commands_free()`; English selection prefers `mn6_en` then `mn7_en`/`mn5q8_en`/`ESP_MN_ENGLISH` with fallback logging; command add/update errors and `command_id` bounds are checked; every detection logs phrase/display/id/score/model/strings. Added `CUSTOM_WAKE_WORD_LANGUAGE` to `main/Kconfig.projbuild` (default `"cn"`, Buno override `"en"`). Documented all upstream edits in `docs/PATCHES.md`.
- Added `self.buno.set_emotion` MCP tool in `main/buno/link.cc/.h`: maps XiaoZhi emotion names (for example `"angry"`) through the existing `emotion_map`/`EXPR_SET` path; rejects empty/unknown names without changing the expression. No new protocol or upstream file change.

### Verification
- Local: `python tools/gen_protocol.py --check` OK; `python tools/gen_buno_clips.py --check` OK; `python tools/laptop_mind.py --self-test` and `python tools/fake_body.py --self-test` OK; `python -m unittest discover -s tools/tests` 77 tests OK (12 skipped); targeted `firmware_mind` asset/language tests 19 OK; build-option/target/zip tests 51 OK (1 skipped). Full local `firmware_mind/scripts/tests` is limited by Windows MinGW lacking `-std=c++23` and App Control.
- CI: GitHub Actions run `52757541143` for `ea0ca1d9` passed Host Tests, Build ESP-A (`buno-mind`), and Build ESP-B (`buno-body`); `buno-mind-firmware` artifact ID `18244457322` (`https://github.com/010-MAHADI/Buno_firmware/actions/runs/52757541143/artifacts/18244457322`).
- Hardware acoustic wake-word testing and `set_emotion` end-to-end on ESP-B remain pending because physical microphones/speaker have not arrived; no hardware or G1/G2 pass is claimed. MultiNet runtime cannot run on the host (prebuilt ESP32 libraries).

## [Unreleased] — Cherry-Pick Upstream XiaoZhi Fixes (2026-12-27)

### Fixed
- Cherry-picked selected `78/xiaozhi-esp32` fixes after pinned commit `8b51b12` onto branch `ci/upstream-fixes-20261227` with paths adapted to `firmware_mind/`, one commit per fix, then fast-forward merged to `main` only after green CI (no wholesale sync, no Mahadi commit rewrite, no pin/voice-reference changes):
  - `77996cd1` — settings: log and return on NVS write failures (long server key / full partition) instead of aborting and boot-looping (`b3d8faa4`, #2538).
  - `22b110df` — websocket: validate protocol v2/v3 binary audio payload length against received frame size (`18a04377`, #2537), and reset the websocket before deleting the event group (`378a2a94`, #2545).
  - `e1821b15` — OTA: abort the active OTA handle when HTTP read fails after header check (`ec053274`, #2546); only the 3-line abort hunk taken, unrelated timezone changes excluded.
  - `f018ec83` — MCP: read boolean tool arguments with `cJSON_IsTrue` (`41e3a282`, #2544).
  - `e46cf2c7` — audio: TTS startup-order/buffering series (PR #2528: `98278d35`, `5783d5ea`, `68abb989`, `cd126957`, `b4d946db`, `03e3dd3e`) preserving early TTS frames, gating capture before decode, cancelling deferred listening on protocol teardown, and bounding pre-start/post-start buffering.
  - `afc80f96` — audio: reopen Opus decoder after failed open and guard `SetDecodeSampleRate` with `decoder_mutex_` (`cff91506`, #2535).
- Skipped #2479 wake-word hint fixes: already present in pinned `8b51b12` (`c2b74ab9` is an ancestor; hint code and tests match the pin). Board-support, deep-sleep, web-search, and docs changes were not cherry-picked. Imported upstream host tests for settings, websocket audio/lifecycle, OTA abort, TTS startup, and Opus decoder reopen; `test_mcp_server.py` extended for boolean args. Details in `docs/PATCHES.md` and `docs/UPSTREAM_PIN.md`.

### Verification
- Local: `python tools/gen_protocol.py --check` OK; `python tools/gen_buno_clips.py --check` OK; `python -m unittest discover -s tools/tests -v` 76 tests OK (14 Windows App Control skips). Upstream imported tests require CI Linux (`-std=c++20`/`-std=c++23` and non-blocked executable runs; local MinGW lacks those standards).
- CI: branch `ci/upstream-fixes-20261227` passed Host Tests (including firmware_mind scripts/tests), Build ESP-A (`buno-mind`), and Build ESP-B (`buno-body`) before fast-forward merge to `main`; run links reported in the merge handoff.

## [Unreleased] — ESP-B EMO-Style Procedural Face Renderer (2026-12-27)

### Added & Changed
- Added `firmware_body/main/face_render.c/.h`, a clean-room integer-only (no ESP-IDF, no libm) procedural face renderer for ESP-B: pure black background, two large cyan squircle (superellipse, n=4) eyes matching the user's reference image, no pupils, no mouth, and no status lines/text in normal/idle expressions. Neutral eyes have a bright `(0,240,255)` interior and a soft inner rim gradient dimming to dark teal (`(0,176,189)`, ~0.735× brightness) at the edge with a ~1 px anti-aliased boundary and no broad outer glow.
- Matched the reference layout parametrically in canvas fractions: eye aspect 6/7 (reference ≈400/342), eye width = clamp(0.34×short side, 31.25% width, 42% height), centre spacing 1.475× eye width, vertical centre 108/240 height. At 240x240 the neutral eyes are ≈81.6×69.9 px at centres ≈(59.9,108)/(180.1,108); at 296x240 landscape ≈92.5×79.3 px at ≈(79.8,108)/(216.2,108). This replaces the intermediate `4517852` 84×84 rounded-rectangle geometry (~28 px radius, 10 px glow) whose faceted corners and broad halo did not match the reference.
- Implemented shape/colour variants for all 36 expression bases with the existing base/intensity/modifier, clip, and `SOUND_REQ` mapping unchanged: squircle eyes, happy arcs with bounce, hearts (pink), red X / shock yellow, rotating spiral (lavender-cyan), tears (light cyan), thinking dots, sad/angry tilts, surprised/sleepy sizing, listening, speaking eye-height pulse. Default palette is cyan `(0,240,255)` with subtle expression-only colour shifts.
- Eased motion targeting ≥30 fps (30 ms display frame): 220 ms expression spring transitions (anticipation, overshoot, old/new shape crossfade), 2.5–5 s randomised blinks (thin line squash ~80–115 ms close, 40 ms hold, reopen overshoot, ~20% double-blink), sleepy long close, shared eased idle saccades/gaze + squash-stretch every ~1.5–4 s, and subtle speaking eye-height pulse from `MOUTH_LEVEL`.
- Rewrote `display.c` around the renderer (native RGB565 PSRAM framebuffer + per-strip byte-swapped DMA flush preserving ST7789 wire order; boot color bars kept), simplified `display.h` to the 8-argument render API, added `now_ms` to the display loop, removed the legacy idle/link-status display path from `app_main.c`, and added `face_render.c` to the component build. Legacy `expression.c/.h` APIs remain intact for existing clip/link tests.
- Fixed rendering artifacts found by the host harness: switched overlapping pixel compositing from additive to source-over (preventing white saturation on X/spiral strokes and tear-over-eye blends) and dropped sub-3% coverage pixels to avoid stray dark RGB565 blue-truncation pixels.
- Added `tools/tests/test_face_render.py` with a pixel-level C harness covering black background/no mouth/no status, 240x240 and 296x240 reference-matched squircle geometry/aspect ratio, superellipse contour and cut-corner checks, rim-gradient teal edge and no broad halo, all 36 bases (shapes, colours, love pink, shock yellow, crying tears, thinking dots, wink/size/tilt), transition timing/anticipation/overshoot, blink timing/squash/reopen/double-blink, shared idle saccades and eased gaze, speaking pulse, modifiers, invalid-input fallback, NULL safety, and wiring/dependency assertions.

### Verification
- Local: `python tools/gen_protocol.py --check` OK; `python -m unittest discover -s tools/tests` 76 tests OK (9 Windows App Control skips; the new face harness executed and passed on a local run); `face_render.c` and `expression.c` compile cleanly with `gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror`.
- CI: GitHub Actions run `52069697842` for `219a694` (reference-matched squircle eyes) passed `Host Tests, Protocol Sync & Secret Scan`, `Build ESP-A (buno-mind)`, and `Build ESP-B (buno-body)`. Artifacts: `buno-body-firmware` ID `17960361338` (`https://github.com/010-MAHADI/Buno_firmware/actions/runs/52069697842/artifacts/17960361338`), `buno-mind-firmware` ID `17960097646` (`https://github.com/010-MAHADI/Buno_firmware/actions/runs/52069697842/artifacts/17960097646`). Earlier renderer run `51987370684` for `66c9684` (artifacts `17927507830`/`17927108317`) was also green.
- Physical bench retest on ESP-B remains pending (flash new `buno-body-firmware`, verify pure black background, cyan squircle eyes with soft dark teal rim matching the reference, no mouth/status lines, eased blink/saccade/transition behaviour, unchanged clip/`SOUND_REQ`). No hardware, G1, or G2 pass is claimed; no pins/voice references changed; no release tag created.

## [Unreleased] — Fix ESP-A M7 Opus Sound Task Stack Crash (2026-12-26)

### Fixed
- Decoded the ESP-A crash immediately after `ESP-B link UP` on the Dec 21 build (`d51fd6511`): `LoadProhibited` (`EXCVADDR=0x7fff`) in `buno::SoundPlayer::Run()` at `sound_player.cc:164` after the first `esp_opus_enc_process()` call. The `buno_sound` task had only a 6,144-byte stack and the faulting allocation observed corrupted internal heap metadata (`heap->lock == 0x7fff`).
- Raised the sound-worker stack to 28,672 bytes (`4096 * 7`, matching upstream Opus encode task sizing), allocated in PSRAM with internal-DRAM fallback via `xTaskCreateStatic()` plus an internal `StaticTask_t`; failed allocation/creation now cleans up queue, stack, and TCB. No pin, voice-reference, server, or upstream XiaoZhi changes.
- Removed the temporary `ci/elf-decode` debugging branch locally and remotely; no temporary CI symbol/disassembly steps remain on `main`.

### Verification
- Local: `python tools/gen_protocol.py --check` OK; `python -m unittest discover -s tools/tests` 74 tests OK (13 Windows App Control skips). GitHub Actions CI run `51975343041` for `3bd6c89` passed `Host Tests, Protocol Sync & Secret Scan`, `Build ESP-A (buno-mind)`, and `Build ESP-B (buno-body)`; `buno-mind-firmware` artifact ID `17922828796`. Physical retest remains pending; no hardware, G1, or G2 pass is claimed.

## [Unreleased] — Fix ESP-B 0.6.0 FreeRTOS Reboot Loop (2026-12-26)

### Fixed
- `reflex_task` passed a zero-tick period to `vTaskDelayUntil`: ESP-IDF v6.1 defaults to a 100 Hz FreeRTOS tick, so its 5 ms period rounded down to zero. Set the reflex cadence to 10 ms to match the configured default.
- Added a shared milliseconds-to-ticks helper that guarantees at least one tick, and replaced all `pdMS_TO_TICKS` uses in `firmware_body`, including periodic delays and UART read timeouts.
- Added a host C regression test for sub-tick periods at 100 Hz and normal conversions at 1000 Hz; aligned the reflex host simulator with its 10 ms runtime cadence.
- No pins or voice references changed. Hardware reboot/soak verification remains pending.

### Verification
- Local `tools/tests`: 74 ran successfully (61 passed; 13 C/C++ harnesses compiled but could not execute because Windows App Control blocks generated binaries). Protocol/clip checks and `laptop_mind.py` / `fake_body.py` self-tests passed. GitHub Actions CI run `51968421115` for `851542b` passed all jobs.

## [Unreleased] — M7 Two-Mic DOA and M6 Camera Deferral (2026-12-21)

### Changed
- Deferred M6 camera/face implementation at the user's request; G8 remains pending and is not passed.
- Updated the microphone design from four sensors to two INMP441 units at the left/right headphone-circle positions. GPIO6/I2S0 remains the left mono AFE input; GPIO15/I2S1 slave captures the right mic for left/right DOA. GPIO5/4 clocks and all GPIO assignments remain unchanged.
- Updated coding, pin, prototype, product, decision, board, and status documentation. The visual pin PDF is still v1.2 and needs manual regeneration; it was not edited.
- Added ESP-A I2S1 slave capture and `doa_logic.h`: normalized cross-correlation searches ±8 samples with provisional 0.55 confidence cutoff; low-confidence/boundary results are ignored, and two consecutive stable blocks trigger `GAZE_SET` (left `-10`, right `+10`, center `0`). GPIO6 remains the mono XiaoZhi AFE/wake-word/ASR path.
- Added synthetic delayed-stereo host cases and [M7_HARDWARE_TEST.md](./docs/M7_HARDWARE_TEST.md). Local `tools/tests` passed 73 tests; compiled C++ harnesses including the new test were blocked at execution by Windows App Control. Protocol/clip checks passed. M7 commits `6c32e87`, `bfb64b6`, `fd5bcaf`, and `9c55b28` were pushed to `origin/main`. GitHub CI run `50830521681` failed `Build ESP-A (buno-mind)` on a `-Werror=narrowing` warning in `buno_audio_codec.cc`; fixed by casting the I2S sample rate to `uint32_t` in `506fead`. CI run `50832156187` for `506fead` passed `Host Tests, Protocol Sync & Secret Scan`, `Build ESP-A (buno-mind)`, and `Build ESP-B (buno-body)` (release bundle skipped for non-tag push). No hardware test/G1 pass or release tag.

## [Unreleased] — Milestone M5: Self-Hosted Server, Gemini ASR, and Provider Switch (2026-12-21)

### Added & Changed
- Added ESP-A `CUSTOM` <-> `OFFICIAL` provider profile switching via `provider_logic.h` and `buno/provider.{h,cc}` with NVS storage (`buno_provider: profile/custom_url`), URL validation, `wifi.ota_url` write, stale `websocket`/`mqtt` cache clearing, boot apply, and MCP tools `self.buno.get_provider` / `self.buno.set_provider` (optional reboot). Added `tools/tests/test_m5_provider.py`; no upstream XiaoZhi files modified. Pushed as `ca3921b`; CI run `50756925428` green.
- Bumped both firmware versions to `0.6.0` (`2ed0041`); no `v0.6.0` tag.
- Changed the server default TTS URL to `http://127.0.0.1:8765/tts` (`3a0c110`, CI `50756868694`) and default Gemini model to `gemini-3.5-flash-lite` (`cc3712d`, CI `50761299479`) after `gemini-2.5-flash` returned HTTP 404 to new users.
- Made Gemini multimodal ASR the default server ASR: added clean-room `server/asr_providers/gemini_asr_core.py` + `buno_gemini.py` (inline audio to Gemini `generateContent`; API key in `x-goog-api-key` header), `server/install_asr_provider.py` (installs only the two provider files into the local upstream checkout; Compose mounts them read-only), `BUNO_ASR=GeminiASR` rendering, and host tests `tools/tests/test_gemini_asr.py` plus updated `server_config` tests. `OpenaiASR` and `GroqASR` remain selectable; SenseVoice/FunASR remain forbidden. Committed as `438db70`; `dbc6042` stubs `requests` in the adapter test because CI's host-test image does not install the upstream server dependency.
- Restored the local PC runtime under `F:\Buno-Tools` with no `C:` package installs: OpenVoice venv with V2 converter checkpoint, XiaoZhi server venv with upstream requirements + CPU torch/torchaudio, and verified `opus.dll`/`ffmpeg.exe` staged in the venv `Scripts`. Updated `server/README.md`, `docs/M5_SERVER_TEST.md`, `docs/UPSTREAM_PIN.md`, and `docs/LICENSES.md`.

### Verified
- Full host suite: 72 tests, all non-skipped passed (11 compiled C/C++ harnesses skipped locally due to Windows App Control; CI executes them). Protocol and clip checks up to date; `laptop_mind.py --self-test` and `fake_body.py --self-test` pass. CI run `50794510241` passed `Host Tests`, `Build ESP-A`, and `Build ESP-B` (run `50794035810` failed only because the CI host-test image lacks `requests`; fixed by `dbc6042`).
- Live PC component checks (NOT a G3 or hardware pass): source server listened on ports `8000`/`8003`, OTA returned 200 at `http://192.168.1.6:8003/xiaozhi/ota/` with WebSocket `ws://192.168.1.6:8000/xiaozhi/v1/`; Gemini REST text replies worked (~1.3-2.4 s); OpenVoice `BunoVoice` returned valid English/Bangla MP3 (23,196 / 33,018 bytes; 2.90 / 4.13 s); configured `GeminiASR` (`gemini-3.5-flash-lite`) transcribed English/Bangla reference clips and TTS outputs through the upstream wrapper (4.6-7.1 s per clip).
- OpenAI Whisper (`whisper-1`) live ASR is blocked by OpenAI account credits (HTTP 429 `insufficient_quota`, `credit_balance_exhausted`); not claimed as verified. Physical M1–M5 hardware tests, G2 soak, G3 accuracy/latency evaluation, and provider-switch hardware checks remain pending.

## [Unreleased] — Milestone M4: Expression, Mood, Clips, Sound, and Lip-Sync (2026-12-20)

### Added & Changed
- Completed the M4 ESP-B integration: 36 expression bases × 3 intensities × 5 modifiers, 150 generated timeline clips, and clip-triggered `SOUND_REQ` using each clip's mapped sound and intensity-based volume. ESP-B continues to use the existing `MOUTH_LEVEL` lip-sync path.
- Added ESP-A mood v1 with bounded valence/arousal/energy/social/curiosity, expression/touch/motion/speech inputs, elapsed-time decay, weighted clip variation, and a per-expression cooldown. Added `self.buno.get_mood` and `self.buno.play_clip`; `self.buno.set_expression` selects a mood-driven clip.
- Added ESP-A procedural effect synthesis and a FreeRTOS sound worker that Opus-encodes locally generated PCM and queues it into the existing speaker playback service. UART carries only the `SOUND_REQ` ID/volume, never audio.
- Extended `tools/fake_body.py` and `tools/laptop_mind.py` to model `CLIP_PLAY` → mapped `SOUND_REQ`, including invalid clip/sound rejection.
- Added the full 36-expression/150-clip sound mapping table to `docs/STATUS.md`, including the six ambient clips; added `docs/M4_HARDWARE_TEST.md` with the two-hour soak and test-report template.
- Bumped both firmware HELLO/build versions to `0.5.0`. No `v0.5.0` tag was created.

### Verified
- Host suite: `python -m unittest discover -s tools/tests -v` — 59 total; all non-skipped tests passed, with 6 compiled C/C++ harnesses skipped at runtime by Windows App Control after compilation.
- Protocol and clip generated-file checks passed; `laptop_mind.py --self-test` and `fake_body.py --self-test` passed.
- ESP-IDF firmware build and new GitHub Actions run were not completed: `idf.py` and `IDF_PATH` are unavailable in this environment, and local changes have not been pushed. The physical-board M4 test and two-hour soak remain pending; no hardware-verification claim is made.

## [Unreleased] — Milestone M3 Subtask 4: Version 0.4.0 + M3 Hardware Test Report (2026-12-20, CI Green)

### Changed
- Bumped Buno firmware/HELLO version to `0.4.0`: `firmware_body` `PROJECT_VER` and `buno_link_init(0,4,0)`/link defaults; `firmware_mind` `Link::Start` defaults and board boot to `0,4,0`.
- Added `docs/M3_HARDWARE_TEST.md`: preparation/safety, ESP-B sensor and reflex/display checklist, ESP-A touch-to-talk/sensor MCP checklist, UART ACK/retry/safe-state checks, `[VERIFY]` list, and the required Mahadi test-report template. Added version-wiring assertions to `tools/tests/test_m3_host.py`.
- No `v0.4.0` tag: release remains blocked on the M3 hardware report, M1+M2 hardware verification, and G2 soak.

### Verified
- Local: `python tools/gen_protocol.py --check` up to date; 53 host tests OK (6 Windows App Control skips after compiling harnesses; CI Linux runs them); `laptop_mind.py --self-test` OK (11 frames); `fake_body.py --self-test` OK (M3 env/events); version-wiring test passes.
- GitHub Actions run `50614989384` for commit `4c443a1`: `Host Tests, Protocol Sync & Secret Scan` success, `Build ESP-A (buno-mind)` success, `Build ESP-B (buno-body)` success; release bundle skipped as expected for non-tag push.
- Hardware M1+M2+M3 verification and G2 soak remain pending. M3 software/CI is not hardware validation.

## [Unreleased] — Milestone M3 Subtask 3: ESP-A Touch-to-Talk + Sensor MCP (2026-12-20, CI Green)

### Added
- `firmware_mind/main/buno/touch_talk.h/.cc`: `EVT_TOUCH` TAP toggles chat with `Application::ToggleChatState()` (safe event-group bit call from Link RX task); LONG/STROKE petting gestures are ignored; 350 ms TAP debounce prevents multi-tap stroke from repeated toggles; pure `TouchKindTriggersTalk()` / `TouchTalkDebounceAllows()` helpers (uint32 wrap-safe).
- `firmware_mind/main/buno/link.h/.cc`: thread-safe `SensorCache`; RX handlers for `EVT_TOUCH`, `EVT_MOTION`, `EVT_EDGE` (4-bit mask validation), `EVT_OBSTACLE`, `LIGHT`, `ENV_DATA`, `ACK`, `NACK`; `RequestEnvironmentUpdate()` sends `ENV_REQ`; `GetSensorsJson()` exposes cached BMP280 temp/pressure (humidity unavailable `0xFFFF`), BH1750 lux, latest touch/motion/edge/obstacle with ages and counters; `GetStatusJson()` adds `ack_rx`, `nack_rx`, `events_rx`; MCP tool `self.buno.get_sensors` requests fresh env read when connected and returns cached JSON.
- `tools/laptop_mind.py` + `tools/fake_body.py`: M3 A→B (`ENV_REQ`, `ACK`, `NACK`) and B→A (`EVT_TOUCH/MOTION/EDGE/OBSTACLE`, `LIGHT`, `ENV_DATA`, `ACK`, `NACK`) builders; `MindSim` host model (auto-ACK, cache, debounce); `BodySim` ENV_REQ→ENV_DATA response (ok=0 when sensor unavailable) and ACK/NACK counters; self-tests extended.
- `tools/tests/test_m3_host.py`: host tests for M3 enums, builders, MindSim auto-ACK/cache/touch debounce, BodySim ENV flow, and C++ harness compiling real `touch_talk.h` pure helpers.

### Verified
- Local: `python tools/gen_protocol.py --check` up to date; 52 host tests OK (6 Windows App Control skips after compiling harnesses; CI Linux runs them); `laptop_mind.py --self-test` OK (11 frames); `fake_body.py --self-test` OK (M3 env/events).
- GitHub Actions run `50605744408` for commit `ddd6de1`: `Host Tests, Protocol Sync & Secret Scan` success (Linux executed the new touch_talk harness), `Build ESP-A (buno-mind)` success, `Build ESP-B (buno-body)` success; release bundle skipped as expected for non-tag push.
- `[VERIFY]` hardware: TTP223 gesture classification/debounce UX, real BMP280 forced-read timing and serial ACK/ENV flow, MCP sensor tool answers on physical boards. M1+M2 hardware verification and G2 soak remain pending.

## [Unreleased] — Milestone M3 Subtask 2: ESP-B Reflex + Reliable Events (2026-12-20, CI Green)

### Added
- `firmware_body/main/reflex_logic.h/.c` (pure reflex FSM) + `reflex.h/.c` task:
  - Touch: 10 ms debounce; TAP (<500 ms) → Happy 2 + `HAPPY_CHIRP`; LONG (held 500 ms) → Love 2 + `PURR_LOVE` (sustained while held); STROKE (3 short taps within 1.2 s) → Love 2 + `PURR_LOVE`.
  - Motion/safety: upright gravity auto-calibration from 10 on-surface samples; lifted → Thinking 2 + servo off; set-down → Joy 1; free-fall (2 samples <0.3 g) → Shocked 3 + `STARTLED` + servo off; upside-down (calibrated-axis dot) → Confused 3 + `PUT_ME_DOWN`; shake 1–2 → Angry 1, 3+ → Angry 3; partial drop reflection loss for 2 samples (≤20 ms at the 10 ms task cadence) → Surprised 3 + `EVT_EDGE` + servo off; obstacle ≤150 mm (clear >180 mm for 4 samples) → Thinking 2 + `EVT_OBSTACLE` + servo off.
  - Local display override beats A expressions; safe link-lost face Confused 2; auto-brightness (`lux <20→25%`, `<100→40%`, `<300→60%`, `<800→80%`, else `100%`) when `brightness_mode=auto`.
- `firmware_body/main/link_outbox.h/.c` (pure outbox): capacity 8, 16-byte payload, 3 retries every 150 ms (`ACK_REQ` initial, then `ACK_REQ|IS_RETRY` with same seq), ACK/NACK removal, drop stats, cleared on safe state. Link APIs for reliable `EVT_TOUCH/EVT_MOTION/EVT_EDGE/EVT_OBSTACLE`, fire-and-forget `SOUND_REQ`, `ACK/NACK`, `ENV_REQ` (forced BMP280 read → `ENV_DATA`), periodic `LIGHT` (1 s), `ENV_DATA` (2 s, humidity `0xFFFF`), 200 ms heartbeat and 50 Hz TX retry loop.
- `shared/protocol/protocol.yaml`: append-only `sound_id` enum (`HAPPY_CHIRP=1`, `PURR_LOVE=2`, `PUT_ME_DOWN=3`, `STARTLED=4`, `ANNOYED=5`, `RELIEVED=6`, `CURIOUS=7`) with regenerated `firmware_body/main/protocol_gen.h`, `firmware_mind/main/buno/protocol_gen.h`, `tools/buno_protocol.py`.
- `tools/tests/test_m3_reflex.py`: Host-compiled harnesses for the real `link_outbox.c` and `reflex_logic.c` (Windows may self-skip after compiling on App Control `WinError 4551`; CI Linux executes them).

### Verified
- Local: `python tools/gen_protocol.py --check` up to date; 44 host tests OK (5 Windows App Control skips for compiled harnesses); `laptop_mind.py --self-test` and `fake_body.py --self-test` OK.
- GitHub Actions run `50604749974` for commit `65dada1`: `Host Tests, Protocol Sync & Secret Scan` success (Linux executed new outbox/reflex harnesses), `Build ESP-A (buno-mind)` success, `Build ESP-B (buno-body)` success; release bundle skipped as expected for non-tag push.
- Hardware M1+M2 verification and G2 soak remain pending; M3 thresholds/polarity/timing are `[VERIFY]` on physical boards.

## [Unreleased] — Milestone M3 Subtask 1: ESP-B Sensors (2026-12-20)

### Added
- `firmware_body/` (`buno-body` `0.3.0`, M3 in progress): Added clean-room `sensor_math.h/.c` (MPU6050 ±2g to mg, BH1750 raw to lux, BMP280 calibration/raw parse + Bosch compensation) and `sensors.h/.c` (shared 400 kHz I2C bus, MPU6050 100 Hz, BH1750 1 Hz, BMP280 temp+pressure forced mode 2 s, VL53L0X ~20 Hz single-shot, TTP223 + 4× TCRT5000L GPIO inputs, cached snapshot API, forced env read). Added `idf_component.yml` dependency `pkolt/vl53l0x: "1.0.0"` (component manager, logged in `docs/LICENSES.md`), added `esp_driver_i2c`, and added 5 s `SENS` diagnostics log in `app_main.c`. Hardware M1+M2 verification and G2 soak remain pending.
- `tools/tests/test_m3_logic.py`: Host-compiled harness validating sensor conversion/compensation math from real `sensor_math.c` (CI Linux executes; Windows may self-skip on App Control `WinError 4551` after compiling).

### Verified
- Local: `python tools/gen_protocol.py --check` up to date; 42 host tests OK (3 Windows App Control skips for compiled harnesses, including the new sensor math harness); `laptop_mind.py --self-test` and `fake_body.py --self-test` OK.
- GitHub Actions run `50602838869` for commit `15a0649`: `Host Tests, Protocol Sync & Secret Scan` success (Linux executes the sensor math harness), `Build ESP-A (buno-mind)` success, `Build ESP-B (buno-body)` success.

## [Unreleased] — Point ESP-A at PC XiaoZhi Server (2026-12-18)

### Changed
- Set the `buno-mind` build's single `CONFIG_OTA_URL` source in `firmware_mind/main/boards/buno-mind/config.json` to `http://192.168.1.102:8003/xiaozhi/ota/`. The firmware receives the WebSocket URL from the OTA response instead of duplicating it in firmware sources.
- Documented that a previously saved non-empty `ota_url` in device NVS takes precedence over the compiled default.
- Added a focused host test validating the board's configured OTA endpoint.

### Verification
- GitHub Actions run `50137839426` passed host tests and ESP-A/ESP-B firmware builds; it produced the flashable `buno-mind-firmware` artifact (`merged-binary.bin`). Local ESP-IDF build and physical flash were not run because `idf.py` is unavailable on this PC.

## [Unreleased] — Fix Windows Source-Server Prerequisites (2026-12-18)

### Added & Verified
- Added the F-drive-only Xiph Opus runtime (`opus.dll`) from the PyOgg 0.6.14a1 Windows wheel and installed `imageio-ffmpeg` 0.8.2; staged its bundled FFmpeg 9.0.2 executable as `ffmpeg.exe`. Verified the PyPI wheel and FFmpeg binary SHA-256 values.
- Verified `import opuslib_next` and the upstream FFmpeg startup preflight succeed with the F-drive venv `Scripts` folder on `PATH`.

### Fixed
- Smart App Control blocked the Gemini SDK's native `grpcio` `cygrpc` extension. Added `GeminiOpenAILLM`, which uses Google's OpenAI-compatible Gemini REST endpoint and the existing XiaoZhi OpenAI provider. The direct F-drive source server then stayed alive, listened on ports 8000/8003, and logged `ws://192.168.1.102:8000/xiaozhi/v1/`. No Smart App Control policy was changed or bypassed. Native Opus/FFmpeg files remain under `F:\Buno-Tools`; no DLL or token was committed.

## [Unreleased] — Fix Voice Routing and Diagnose Reference Similarity (2026-12-18)

### Fixed
- Found the local rendered XiaoZhi config still selected direct `EdgeTTS`; an empty `BUNO_VOICE_TOKEN` had blocked re-rendering. Generated a local-only token in ignored `server/.env` and re-rendered `server/data/.config.yaml` to select `BunoVoice` with the mandatory OpenVoice adapter.
- Verified the rendered YAML selects `BunoVoice`/`custom` and the local authenticated adapter returned MP3 audio for all six main/secondary English and Bangla test lines.

### Notes
- OpenVoice transfers tone color from a reference but is not a full speaker-fine-tuned clone; generated timbre and delivery can still differ from the recording.
- GPT-SoVITS upstream documents English, Japanese, Korean, Cantonese, and Chinese cross-lingual support, not Bengali. It was not installed because it cannot provide the required bilingual same-voice comparison.
- Docker is unavailable on this PC, so the upstream XiaoZhi server could not be restarted for a full server E2E test. Mahadi's final voice decision remains pending.

## [Unreleased] — Lock Voice Generation to Four Approved References (2026-12-17)

### Changed
- Paired separate English and Bangla references for main and secondary voices; `BUNO_VOICE=main|secondary` now selects the language-matched pair. Added and preserved the two Bangla source MP3s under `docs/voice_samples/reference/`.
- Made OpenVoice conversion mandatory for every response. Renderer and HTTP adapter reject an EdgeTTS-only output path; EdgeTTS remains only an intermediate base. All four reference paths are locked to their approved filenames.
- Regenerated all six clone-test MP3s with the matching role-and-language reference, updated sample documentation, and retained Mahadi's final listening decision as pending.
- Updated `docs/STATUS.md` and this changelog; no existing reference was modified or removed. Historical non-reference candidate deletions in the worktree were left unstaged and untouched.

## [Unreleased] — Reference Voice Backend (2026-12-17)

### Added & Changed
- Added an authenticated local HTTP voice adapter for upstream `CustomTTS`, using OpenVoice V2 tone-color conversion over Bangla `bn-BD-PradeepNeural` and English `en-US-BrianNeural` base TTS. The initial no-conversion `edgetts` option from this implementation was superseded by the four-reference-only mandatory conversion policy in the update above.
- Extended `server/.env.example`, `server/config/.config.yaml.example`, and `server/render_config.py` with voice selection, reference paths, service credentials, and validation for values and required reference files. No API key or real service token was added.
- Added six OpenVoice listening samples (the three required lines for both references) under `docs/voice_samples/clone_test/`. No voice is locked; Mahadi's listening decision remains pending. GPT-SoVITS comparison is deferred unless OpenVoice Bangla is judged poor.
- Documented the M10 Wi-Fi-offline behavior and main-voice recording list in `docs/STATUS.md`; the wake word, expressions, touch, and reflex remain local, while fresh TTS and cloud conversation require connectivity.
- Added renderer/service tests. G3 live cloud accuracy, latency, and hardware playback remain unverified.

## [Unreleased] — Server Config & Voice Samples (2026-12-17)

### Added
- `server/`: Reworked `.env.example` + `config/.config.yaml.example` into a safe `${VAR}` template matching upstream `xiaozhi-esp32-server` schema (Gemini default / GPT switch via `BUNO_LLM`, OpenAI Whisper `OpenaiASR` Bangla ASR + optional Groq Whisper, never SenseVoice/FunASR; `GeminiVLLM`, SileroVAD, EdgeTTS with pitch/rate independence). Added `render_config.py` (`.env` → gitignored `data/.config.yaml`, required-key/placeholder validation, LLM whitelist, LAN-IP auto-detect, redacted output), updated `docker-compose.yml` (removed misleading env-var key injection), rewrote `README.md`, extended `.gitignore`.
- `tools/tests/test_server_config.py`: 11 host tests for env parsing, placeholder/required-key rejection, Gemini default & GPT switch rendering, provider block names/types, redacted end-to-end render (+ optional PyYAML parse).
- `docs/voice_samples/`: 4 Bangla + English EdgeTTS candidate pairs (`cand1_clear`, `cand2_cute`, `cand3_bright`, `cand4_multiling`), 4 pitch-independence check clips, and `README.md` with voices/pitches/rates/texts/durations. English candidates are male; final voice not locked. Pitch `+20Hz` vs `+0Hz` at `rate=+0%` kept identical durations (EN 4.152 s, BN 6.504 s) while spectral centroid rose.
- Verified green CI run `50076003588` (`90735cbe`) for Part 2 and `50078643976` (`57cef0eb`) for Part 3; live local server Bangla+English E2E still pending (no Docker/WSL2 on current PC and no local API keys in `server/.env`).

## [Unreleased] — Milestone M2 (2026-12-17)

### Added & Fixed
- `shared/protocol/protocol.yaml` / `tools/gen_protocol.py`: Added `mouth_level_hz: 30`, `mouth_stale_ms: 100`, `expr_base` (21 bases `NEUTRAL`..`OFFLINE`), `expr_modifier` (`NONE`/`TALKING`), `*_COUNT` enum sentinels, and generated mouth constants in C and Python; regenerated all protocol artifacts.
- `firmware_mind/` (`buno-mind` `0.3.0`): Added `buno/emotion_map.*` (XiaoZhi emotion -> Buno expression mapping), `buno/link_display.*` (`Display` subclass driving ESP-B expressions/status/talking state), `buno/buno_audio_codec.*` (RMS mouth level 0..100), and extended `buno/link.*` to 30 Hz TX with `SPEAKING_STATE`, 30 Hz `MOUTH_LEVEL` (stale >100 ms sends 0), `BRIGHTNESS`, MCP `self.buno.set_expression` / `self.buno.set_brightness`; no upstream XiaoZhi files modified.
- `firmware_body/` (`buno-body` `0.3.0`): Added `expression.h/.c` (21 clean-room procedural expression presets, intensity scaling, deterministic idle blink/saccade, lip-sync validation with 100 ms stale drop), replaced M1 face renderer with vector renderer v1 (eyes/brows/mouths/accents + talking mouth + link bar), added `EXPR_SET`/`GAZE_SET`/`BRIGHTNESS`/`SPEAKING_STATE`/`MOUTH_LEVEL` validation and clamping plus `buno_link_get_mouth_level()` in `link.c`.
- `tools/`: Extended `laptop_mind.py` and `fake_body.py` (M2 builders + `BodySim` + self-tests); added `tools/tests/test_m2_host.py` and `tools/tests/test_m2_logic.py` (host-compiled real-source C/C++ harnesses, run on Linux CI; compilation succeeds locally on Windows but execution is blocked by App Control `WinError 4551`).
- Verified green M2 CI run `50072421650` (`40eff9bc`) across `host-tests`, `build-mind`, and `build-body` (artifacts `buno-mind-firmware` ~1.6 MB, `buno-body-firmware` ~183 KB).

## [Unreleased] — Milestone M1 (2026-12-17)

### Added & Fixed
- `shared` / `tools/gen_protocol.py`: Added `buno_frame_encode()` / `buno_frame_decode()` and stack-safe `*_with_scratch()` COBS + CRC16-CCITT C helpers in `protocol_gen.h`.
- `firmware_body/` (`buno-body` `0.2.0`): Added clean-room ST7789 240×240 SPI2 display driver (`display.c`/`display.h`, `DISP_RES=GPIO14`, `DISP_BL=GPIO21` LEDC PWM, boot color bars, autonomous blinking vector face + link status indicator) and UART1 link server (`link.c`/`link.h`, `HELLO`, 5 Hz `HEARTBEAT` + state hash, `PING/PONG`, `STATE_SYNC`, 1.5s safe-state timeout, `A_RESET` GPIO4).
- `firmware_mind/` (`buno-mind` `0.2.0`): Added `main/buno/link.h` & `main/buno/link.cc` UART1 client (`HELLO`, 5 Hz `HEARTBEAT`, 1 Hz `EXPR_SET` repeat, `STATE_SYNC` on hash mismatch, `PING/PONG`, 3s warn/retry, 10s `B_RESET` GPIO2, and `self.buno.link_status` / `self.buno.reset_body` / `self.buno.set_gaze` MCP tools) hooked into `BunoMindBoard`.
- Verified green M1 CI run `50045667660` (`24003b93`) across `host-tests`, `build-mind`, and `build-body`.

## [0.1.0-m0] — Milestone M0 Foundation (2026-12-16)

### Added & Fixed
- Initialized monorepo layout (`AGENTS.md`, `docs/`, `shared/protocol/`, `tools/`, `firmware_mind/`, `firmware_body/`, `server/`, `.github/workflows/`).
- Synchronized all plan files in `Plans/` (`Buno_plan.md`, `prototype_plan_phase_1.md`, `buno-final-goal-plan.md`, `Buno_Coding_Plan.md`) with locked v1.2 pin diagram and v2.2 coding decisions (ESP-IDF `release/v6.1`, direct GPIO servo PWM 15/7/6/5, `DISP_RES` GPIO14, `BMP280`, `INA226` `0x40`, bare `TCRT5000L`, `IP2312` 5V charger, own `xiaozhi-esp32-server` main / `xiaozhi.me` backup).
- Created `shared/protocol/protocol.yaml` and `tools/gen_protocol.py` generating `protocol_gen.h` (for both firmwares) and `tools/buno_protocol.py` with COBS + CRC16-CCITT framing and unit tests (`tools/tests/`).
- Added `tools/laptop_mind.py`, `tools/fake_body.py`, and `tools/flash_helper.md`.
- Set up `firmware_mind/` (XiaoZhi pinned upstream + `buno-mind` board + `main/buno/` MAC guard & protocol module) and `firmware_body/` (`buno-body` M0 self-test firmware with MAC guard & safe boot pin state).
- Set up `server/` minimal Docker template (`xiaozhi-esp32-server`) and `.github/workflows/ci.yml` for dual firmware builds, host tests, secret scanning, and release bundles.
- Fixed `firmware_body` ESP-IDF v6.1 build (`stddef.h`, `esp_app_format`, `esp_driver_spi`, `esp_driver_uart`) and CI `idf.py merge-bin` output path; verified green CI run `49637404108` on `main` (`7fea69a8`).
