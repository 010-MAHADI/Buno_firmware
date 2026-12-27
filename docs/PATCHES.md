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

## Cherry-Picked Upstream Fixes After Pin `8b51b12`

Selected `78/xiaozhi-esp32` fixes after the pinned subtree snapshot `8b51b123bcbc4bd7877f5fcab326fb774bff4f78` were cherry-picked individually onto `ci/upstream-fixes-20261227` and merged to `main` only after green CI. All paths below are relative to `firmware_mind/` (the upstream root mapped into the Buno monorepo). Upstream fixes were applied per item; board-support, deep-sleep, web-search, and docs changes were not taken. No pin files or voice references were changed.

| # | Upstream Commit(s) | Fix | Files (relative to `firmware_mind/`) | Buno Commit / Adaptation Notes |
|---|---|---|---|---|
| 1 | `b3d8faa4298ff558d191ec916d6c0b807490e582` (#2538) | `fix(settings): do not abort when an NVS write fails` | `main/settings.cc`, `main/settings.h`, `scripts/tests/test_settings.py` | `77996cd1c96df897bda56148b4d0a37f69da9efb`; applies cleanly with `firmware_mind/` prefix. |
| 2 | `18a043774e30a45a0202398b78046301bfd2e9af` (#2537), `378a2a94369bef1dd6c3c9ce3e174e6a5d3e19e6` (#2545) | `fix(websocket): validate binary audio frame length; reset websocket before deleting event group` | `main/protocols/websocket_protocol.cc`, `scripts/tests/test_websocket_audio.py`, `scripts/tests/test_websocket_lifecycle.py` | `22b110df9861cc6f4306b7d44e8485686b2d6fc1`; both related websocket fixes squashed into one commit per listed fix item; file matches upstream `378a2a94`. |
| 3 | `ec053274abc7d525ab2e5b29c3508d319de3c2ef` (#2546) | `fix(ota): abort OTA handle when HTTP read fails` | `main/ota.cc`, `scripts/tests/test_ota_abort.py` | `e1821b150b4b5eca866cd5e2dc67b68545c20a12`; only the 3-line OTA-read-abort hunk applied; unrelated upstream timezone/TZ changes between pin and commit parent were intentionally excluded. |
| 4 | `41e3a2821ba31cbf428035fcd0f0092628bce95b` (#2544) | `fix(mcp): read boolean tool arguments with cJSON_IsTrue` | `main/mcp_server.cc`, `scripts/tests/test_mcp_server.py` | `f018ec83d8676531c53eef2530a25742fa3e2509`; applies cleanly with `firmware_mind/` prefix. |
| 5 | `98278d350b9c33695d9a63cadd31254931f83d3a`, `5783d5eae1f999d3a22fa04ab1d178632408bc0e`, `68abb989fbc6a16811254bdc44ea7ecb127c80aa`, `cd126957a7725b6aa556db8d07e4a73071dede99`, `b4d946dbb0d8d0878681a06e84531771316c5cdb`, `03e3dd3ec789b25536efe27380f74dc1bdec5c7b` (#2528 series) | `fix(audio): TTS startup-order and buffering fixes` | `main/application.cc`, `main/application.h`, `scripts/tests/test_tts_startup.py` | `e46cf2c7f7c0374cfc04fc2d14fd756b21959fb3`; all six PR #2528 commits squashed into one commit per listed fix item; files match upstream `03e3dd3e` net diff. |
| 6 | `cff915061f68c6f894394dd68a8363009fb20f98` (#2535) | `fix(audio): reopen Opus decoder after failed open and guard with mutex` | `main/audio/audio_service.cc`, `scripts/tests/test_audio_decoder_reopen.py` | `afc80f96ce7a6428dc434571ecac379e1e63b1c4`; applies cleanly with `firmware_mind/` prefix. |
| 7 | `c2b74ab904fb51523f62ff3268f2f90f8482bc72` (#2479: `839fe64c`, `c754c2d9`, `a5210cff`, `0d055087`) | Wake-word hint fixes | — | **Skipped (already present):** merge `c2b74ab9` is an ancestor of the pinned snapshot `8b51b12`; the wake-word hint code and its tests (`test_startup_wake_word_hint.py`, `test_wake_word_model_id.py`) already match the pinned tree, so there is nothing to cherry-pick. |
