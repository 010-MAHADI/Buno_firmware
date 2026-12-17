# Buno Voice & AI Server (`server/`)

This directory runs on your **PC (for M0–M5 local LAN testing)** or a **dedicated small VPS** (never on Lagbe production VPS, and **never flashed to ESP-A or ESP-B**).

It wraps the open-source [`xinnan-tech/xiaozhi-esp32-server`](https://github.com/xinnan-tech/xiaozhi-esp32-server) (MIT):
- **Main Profile (Buno default):** Your own server
  - **LLM:** Gemini (`GeminiLLM`, default) or GPT (`OpenAILLM`, switch via `BUNO_LLM=OpenAILLM`).
  - **ASR (Bangla + English):** OpenAI Whisper (`OpenaiASR` + `whisper-1`), optional Groq Whisper (`GroqASR` + `whisper-large-v3-turbo`). **Never use SenseVoice/FunASR for Bangla.**
  - **TTS:** EdgeTTS — `bn-BD-PradeepNeural` default (Bangla male), pitch in Hz (`EDGE_PITCH`) independent of rate (`EDGE_RATE`) so raising pitch does not speed up speech. Final voice is **not locked**; see `docs/voice_samples/`.
  - **VAD:** SileroVAD; **Memory:** `nomem`; **Intent:** `function_call`.
- **Backup Profile:** Official `xiaozhi.me` server (English-only fallback if your own server is offline).

## How config actually works (important)

Upstream `xiaozhi-esp32-server` does **not** expand `$VAR`/`${VAR}` inside YAML; it loads its bundled `config.yaml` and deep-merges `data/.config.yaml` over it. Docker Compose `environment:` variables alone do **not** populate API keys. So Buno uses a two-step flow:

1. `server/.env` (gitignored, copy from `server/.env.example`) holds real keys and tunables.
2. `python server/render_config.py` substitutes `${VARS}` from `server/.env` into `server/config/.config.yaml.example` and writes the gitignored `server/data/.config.yaml`, which is mounted at `/opt/xiaozhi-esp32-server/data/.config.yaml` in the container.

The renderer:
- refuses to run if `GEMINI_API_KEY` / `OPENAI_API_KEY` are missing or still `your_...` placeholders;
- validates `BUNO_LLM` is `GeminiLLM` or `OpenAILLM`;
- auto-detects `PC_LAN_IP` for `ws://<PC-LAN-IP>:8000/xiaozhi/v1/` (override with `PC_LAN_IP` in `.env`);
- never prints secret values.

## Local PC Quick Start (Same Wi-Fi LAN as ESP-A)

### 1. Prepare `.env` and render the config

```powershell
Copy-Item server/.env.example server/.env
# Edit server/.env and set real GEMINI_API_KEY and OPENAI_API_KEY
python server/render_config.py
```

Check `server/data/.config.yaml` was written (it is gitignored; do not commit it).

### 2. Start the server (Docker — recommended)

Requires Docker Desktop with Compose on the PC (Windows: enable WSL2 first via `wsl --install`, then install Docker Desktop).

```powershell
cd server
docker compose up -d
docker compose logs -f
```

- WebSocket: `ws://<PC-LAN-IP>:8000/xiaozhi/v1/`
- OTA/HTTP: `http://<PC-LAN-IP>:8003/xiaozhi/ota/`

### 2b. Fallback: run upstream from source (no Docker)

Windows source runs are not upstream's primary path (upstream expects Python 3.10 + `ffmpeg`/`libopus` and heavy deps such as `torch`/`onnxruntime`). Sketch:

```powershell
git clone --depth 1 https://github.com/xinnan-tech/xiaozhi-esp32-server.git
cd xiaozhi-esp32-server/main/xiaozhi-server
# Use a Python 3.10 environment (conda recommended by upstream), install ffmpeg + libopus
pip install -r requirements.txt
# Copy Buno's rendered config into place:
Copy-Item "<Buno repo>/server/data/.config.yaml" "data/.config.yaml"
python app.py
```

`SileroVAD` downloads/uses the model directory `models/snakers4_silero-vad` per upstream's config; make sure it exists (upstream ships/downloads it as documented).

### 3. Point ESP-A (`buno-mind`) at the server

During XiaoZhi provisioning / OTA config, set the OTA URL to `http://<YOUR_PC_LAN_IP>:8003/xiaozhi/ota/` (or the direct WebSocket `ws://<YOUR_PC_LAN_IP>:8000/xiaozhi/v1/`). The rendered `server.websocket` already points to the auto-detected LAN IP.

## Switching LLM (Gemini ⇄ GPT)

Edit `server/.env`:

| `BUNO_LLM` | Meaning |
|---|---|
| `GeminiLLM` (default) | Gemini via `google-generativeai`, model `GEMINI_MODEL` (default `gemini-2.5-flash`) |
| `OpenAILLM` | GPT via OpenAI-compatible endpoint, model `OPENAI_MODEL` (default `gpt-4o-mini`) |

Then re-run `python server/render_config.py` and restart the container (`docker compose restart`).

## Switching Bangla ASR to Groq Whisper

In `server/data/.config.yaml` (or the template) set `selected_module.ASR: GroqASR` and put a real `GROQ_API_KEY` in `server/.env` before rendering. Both options use Whisper; neither uses SenseVoice.

## Voice tuning (EdgeTTS)

`EDGE_VOICE`, `EDGE_PITCH` (Hz, e.g. `10`, `20`), `EDGE_RATE` (%, keep `0` when testing pitch) and `EDGE_VOLUME` (%) live in `server/.env`. Upstream builds `rate="+N%"`, `pitch="+NHz"`, `volume="+N%"` separately, so raising pitch does not change speech speed. See `docs/voice_samples/README.md` for candidate audio pairs before choosing a final voice.

## Current local status (2026-12-17)

- `server/render_config.py` and the config template are built and covered by host tests (`tools/tests/test_server_config.py`).
- **Live local server E2E (Bangla + English mic/speaker) has NOT been run on this PC yet:** Docker is not installed, WSL2 is not installed, there is no admin elevation to enable them, and no real `GEMINI_API_KEY`/`OPENAI_API_KEY` exists in the environment or `server/.env`. No latency numbers are claimed until the steps above are run with real keys.
- Report any startup errors from `docker compose logs -f` or `python app.py` so we can fix them.

## Security Rules

- **Never commit** `server/.env`, `server/data/`, or `server/logs/` (all gitignored).
- Keep the server on your **home LAN only** during development (`server.auth.enabled: false` is for LAN dev only).
- Before deploying to a public VPS: enforce TLS (`wss://`), device token auth, firewall rules, and do not expose admin consoles to the open internet.
