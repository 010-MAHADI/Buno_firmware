# Upstream Repository Pin Tracking (`docs/UPSTREAM_PIN.md`)

| Component | Upstream Repository | Pinned Ref / Tag | Commit SHA | License | Notes |
|---|---|---|---|---|---|
| `firmware_mind/` base | `https://github.com/010-MAHADI/Buno_firmware` (fork of `78/xiaozhi-esp32`) | `main` | `8b51b123bcbc4bd7877f5fcab326fb774bff4f78` | MIT | Added via `git subtree add --prefix=firmware_mind --squash`; updated only deliberately for needed/security fixes. |
| `firmware_mind/main/buno/78__esp-wifi-connect/` | `https://github.com/78/esp-wifi-connect` | `v4.0.0` (`idf_component.yml` `version: 4.0.0`) | `2b7f8926f3e357a5a52ad5cc95f39669710d63c7` | MIT | Vendored local override via `main/idf_component.yml` `override_path`; only portal HTML branding patched (`docs/PATCHES.md`). |
| `server/` base | `https://github.com/xinnan-tech/xiaozhi-esp32-server` | `server_latest` (pin digest before VPS deploy) | `TBD` | MIT | Configured in `server/docker-compose.yml`, never flashed to hardware. |
