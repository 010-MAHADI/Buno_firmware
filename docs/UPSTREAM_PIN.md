# Upstream Repository Pin Tracking (`docs/UPSTREAM_PIN.md`)

| Component | Upstream Repository | Pinned Ref / Tag | Commit SHA | License | Notes |
|---|---|---|---|---|---|
| `firmware_mind/` base | `https://github.com/010-MAHADI/Buno_firmware` (fork of `78/xiaozhi-esp32`) | `main` | `8b51b123bcbc4bd7877f5fcab326fb774bff4f78` | MIT | Added via `git subtree add --prefix=firmware_mind --squash`; updated only deliberately for needed/security fixes. Post-pin cherry-picks listed below (see `docs/PATCHES.md`); never wholesale-sync upstream because Buno is a monorepo and `firmware_mind` is a squash subtree. |
| `firmware_mind/main/buno/78__esp-wifi-connect/` | `https://github.com/78/esp-wifi-connect` | `v4.0.0` (`idf_component.yml` `version: 4.0.0`) | `2b7f8926f3e357a5a52ad5cc95f39669710d63c7` | MIT | Vendored local override via `main/idf_component.yml` `override_path`; only portal HTML branding patched (`docs/PATCHES.md`). |
| `server/` base | `https://github.com/xinnan-tech/xiaozhi-esp32-server` | `main` (local source runtime; pin image digest before VPS deploy) | `1c119ce8a73e7b6711ab51a58c3419220905b967` | MIT | Cloned under `F:\Buno-Tools`; configured in `server/docker-compose.yml`, never flashed to hardware. Buno's clean-room Gemini ASR provider is installed into `core/providers/asr/` by `server/install_asr_provider.py` (or mounted read-only by Compose); no upstream files are modified. |
| `myshell-ai/OpenVoice` V2 | `https://github.com/myshell-ai/OpenVoice` | pinned commit | `74a1d147b17a8c3092dd5430504bd83ef6c7eb23` | MIT | Local runtime under `F:\Buno-Tools\OpenVoice`; V2 converter checkpoint in `checkpoints_v2/converter/`; license notice retained in `server/voice_service/LICENSE.OpenVoice.txt`. |

## Post-Pin Cherry-Picks (`firmware_mind/`)

The base pin remains `8b51b123bcbc4bd7877f5fcab326fb774bff4f78`; upstream `78/xiaozhi-esp32` was inspected at `main` `5bfdc4ca78e62425e5ca4620452d0d3a91e4a09d` on 2026-12-27. Only the selected fixes after the pin were cherry-picked, one commit per fix, with paths adapted to `firmware_mind/` on branch `ci/upstream-fixes-20261227` (merged to `main` only after green CI):

- Applied: #2538 (`b3d8faa4`, settings NVS write failures), #2537/#2545 (`18a04377` + `378a2a94`, websocket binary frame validation and teardown order), #2546 (`ec053274`, OTA abort on HTTP read error — only the 3-line abort hunk, excluding unrelated timezone changes), #2544 (`41e3a282`, MCP boolean args), #2528 series (`98278d35`..`03e3dd3e`, TTS startup ordering/buffering), and #2535 (`cff91506`, Opus decoder reopen + mutex).
- Skipped: #2479 wake-word hint fixes — already ancestors of pin `8b51b12` and present in `firmware_mind/` (existing hint/model-id tests match the pin).
- Not taken: board-support, deep-sleep, web-search, and docs changes. No pins or the four voice references changed. Full details and upstream/Buno commit hashes are in `docs/PATCHES.md`.
