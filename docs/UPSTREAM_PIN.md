# Upstream Repository Pin Tracking (`docs/UPSTREAM_PIN.md`)

| Component | Upstream Repository | Pinned Ref / Tag | Commit SHA | License | Notes |
|---|---|---|---|---|---|
| `firmware_mind/` base | `https://github.com/010-MAHADI/Buno_firmware` (fork of `78/xiaozhi-esp32`) | `main` | `8b51b123bcbc4bd7877f5fcab326fb774bff4f78` | MIT | Added via `git subtree add --prefix=firmware_mind --squash`; updated only deliberately for needed/security fixes. |
| `server/` base | `https://github.com/xinnan-tech/xiaozhi-esp32-server` | `server_latest` (pin digest before VPS deploy) | `TBD` | MIT | Configured in `server/docker-compose.yml`, never flashed to hardware. |
