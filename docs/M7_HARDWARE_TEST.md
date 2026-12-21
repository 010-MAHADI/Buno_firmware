# Buno M7 Hardware Test — Two-Mic Left/Right DOA

**Status:** PENDING hardware test. Synthetic stereo tests and firmware CI do not pass G1.
**Latest M7 firmware CI:** run `50832156187` for commit `506fead` passed host tests (including the compiled DOA harness on Linux), ESP-A build, and ESP-B build.
**Scope:** ESP-A left/right INMP441 capture and gaze requests to ESP-B. M6 camera/face work is deferred and is not part of this test.
**Release rule:** Do not claim G1 passed or create a release tag until physical capture, alignment, direction, gaze, and continuous-operation results are recorded and reviewed.

## 1. Preparation and wiring

1. Use artifacts from the latest green CI run and record the commit SHA and run ID. Flash ESP-A with `buno-mind-firmware` at `0x0`; use a compatible ESP-B firmware with `GAZE_SET` support.
2. Power off before wiring. Use two INMP441 microphones at the left/right headphone-circle positions, both powered from 3.3 V with common ground:
   - Left mic: `L/R=GND`, `SD=GPIO6` (I2S0 RX).
   - Right mic: `L/R=GND`, `SD=GPIO15` (I2S1 slave RX).
   - Both share `BCLK=GPIO5` and `WS=GPIO4`.
   - Keep all other pin assignments unchanged. Do not connect microphone pins to 5 V.
3. Keep the existing MAX98357A and speaker wiring unchanged. Start with low speaker volume to limit acoustic feedback.
4. Connect ESP-A and ESP-B UART1 as already wired (`921,600` baud). Record board identities and confirm there is no reset loop or I2S initialization error.
5. Keep credentials, Wi-Fi names/passwords, API keys, and tokens out of logs and the report.

## 2. Capture and direction checks

- [ ] Confirm the left GPIO6 stream still feeds XiaoZhi's mono AFE/wake-word/ASR path.
- [ ] Place a low-volume sound source near the left mic, then near the right mic. Repeat each side at least 10 times from the same distance and record correct, incorrect, and unknown classifications.
- [ ] Confirm ESP-A sends gaze updates only after two consecutive stable direction blocks; left maps to negative gaze X and right to positive gaze X.
- [ ] Confirm the eyes on ESP-B follow left and right gaze requests, and a center source returns gaze toward center.
- [ ] Confirm low-confidence and out-of-window captures do not generate a new directional gaze request.
- [ ] Repeat direction checks while speaker playback is active at a safe low volume; record any false detections caused by echo.
- [ ] Run a 30-minute capture/playback observation and record audio gaps, I2S read warnings, resets, or gaze oscillation.

The implementation currently searches ±8 samples and rejects a best lag at the search boundary; normalized-correlation confidence cutoff is 0.55 and two consecutive blocks are required. These are provisional software settings, not measured hardware limits. Record observed lag/confidence where available; do not treat host synthetic signals as physical alignment evidence.

## 3. Test report template

```text
Milestone: M7 / G1
Firmware commit SHA: __________
CI run ID: __________
Date/time: __________
ESP-A board/MAC label: __________
ESP-B board/MAC label: __________
Mic placement and spacing: __________
Power source: __________

Left source trials: correct ___ / 10, incorrect ___, unknown ___
Right source trials: correct ___ / 10, incorrect ___, unknown ___
Center trials: ________________________________
Playback-active trials: _______________________
Observed lag/confidence: ______________________
Gaze response: ________________________________
30-minute run: PASS / FAIL; gaps/warnings/resets: __________
AFE/wake-word regression: PASS / FAIL / N/A

Serial log excerpts (redact credentials/tokens):
Failures and notes:
Overall G1: PENDING REVIEW / PASS / FAIL
```

Keep raw logs outside the repository if they contain private data. A completed host test or CI build alone is not a G1 pass.
