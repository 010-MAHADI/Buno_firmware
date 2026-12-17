# Buno Mind Board (`buno-mind`, ESP-A)

Custom XiaoZhi board definition for **Buno ESP-A "Mind"** (`ESP32-S3 N16R8 DevKitC-1`).

- **Display:** None (`NoDisplay()` — display lives on ESP-B; M2 forwards expressions/status over UART1).
- **Audio (M0):** `NoAudioCodecDuplex` on I2S0 (`16 kHz`, single INMP441 front mic + MAX98357A speaker amp). 4-mic DOA (`I2S1` slave on `GPIO 15`) arrives in M7.
- **Board Guard:** Logs `BUNO_ROLE=buno-mind MAC=...` at boot and halts if flashed to the wrong board (once `CONFIG_BUNO_EXPECTED_MAC` is set and `CONFIG_BUNO_ALLOW_ANY_BOARD=n`).
- **Build:**
  ```bash
  python scripts/build.py buno-mind
  ```
- **PC server address:** Set `CONFIG_OTA_URL` once in this board's `config.json`. The OTA response supplies and persists the WebSocket URL, so do not duplicate the `ws://` address in firmware files. The currently configured OTA server is `http://192.168.1.102:8003/xiaozhi/ota/`; its response should provide `ws://192.168.1.102:8000/xiaozhi/v1/`.
- A previously saved non-empty `ota_url` in NVS takes precedence over this build default. If the device was already provisioned with a different OTA URL, update its Custom OTA URL setting or clear that saved setting before using this default.
- **Flash:** via the `'COM'` USB-C port (`CH343P`) at `0x0`.
