# Third-Party Licenses & Clean-Room Policy (`docs/LICENSES.md`)

> **Rule:** Every new library, asset, or code dependency must be checked and recorded here before inclusion. **Never copy GPL code** (`ESP32_Faces`, StackChan `SCServo`, etc.) into `firmware_mind/` or `firmware_body/`.

| Dependency / Source | Usage in Buno | License | Allowed? | Notes / Attribution |
|---|---|---|---|---|
| `78/xiaozhi-esp32` | `firmware_mind/` base (ESP-A) | MIT | Yes | Keep upstream MIT `LICENSE` and copyright notice intact. |
| `78/esp-wifi-connect` v4.0.0 (commit `2b7f8926f3e357a5a52ad5cc95f39669710d63c7`) | Vendored local override at `firmware_mind/main/buno/78__esp-wifi-connect/` (portal HTML, Wi-Fi manager/AP portal) | MIT | Yes | Keep vendored MIT `LICENSE` (Copyright (c) 2024 Terrence); HTML branding patch documented in `docs/PATCHES.md`. |
| `xinnan-tech/xiaozhi-esp32-server` | `server/` backend (PC/VPS) | MIT | Yes | Self-hosted Docker server. |
| `myshell-ai/OpenVoice` V2 (`74a1d147b17a8c3092dd5430504bd83ef6c7eb23`) | Local server voice tone-color conversion (`server/voice_service/`) | MIT | Yes | Runtime installed under `F:\Buno-Tools\OpenVoice`; license notice retained in `server/voice_service/LICENSE.OpenVoice.txt`. Uses the English reference clips only to extract tone color; base TTS determines language pronunciation and accent. |
| PyTorch 2.2.2+cpu | OpenVoice inference runtime (F: drive only) | BSD-3-Clause | Yes | Not vendored or committed. |
| librosa 0.10.2.post1 | OpenVoice reference/audio resampling (F: drive only) | ISC | Yes | Not vendored or committed. |
| SoundFile 0.12.1 | Audio file I/O for OpenVoice (F: drive only) | BSD-3-Clause | Yes | Not vendored or committed. |
| lameenc 1.7.0 | Encode converted audio as MP3 (F: drive only) | LGPL-3.0 | Yes | Not vendored or committed; see its license when redistributing the runtime. |
| `edge-tts` 7.4.2 | Language-aware base TTS (F: drive only for this adapter) | LGPL-3.0 (MIT for `srt.py`) | Yes | Microsoft Edge online TTS client; pitch and rate are separate controls. No library source is vendored. |
| `espressif/esp-idf` (`release/v6.1`) | Both `firmware_mind/` and `firmware_body/` | Apache-2.0 | Yes | Standard Espressif SDK. |
| Espressif `esp-sr` / `esp-dl` / `esp_lcd` | Wake-word, face detection/recognition, ST7789 driver | Espressif / Apache-2.0 (verify bundled model terms) | Verify models | Check individual model licenses in `managed_components` before commercial release. |
| `ESP32_Faces` | **Reference concept only** (8-point eye spline idea) | GPL | **NO CODE COPY** | Study math/concept only; `firmware_body/` renderer is 100% clean-room C/C++. |
| StackChan `SCServo` | **Do not use** | GPL-3.0 | **NO CODE COPY** | Direct ESP-IDF `driver/ledc.h` used for MG90S servos. |
| `otto-robot` board (in XiaoZhi) | **Reference concept only** | Check upstream board LICENSE **[VERIFY]** | Study only | Gait for ESP-B will be written clean-room. |
