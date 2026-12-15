# Buno Voice & AI Server (`server/`)

This directory runs on your **PC (for M0–M5 local LAN testing)** or a **dedicated small VPS** (never on Lagbe production VPS, and **never flashed to ESP-A or ESP-B**).

It wraps the open-source [`xinnan-tech/xiaozhi-esp32-server`](https://github.com/xinnan-tech/xiaozhi-esp32-server) (MIT) minimal Docker setup:
- **Main Profile (Buno default):** Your own server (`Gemini` default LLM, `GPT` switchable, Bangla + English ASR via Gemini/Whisper, Bangla TTS via EdgeTTS/Azure `bn-BD` + pitch tuning).
- **Backup Profile:** Official `xiaozhi.me` server (English-only fallback if your own server is offline).

## Local PC Quick Start (Same Wi-Fi LAN as ESP-A)

1. Copy `.env.example` to `server/.env` and set `GEMINI_API_KEY` (and `OPENAI_API_KEY` if switching to GPT).
2. Copy `server/config/.config.yaml.example` to `server/data/.config.yaml` and fill in your local module settings per upstream `xiaozhi-esp32-server` docs.
3. Start the container:
   ```bash
   cd server
   docker compose up -d
   docker compose logs -f
   ```
4. Point ESP-A (`buno-mind`) OTA/WebSocket URL during provisioning to `http://<YOUR_PC_LAN_IP>:8003/xiaozhi/ota/` (or `ws://<YOUR_PC_LAN_IP>:8000/xiaozhi/v1/`).

## Security Rules
- **Never commit** `server/.env` or `server/data/` (both are gitignored).
- Keep the server on your **home LAN only** during development.
- Before deploying to a public VPS: enforce TLS (`wss://`), device token auth, firewall rules, and do not expose admin consoles to the open internet.
