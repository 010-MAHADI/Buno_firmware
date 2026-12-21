# Buno M5 Server, Custom Voice, and Provider Switch Test Report

**Status:** PENDING hardware/G3 test. Local host/component checks do not replace a
live LAN conversation on the physical boards.
**Target firmware:** `buno-mind 0.6.0` and `buno-body 0.6.0` (protocol `1.0`).
**Release rule:** Do not tag `v0.6.0` or claim M5/G3 verification until this
report passes and the earlier M1-M4 hardware checks/G2 soak are closed.

## 1. Preparation and safety

1. Use matching ESP-A and ESP-B artifacts from the same green CI run for the
   tested commit. Record the commit SHA and CI run ID; do not flash an
   unverified local build.
2. Keep the server runtime and Python environments on `F:\Buno-Tools`; do not
   install packages on `C:`. Never copy, print, or commit `server/.env`,
   `server/data/.config.yaml`, API keys, or the local voice token.
3. Confirm `server/.env` has real `GEMINI_API_KEY` and `OPENAI_API_KEY`, a
   locally generated `BUNO_VOICE_TOKEN` (at least 24 characters), and
   `BUNO_VOICE_SERVICE_URL=http://127.0.0.1:8765/tts`.
4. Run `python server/render_config.py` and confirm the rendered
   `server/data/.config.yaml` (gitignored) selects `GeminiASR` (`type:
   buno_gemini`, the default), `BunoVoice`, `SileroVAD`, `nomem`, and
   `function_call`. To test Whisper instead, set `BUNO_ASR=OpenaiASR` or
   `GroqASR` in `server/.env` and re-render.
5. Start the authenticated OpenVoice service from the repository root:
   `F:\Buno-Tools\OpenVoice\.venv\Scripts\python.exe -m server.voice_service.app`.
   Verify `GET http://127.0.0.1:8765/healthz` reports model readiness.
6. For a source run, install the clean-room Gemini ASR provider into the
   upstream checkout once with `python server/install_asr_provider.py` (or pass
   `--server-dir`). Docker Compose mounts the same two files read-only. Start
   the upstream server from
   `F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server` as documented in
   `server/README.md`, with the F-drive venv first on `PATH` so `opus.dll` and
   `ffmpeg.exe` are found. Keep the LAN-only server off the public internet.
7. Keep both boards on a stable power source with the existing UART1 wiring.
   Do not change any pins or add hardware for M5.

## 2. Server component and G3 checks

- [ ] Confirm the server listens on WebSocket port `8000` and OTA/HTTP port
  `8003`, and `GET http://<PC-LAN-IP>:8003/xiaozhi/ota/` returns the expected
  WebSocket address for the PC's current LAN IP.
- [ ] Confirm a text request through the selected Gemini provider returns a
  real, non-empty reply (not an error placeholder) and record the latency.
- [ ] Confirm a Bangla and an English reply are converted by OpenVoice and
  returned as non-empty `audio/mpeg`; `edgetts` must never be accepted as an
  unconverted output.
- [ ] Test `BUNO_VOICE=main` and `BUNO_VOICE=secondary`, re-rendering and
  restarting both services between changes. Do not modify or add reference
  files; only the four approved references are allowed.
- [ ] Test Bangla and English speech through the live microphone/ASR path with
  `GeminiASR` (default) and record recognized text, latency, and any errors.
  Optionally repeat with `OpenaiASR` (`whisper-1`, needs OpenAI credits) or
  `GroqASR`; never use SenseVoice/FUNASR. Evaluate whether the G3 accuracy
  target is met on representative Bangla and English utterances; keep the raw
  samples/logs outside the repository if they contain personal data.
- [ ] Switch `BUNO_LLM=GeminiOpenAILLM` (REST) and optionally `OpenAILLM` (GPT),
  re-render, restart, and confirm replies still work. Record the model name.
- [ ] Confirm no API key or local voice token appears in committed files,
  server logs intended for sharing, or the rendered config committed anywhere.

## 3. ESP-A provider profile checks (`CUSTOM` <-> `OFFICIAL`)

- [ ] On boot, call `self.buno.get_provider`. Confirm the default active profile
  is `custom` and the URL matches the compiled `CONFIG_OTA_URL` or the saved NVS
  `wifi.ota_url`.
