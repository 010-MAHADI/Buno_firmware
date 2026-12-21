# Upstream Repository Pin Tracking (`docs/UPSTREAM_PIN.md`)

| Component | Upstream Repository | Pinned Ref / Tag | Commit SHA | License | Notes |
|---|---|---|---|---|---|
| `firmware_mind/` base | `https://github.com/010-MAHADI/Buno_firmware` (fork of `78/xiaozhi-esp32`) | `main` | `8b51b123bcbc4bd7877f5fcab326fb774bff4f78` | MIT | Added via `git subtree add --prefix=firmware_mind --squash`; updated only deliberately for needed/security fixes. |
| `firmware_mind/main/buno/78__esp-wifi-connect/` | `https://github.com/78/esp-wifi-connect` | `v4.0.0` (`idf_component.yml` `version: 4.0.0`) | `2b7f8926f3e357a5a52ad5cc95f39669710d63c7` | MIT | Vendored local override via `main/idf_component.yml` `override_path`; only portal HTML branding patched (`docs/PATCHES.md`). |
| `server/` base | `https://github.com/xinnan-tech/xiaozhi-esp32-server` | `main` (local source runtime; pin image digest before VPS deploy) | `1c119ce8a73e7b6711ab51a58c3419220905b967` | MIT | Cloned under `F:\Buno-Tools`; configured in `server/docker-compose.yml`, never flashed to hardware. Buno's clean-room Gemini ASR provider is installed into `core/providers/asr/` by `server/install_asr_provider.py` (or mounted read-only by Compose); no upstream files are modified. |
| `myshell-ai/OpenVoice` V2 | `https://github.com/myshell-ai/OpenVoice` | pinned commit | `74a1d147b17a8c3092dd5430504bd83ef6c7eb23` | MIT | Local runtime under `F:\Buno-Tools\OpenVoice`; V2 converter checkpoint in `checkpoints_v2/converter/`; license notice retained in `server/voice_service/LICENSE.OpenVoice.txt`. |
