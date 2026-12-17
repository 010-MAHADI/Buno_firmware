# Upstream XiaoZhi Patches (`docs/PATCHES.md`)

> **Rule:** Never modify upstream `78/xiaozhi-esp32` files directly unless strictly necessary and documented here with reason and upgrade impact.
> Buno's own code belongs in `firmware_mind/main/boards/buno-mind/` and `firmware_mind/main/buno/`.

## Applied Minimal Upstream Integration Edits

| # | File (relative to `firmware_mind/`) | Change | Reason |
|---|---|---|---|
| 1 | `main/Kconfig.projbuild` | Added `BOARD_TYPE_BUNO_MIND` choice entry + `BUNO_*` board guard config options | Required by XiaoZhi custom board registration (`docs/custom-board.md`). |
| 2 | `main/CMakeLists.txt` | Added `CONFIG_BOARD_TYPE_BUNO_MIND` branch (`BOARD_TYPE`) + conditional `main/buno/` sources & include dir | Required to compile `boards/buno-mind` and `buno/` modules when building `buno-mind`. |
| 3 | `main/idf_component.yml` | Replaced the registry-only `78/esp-wifi-connect: ~4.0.0` entry with a pinned `~4.0.0` dependency plus `override_path: buno/78__esp-wifi-connect` | Required so the ESP-A captive portal uses Buno branding instead of the registry component's unbranded assets. |
| 4 | `main/buno/78__esp-wifi-connect/` (vendored from `78/esp-wifi-connect` v4.0.0, commit `2b7f8926f3e357a5a52ad5cc95f39669710d63c7`) | Portal branding only: `assets/wifi_configuration.html` title/heading `Buno Setup`, removed logo icon, white light theme + dark teal accent, all locale titles set to `Buno Setup`; `assets/wifi_configuration_done.html` title/branding matched. No C/C++ logic changes. | Managed components are overwritten by the Component Manager; vendoring a local MIT copy with `override_path` keeps the patch persistent and auditable. Upgrade impact: re-diff against newer `78/esp-wifi-connect` releases and re-apply the HTML branding patch. |

**Not modified (kept upstream untouched):** `main/boards/common/wifi_board.cc` still has its upstream `"Xiaozhi"` default; ESP-A's `boards/buno-mind/buno_mind_board.cc` overrides `StartNetwork()` with the `"Buno"` SSID/hostname prefix and the existing `MakeXiaozhiPortalSettings()` advanced groups (including the optional `ota_url` field).
