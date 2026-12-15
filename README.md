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
├─ server/                    # Docker setup for xiaozhi-esp32-server (PC / VPS, never flashed)
└─ .github/workflows/         # CI builds, host unit tests, secret scanning, release bundles
```

## Quick Start (Host Tools & Protocol Tests)

```bash
python tools/gen_protocol.py --check
python -m unittest discover -s tools/tests -v
```

See [Plans/Buno_Coding_Plan.md](Plans/Buno_Coding_Plan.md), [Plans/Buno_Pin_Diagram.md](Plans/Buno_Pin_Diagram.md), and [docs/STATUS.md](docs/STATUS.md) for current milestone progress.
