# Buno Boards & Hardware Identity Registry

> **Rule:** Label the two identical ESP32-S3 N16R8 DevKitC-1 boards **"A"** (Mind) and **"B"** (Body) with physical stickers.
> Record each board's factory MAC address during **Milestone M0** so the firmware Board Identity Guard can reject accidental cross-flashing (`WRONG BOARD`).

| Role | Label | Chip | Flash / PSRAM | COM Port (Mahadi PC) | Base MAC Address | Firmware Target | Status |
|---|---|---|---|---|---|---|---|
| ESP-A "Mind" | `A` | ESP32-S3 | 16 MB / 8 MB Octal | `TBD` (flash via `'COM'` port) | `PENDING_M0_READOUT` | `firmware_mind` (`buno-mind`) | Waiting M0 flash |
| ESP-B "Body" | `B` | ESP32-S3 | 16 MB / 8 MB Octal | `TBD` (flash via `'COM'` port) | `PENDING_M0_READOUT` | `firmware_body` (`buno-body`) | Waiting M0 flash |

## First Power-On Hardware Safety Reminder

1. Unpowered multimeter check: continuity between `5Vin` and `3V3` MUST be **OPEN**.
2. `IN-OUT` solder pad stays **OPEN** on both boards.
3. `USB-OTG` solder pad stays **OPEN** until camera test (then **CLOSE** on ESP-A only).
4. Always flash via `'COM'` USB-C port (`CH343P`) at `0x0`, with 5V rail **OFF** and pigtail unplugged.