- [ ] Change the server's current LAN IP through
  `self.buno.set_provider` with `profile=custom` and `custom_url=http://<PC-LAN-IP>:8003/xiaozhi/ota/`
  (ask for a reboot). Confirm the call validates the URL, saves the profile and
  URL, clears stale cached `websocket`/`mqtt` OTA namespaces, and reconnects to
  the local server after reboot.
- [ ] Switch to `profile=official` and confirm `get_provider` reports the
  official `https://api.tenclass.net/xiaozhi/ota/` URL. Test the official
  backup smoke-test and confirm it is English-only as documented.
- [ ] Switch back to `profile=custom` and confirm the local server is restored.
  Test that invalid URLs (non-HTTP(S), empty host, whitespace/quotes) and
  unknown profile names are rejected without deleting the saved profile.
- [ ] Edit `ota_url` manually in the Buno Wi-Fi portal and reboot. Confirm the
  explicit valid saved URL wins over the stored profile label and
  `get_provider` reports the corresponding effective profile.
- [ ] Verify on a headset/speaker that a real Bangla and English spoken turn
  gets a spoken reply through the local server, and record end-to-end latency
  and any dropouts. If no network is available, confirm the offline behavior
  remains local-only and fresh cloud replies fail honestly rather than hanging.

## 3b. Local component pre-check (2026-12-21, NOT a G3 pass)

Commits `438db70`/`dbc6042`; CI run `50794510241` passed `Host Tests`,
`Build ESP-A`, and `Build ESP-B`.

The following was verified on the PC only; it does not replace the physical
ESP-A/ESP-B checklist or a G3 accuracy decision:

- Source server started with `BUNO_LLM=GeminiOpenAILLM`,
  `BUNO_ASR=GeminiASR`, `BUNO_VOICE=BunoVoice`, `SileroVAD`, `nomem`,
  `function_call`; ports `8000`/`8003` listened and `/xiaozhi/ota/` returned 200
  with the PC's current LAN WebSocket URL (observed `192.168.1.6` during the
  component run and `192.168.1.5` after a later restart; DHCP can change it).
- Gemini text provider returned real English and Bangla replies (~1.3-2.4 s).
- `BunoVoice` (OpenVoice) returned valid `audio/mpeg` for English and Bangla
  (23,196 / 33,018 bytes; 2.90 / 4.13 s by ffmpeg).
- Configured `GeminiASR` provider (`gemini-3.5-flash-lite`) transcribed English
  and Bangla reference clips and TTS outputs through the upstream
  `speech_to_text_wrapper` (4.6-7.1 s per clip, correct language and wording).
- OpenAI Whisper (`whisper-1`) live ASR was blocked by OpenAI account credits:
  HTTP 429 `insufficient_quota` (`credit_balance_exhausted`). This is a
  provider-account blocker, not a code failure; GeminiASR is the main ASR and
  does not use OpenAI.

## 4. Report template

```text
Milestone: M5
Firmware: mind-v0.6.0 (git SHA: __________)  body-v0.6.0 (git SHA: __________)
CI run: __________
Date/time: __________
Host/OS: __________  PC LAN IP: __________
Server commit (upstream): __________
LLM/ASR/TTS selection: __________

Per-checklist result:
  Server 8000/8003 + OTA reachable: PASS / FAIL / N/A  notes:
  Gemini real reply + latency: PASS / FAIL / N/A  notes:
  OpenVoice TTS Bangla + English (main/secondary): PASS / FAIL / N/A  notes:
  Bangla + English ASR accuracy/latency (GeminiASR default; Whisper optional): PASS / FAIL / N/A  notes:
  LLM switch (Gemini REST / GPT): PASS / FAIL / N/A  notes:
  Provider CUSTOM -> OFFICIAL -> CUSTOM: PASS / FAIL / N/A  notes:
  Portal ota_url precedence: PASS / FAIL / N/A  notes:
  Physical ESP-A conversation (Bangla + English): PASS / FAIL / N/A  notes:

Audio artifacts (paths/sizes, never tokens):
Latency observations:
Errors/retries:
Serial log locations (redacted):
Overall: PASS / FAIL
```

Keep raw serial logs, recordings, and server logs outside the repository if they
contain Wi-Fi names/passwords, API keys, device tokens, or personal speech.
