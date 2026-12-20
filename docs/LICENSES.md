# Third-Party Licenses & Clean-Room Policy (`docs/LICENSES.md`)

> **Rule:** Every new library, asset, or code dependency must be checked and recorded here before inclusion. **Never copy GPL code** (`ESP32_Faces`, StackChan `SCServo`, etc.) into `firmware_mind/` or `firmware_body/`.

| Dependency / Source | Usage in Buno | License | Allowed? | Notes / Attribution |
|---|---|---|---|---|
| `78/xiaozhi-esp32` | `firmware_mind/` base (ESP-A) | MIT | Yes | Keep upstream MIT `LICENSE` and copyright notice intact. |
| `78/esp-wifi-connect` v4.0.0 (commit `2b7f8926f3e357a5a52ad5cc95f39669710d63c7`) | Vendored local override at `firmware_mind/main/buno/78__esp-wifi-connect/` (portal HTML, Wi-Fi manager/AP portal) | MIT | Yes | Keep vendored MIT `LICENSE` (Copyright (c) 2024 Terrence); HTML branding patch documented in `docs/PATCHES.md`. |
| `xinnan-tech/xiaozhi-esp32-server` | `server/` backend (PC/VPS) | MIT | Yes | Self-hosted Docker server. |
| OpenAI Python client 2.8.1 | XiaoZhi `OpenAILLM` and `GeminiOpenAILLM` REST provider | Apache-2.0 | Yes | Host-only server dependency under `F:\Buno-Tools`; no package source is vendored or committed. |
| PyOgg 0.6.14a1 Windows wheel (PyPI; `Zuzu-Typ/PyOgg`) | Temporary F-drive carrier used to obtain the Windows Opus runtime DLL | Unlicense | Yes | Wheel SHA-256 verified against PyPI metadata (`40f79b288b3a667309890885f4cf53371163b7dae17eb17567fb24ab467eca26`); remove the package after extracting only `opus.dll`. |
| Xiph `libopus` (`opus.dll`, supplied in the PyOgg Windows wheel) | Native codec loaded by `opuslib_next` for local Windows server audio | BSD-3-Clause | Yes | Runtime path `F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server\.venv\Scripts\opus.dll`; SHA-256 `5FA25B62F72F880ACF420120D8CA32D31997620CADAAB26AE798D13355012D1B`. Keep under `F:\Buno-Tools`; do not commit it. The Xiph libraries bundled alongside it are not retained in the server runtime. |
| `imageio-ffmpeg` 0.8.2 / bundled FFmpeg 9.0.2 (Gyan essentials build) | Local Windows source-server executable prerequisite | BSD-2-Clause wrapper; GPL-3.0 FFmpeg binary | Yes, host-only | PyPI Windows wheel SHA-256 `c5d528e1daa9c17c71d7a600c31e1a0983ca739a20dd014159b2b7431b0b1ea7`; runtime `ffmpeg.exe` SHA-256 `3256173F3F8BFFD7DF12227C68ADF68025EDB1832273A9530688A7BB1ED8EDEC`. Keep under `F:\Buno-Tools`, do not commit or include in firmware. |
| `myshell-ai/OpenVoice` V2 (`74a1d147b17a8c3092dd5430504bd83ef6c7eb23`) | Local server voice tone-color conversion (`server/voice_service/`) | MIT | Yes | Runtime installed under `F:\Buno-Tools\OpenVoice`; license notice retained in `server/voice_service/LICENSE.OpenVoice.txt`. Uses the English reference clips only to extract tone color; base TTS determines language pronunciation and accent. |
| PyTorch 2.2.2+cpu | OpenVoice inference runtime (F: drive only) | BSD-3-Clause | Yes | Not vendored or committed. |
| librosa 0.10.2.post1 | OpenVoice reference/audio resampling (F: drive only) | ISC | Yes | Not vendored or committed. |
| SoundFile 0.12.1 | Audio file I/O for OpenVoice (F: drive only) | BSD-3-Clause | Yes | Not vendored or committed. |
| lameenc 1.7.0 | Encode converted audio as MP3 (F: drive only) | LGPL-3.0 | Yes | Not vendored or committed; see its license when redistributing the runtime. |
| `edge-tts` 7.4.2 | Language-aware base TTS (F: drive only for this adapter) | LGPL-3.0 (MIT for `srt.py`) | Yes | Microsoft Edge online TTS client; pitch and rate are separate controls. No library source is vendored. |
| `espressif/esp-idf` (`release/v6.1`) | Both `firmware_mind/` and `firmware_body/` | Apache-2.0 | Yes | Standard Espressif SDK. |
| `pkolt/vl53l0x` v1.0.0 (ESP Component Registry; `https://github.com/pkolt/vl53l0x-esp-idf`) | `firmware_body/` VL53L0X ToF driver (ESP-B obstacle/edge sensing) | MIT wrapper; ST VL53L0X API core BSD-3-Clause-style ST license | Yes | Managed component dependency in `firmware_body/main/idf_component.yml` (requires ESP-IDF >=6.0); downloaded into gitignored `managed_components/`, not vendored. Keep upstream notices in component package. |
| Espressif `esp-sr` / `esp-dl` / `esp_lcd` | Wake-word, face detection/recognition, ST7789 driver | Espressif / Apache-2.0 (verify bundled model terms) | Verify models | Check individual model licenses in `managed_components` before commercial release. |
| `ESP32_Faces` | **Reference concept only** (8-point eye spline idea) | GPL | **NO CODE COPY** | Study math/concept only; `firmware_body/` renderer is 100% clean-room C/C++. |
| StackChan `SCServo` | **Do not use** | GPL-3.0 | **NO CODE COPY** | Direct ESP-IDF `driver/ledc.h` used for MG90S servos. |
| `otto-robot` board (in XiaoZhi) | **Reference concept only** | Check upstream board LICENSE **[VERIFY]** | Study only | Gait for ESP-B will be written clean-room. |
