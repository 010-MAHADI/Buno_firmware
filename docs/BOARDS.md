# Buno Boards & Hardware Identity Registry

> **Rule:** Label the two identical ESP32-S3 N16R8 DevKitC-1 boards **"A"** (Mind) and **"B"** (Body) with physical stickers.
> Record each board's factory MAC address during **Milestone M0** so the firmware Board Identity Guard can reject accidental cross-flashing (`WRONG BOARD`).
>
> **Current note (2026-12-31):** Both boards have been flashed during bring-up and Mahadi verified informal hardware operation on 2026-12-27 (A↔B communication, display face/animation long run with no ESP restart, server communication). Formal gates/soak tests and mic/speaker conversation remain pending. MAC readout and strict MAC-guard verification are still pending; `CONFIG_BUNO_ALLOW_ANY_BOARD=y` remains enabled for development. The final robot will use stacked custom PCBs instead of these DevKits.

| Role | Label | Chip | Flash / PSRAM | COM Port (Mahadi PC) | Base MAC Address | Firmware Target | Status |
|---|---|---|---|---|---|---|---|
| ESP-A "Mind" | `A` | ESP32-S3 | 16 MB / 8 MB Octal | `TBD` (flash via `'COM'` port) | `PENDING_M0_READOUT` | `firmware_mind` (`buno-mind`) | Flashed/brought up; informal Dec 27 checks verified by Mahadi; MAC readout + formal gates pending |
| ESP-B "Body" | `B` | ESP32-S3 | 16 MB / 8 MB Octal | `TBD` (flash via `'COM'` port) | `PENDING_M0_READOUT` | `firmware_body` (`buno-body`) | Flashed/brought up; informal Dec 27 checks verified by Mahadi; MAC readout + formal gates pending |

## First Power-On Hardware Safety Reminder

1. Unpowered multimeter check: continuity between `5Vin` and `3V3` MUST be **OPEN**.
2. `IN-OUT` solder pad stays **OPEN** on both boards.
3. `USB-OTG` solder pad stays **OPEN** until camera test (then **CLOSE** on ESP-A only).
4. Always flash via `'COM'` USB-C port (`CH343P`) at `0x0`, with 5V rail **OFF** and pigtail unplugged.
