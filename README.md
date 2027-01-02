# Buno — Smart Desktop Companion Robot

**Buno** is an EMO-inspired bilingual (Bangla + English) smart desktop companion robot built on **two ESP32-S3 N16R8** boards (**ESP-A "Mind"** + **ESP-B "Body"**) running **ESP-IDF v6.x (`release/v6.1`)**.

## Repository Structure

```text
.
├─ AGENTS.md                  # Mandatory AI & engineering workflow rules
├─ Plans/                     # Master product, coding, and pin plans
├─ docs/                      # Living status, board MACs, decisions, patches, licenses
├─ shared/protocol/           # Single source of truth for A<->B UART1 protocol (protocol.yaml)
├─ tools/                     # Protocol generator, host tests, laptop_mind.py, fake_body.py
├─ firmware_mind/             # ESP-A "Mind" (78/xiaozhi-esp32 fork + boards/buno-mind + buno/)
├─ firmware_body/             # ESP-B "Body" (standalone ESP-IDF project buno-body)
├─ server/                    # Self-hosted xiaozhi-esp32-server setup (PC / VPS, never flashed; no Docker requirement for Mahadi's setup)
└─ .github/workflows/         # CI builds, host unit tests, secret scanning, release bundles
```

## Current Locked Direction (2027-01-02)

- **ESP-A "Mind":** two INMP441 mics (left `GPIO6`/I2S0, right `GPIO15`/I2S1), MAX98357A (`GPIO7` DOUT, `GPIO16` `AMP_SD`), bare LDR on `GPIO10` (BH1750/auto-brightness code removed 2027-01-02; filtered ADC1_CH9 with named constants in `firmware_mind/main/buno/light_logic.h`), single-phrase `"buno"` MultiNet wake word (`mn6_en`, threshold 20) with `"Hi ESP"` fallback.
- **ESP-B "Body":** final display is a bare 2.01" `240x296` ST7789P3 landscape panel behind black acrylic (the 240x240 module is prototype only); ESP-B `GPIO1` is reserved for unconfirmed headset sense. No Wi-Fi/BT compiled. Soft sleep turns off the backlight and pauses IMU/ToF/BMP280 polling while direct touch/drop GPIO reads stay live.
- **Final hardware:** Emo-size body (depth `64.81 mm`, height `65.6 mm`, width `72 mm`) with stacked custom PCB (target `64x57 mm`, max `65x58 mm`, corners `R>=4 mm`), mandatory bulk+decoupling caps; coil/skateboard dock normal charging with USB-C backup/fast (exact Qi module unconfirmed); DVP camera fallback dropped (USB UVC only; M6 deferred). Light behaviour (implemented 2027-01-02; real-LDR calibration pending hardware): sudden light/dark = scared/startled + small sound + limb twitch (15 s cooldown); prolonged dark = yawn, sleepy slow-blink, gradual sleep; idle 12 min (10–15 min window) = display off/some sensors off; wake by `"Buno"` or top touch even in dark; soft sleep, not deep sleep. Expression + matching sound together; `sound_id` append-only.
- **Status:** M5 not closed (auto-fallback/auto-return not implemented), M7 two-mic software CI-green with hardware/G1 pending, M6 deferred; own server first with Gemini default/GPT switchable; voice approval withheld (`clone_test/` rejected Dec 27, four references locked). See `docs/STATUS.md` and `docs/DECISIONS.md`.

## Quick Start (Host Tools & Protocol Tests)

```bash
python tools/gen_protocol.py --check
python -m unittest discover -s tools/tests -v
```

See [Plans/Buno_Coding_Plan.md](Plans/Buno_Coding_Plan.md), [Plans/Buno_Pin_Diagram.md](Plans/Buno_Pin_Diagram.md), and [docs/STATUS.md](docs/STATUS.md) for current milestone progress.
