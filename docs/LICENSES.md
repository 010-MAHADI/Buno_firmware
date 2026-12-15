# Third-Party Licenses & Clean-Room Policy (`docs/LICENSES.md`)

> **Rule:** Every new library, asset, or code dependency must be checked and recorded here before inclusion. **Never copy GPL code** (`ESP32_Faces`, StackChan `SCServo`, etc.) into `firmware_mind/` or `firmware_body/`.

| Dependency / Source | Usage in Buno | License | Allowed? | Notes / Attribution |
|---|---|---|---|---|
| `78/xiaozhi-esp32` | `firmware_mind/` base (ESP-A) | MIT | Yes | Keep upstream MIT `LICENSE` and copyright notice intact. |
| `xinnan-tech/xiaozhi-esp32-server` | `server/` backend (PC/VPS) | MIT | Yes | Self-hosted Docker server. |
| `espressif/esp-idf` (`release/v6.1`) | Both `firmware_mind/` and `firmware_body/` | Apache-2.0 | Yes | Standard Espressif SDK. |
| Espressif `esp-sr` / `esp-dl` / `esp_lcd` | Wake-word, face detection/recognition, ST7789 driver | Espressif / Apache-2.0 (verify bundled model terms) | Verify models | Check individual model licenses in `managed_components` before commercial release. |
| `ESP32_Faces` | **Reference concept only** (8-point eye spline idea) | GPL | **NO CODE COPY** | Study math/concept only; `firmware_body/` renderer is 100% clean-room C/C++. |
| StackChan `SCServo` | **Do not use** | GPL-3.0 | **NO CODE COPY** | Direct ESP-IDF `driver/ledc.h` used for MG90S servos. |
| `otto-robot` board (in XiaoZhi) | **Reference concept only** | Check upstream board LICENSE **[VERIFY]** | Study only | Gait for ESP-B will be written clean-room. |
