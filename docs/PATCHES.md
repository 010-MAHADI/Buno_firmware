# Upstream XiaoZhi Patches (`docs/PATCHES.md`)

> **Rule:** Never modify upstream `78/xiaozhi-esp32` files directly unless strictly necessary and documented here with reason and upgrade impact.
> Buno's own code belongs in `firmware_mind/main/boards/buno-mind/` and `firmware_mind/main/buno/`.

## Applied Minimal Upstream Integration Edits

| # | File (relative to `firmware_mind/`) | Change | Reason |
|---|---|---|---|
| 1 | `main/Kconfig.projbuild` | Added `BOARD_TYPE_BUNO_MIND` choice entry + `BUNO_*` board guard config options | Required by XiaoZhi custom board registration (`docs/custom-board.md`). |
| 2 | `main/CMakeLists.txt` | Added `CONFIG_BOARD_TYPE_BUNO_MIND` branch (`BOARD_TYPE`) + conditional `main/buno/` sources & include dir | Required to compile `boards/buno-mind` and `buno/` modules when building `buno-mind`. |
