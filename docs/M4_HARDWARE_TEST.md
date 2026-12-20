# Buno M4 Hardware Test Report — Expressions, Clips, Mood, Sound, Lip-Sync

**Status:** PENDING hardware test. An ESP-IDF firmware build and physical-board validation have not been completed.
**Target firmware:** `buno-mind 0.5.0` and `buno-body 0.5.0` (protocol `1.0`).
**Release rule:** Do not tag `v0.5.0` or claim M4/G2 hardware verification until this report passes and the earlier M1–M3 hardware checks/G2 soak are closed.

## 1. Preparation and safety

1. Use matching ESP-A and ESP-B artifacts from the same green CI run for the tested commit. Record the commit SHA and CI run ID; do not flash an unverified local build.
2. Flash the matching merged binary to each board through its **COM** USB-C port at `0x0`. Confirm the MAC identity guard and board role in each boot log.
3. Keep the existing UART1 wiring and 1 kΩ series resistors. Do not change any pins or attach new hardware for M4.
4. Connect the ESP-A speaker/amp and use the locked **COM** port for serial logs. Keep both boards on a stable power source; stop immediately if a board resets repeatedly, overheats, or the speaker produces sustained clipping.
5. Do not edit or replace any approved voice reference. The generated expression sounds are procedural effects, not voice assets.

## 2. Expression, clip, and lip-sync checks

- [ ] Confirm the ESP-B display renders all 36 bases at intensities 1–3 and modifiers NONE/TALKING/TIRED/BOUNCY/BASHFUL. Look for clipped geometry, unreadable expressions, or stale state after a transition.
- [ ] Use `self.buno.set_expression` for representative old and new bases, including neutral, happy, laughing, shocked, crying, sleepy, dizzy, low-battery, and charging.
- [ ] Confirm each expression starts one associated `CLIP_PLAY`; the timeline animates and returns to the expected state when a one-shot ends.
- [ ] Test all four clip variants for several bases and each ambient clip (IDs 145–150) using `self.buno.play_clip`.
- [ ] During live TTS, verify the mouth follows `MOUTH_LEVEL` and closes within the existing 100 ms stale/stop window. Confirm expression and clip animation do not suppress lip-sync.
- [ ] Call `self.buno.get_mood` before and after a touch, motion event, speech turn, and expression change. Confirm the five bounded values change and gradually decay; note that face identity and real-time clock effects are not part of this v1 test.

## 3. Mapped sound checks

- [ ] For each tested clip, observe one ESP-B `SOUND_REQ` with the clip's mapped ID and a valid volume. Confirm no PCM or encoded audio is sent over UART1.
- [ ] Listen on the ESP-A speaker for the matching short effect while the ESP-B expression/clip is active.
- [ ] Explicitly test Laughing (clips 13–16 → `GIGGLE`), Shocked (33–36 → `ELECTRIC_SHOCK`), and Crying (65–68 → `CRYING_WAIL`).
- [ ] Spot-check neutral, happy, sad, angry, sleepy, and charging mappings against the table in `docs/STATUS.md`.
- [ ] Confirm invalid clip/sound requests are rejected and a full sound queue reports a drop rather than blocking UART receive.
- [ ] Repeat expression changes while TTS is active. Record whether the sound is audible, whether speech remains intelligible, and any queueing/overlap issues.

## 4. Two-hour soak

- [ ] Run the expression/clip/mood/lip-sync workload for 2 continuous hours, including periodic mapped sounds and touch events.
- [ ] Record resets, watchdogs, UART disconnects, missed/late sounds, display stalls, and any lip-sync delay. Capture serial logs from both boards with credentials/tokens removed.
- [ ] Record free/minimum heap and task stack high-water marks at start, 30-minute intervals, and end if available.
- [ ] Confirm the link-loss safe state and recovery once during the soak; do not connect or enable servos for this test.

## 5. Report template

```text
Milestone: M4
Firmware: mind-v0.5.0 (git SHA: __________)  body-v0.5.0 (git SHA: __________)
CI run: __________
Date/time: __________
Boards: ESP-A __________ / ESP-B __________
Power: USB / battery (voltage: ______)   Wi-Fi: connected / offline
Speaker/amp: __________

Per-checklist result:
  36x3x5 expressions: PASS / FAIL / N/A  notes:
  150 clips and timelines: PASS / FAIL / N/A  notes:
  SOUND_REQ mapping/playback: PASS / FAIL / N/A  notes:
  TTS lip-sync and stop behavior: PASS / FAIL / N/A  notes:
  Mood inputs/decay: PASS / FAIL / N/A  notes:
  Two-hour soak: PASS / FAIL / N/A  notes:

Sound overlap/latency observations:
Resets, watchdogs, UART errors:
Heap/stack snapshots:
Serial log locations (redacted):
Failures/retries:
Overall: PASS / FAIL
```

Keep raw serial logs outside the repository if they contain Wi-Fi names/passwords, API keys, or device tokens.
