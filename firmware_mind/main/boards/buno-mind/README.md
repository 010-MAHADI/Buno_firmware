# Buno Mind Board (`buno-mind`, ESP-A)

Custom XiaoZhi board definition for **Buno ESP-A "Mind"** (`ESP32-S3 N16R8 DevKitC-1`).

- **Display:** None (`NoDisplay()` — display lives on ESP-B; M2 forwards expressions/status over UART1).
- **Audio (M0/M7):** M0 uses one INMP441 on I2S0. M7 pairs the left mic on GPIO6/I2S0 with the right mic on GPIO15/I2S1 slave for left/right DOA; the GPIO6 mono stream remains the XiaoZhi AFE input. MAX98357A playback remains on I2S0. M6 camera is deferred and not implemented.
- **Board Guard:** Logs `BUNO_ROLE=buno-mind MAC=...` at boot and halts if flashed to the wrong board (once `CONFIG_BUNO_EXPECTED_MAC` is set and `CONFIG_BUNO_ALLOW_ANY_BOARD=n`).
- **Build:**
  ```bash
  python scripts/build.py buno-mind
  ```
- **PC server address:** Set `CONFIG_OTA_URL` once in this board's `config.json`. The OTA response supplies and persists the WebSocket URL, so do not duplicate the `ws://` address in firmware files. The currently configured OTA server is `http://192.168.1.102:8003/xiaozhi/ota/`; its response should provide `ws://192.168.1.102:8000/xiaozhi/v1/`.
- A previously saved non-empty `ota_url` in NVS takes precedence over this build default. If the device was already provisioned with a different OTA URL, update its Custom OTA URL setting or clear that saved setting before using this default.
- **Flash:** via the `'COM'` USB-C port (`CH343P`) at `0x0`.
