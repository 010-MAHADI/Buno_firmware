# Buno Voice & AI Server (`server/`)

This directory runs on your **PC (for M0–M5 local LAN testing)** or a **dedicated small VPS** (never on Lagbe production VPS, and **never flashed to ESP-A or ESP-B**).

It wraps the open-source [`xinnan-tech/xiaozhi-esp32-server`](https://github.com/xinnan-tech/xiaozhi-esp32-server) (MIT):
- **Main Profile (Buno default):** Your own server
  - **LLM:** Gemini (`GeminiLLM`, default) or GPT (`OpenAILLM`, switch via `BUNO_LLM=OpenAILLM`). On Windows where Smart App Control blocks native `grpcio`, use `BUNO_LLM=GeminiOpenAILLM` (Google's OpenAI-compatible REST endpoint).
  - **ASR (Bangla + English):** `GeminiASR` (default; clean-room `buno_gemini` provider using Gemini multimodal audio transcription via `GEMINI_API_KEY`/`GEMINI_MODEL`). Optional Whisper providers remain available: `OpenaiASR` (`whisper-1`) and `GroqASR` (`whisper-large-v3-turbo`), selected via `BUNO_ASR`. **Never use SenseVoice/FunASR for Bangla.**
  - **TTS:** Buno's authenticated custom provider calls the local voice service. OpenVoice always converts the language-aware EdgeTTS base (`bn-BD-PradeepNeural` / `en-US-BrianNeural`) with the matching Bangla or English reference. EdgeTTS is never returned unconverted.
  - **Voice selection:** `BUNO_VOICE=main|secondary` selects the matching English + Bangla reference pair. Final approval awaits Mahadi's listening decision.
  - **VAD:** SileroVAD; **Memory:** `nomem`; **Intent:** `function_call`.
- **Backup Profile:** Official `xiaozhi.me` server (English-only fallback if your own server is offline).

## How config actually works (important)

Upstream `xiaozhi-esp32-server` does **not** expand `$VAR`/`${VAR}` inside YAML; it loads its bundled `config.yaml` and deep-merges `data/.config.yaml` over it. Docker Compose `environment:` variables alone do **not** populate API keys. So Buno uses a two-step flow:

1. `server/.env` (gitignored, copy from `server/.env.example`) holds real keys and tunables. Set `BUNO_VOICE_TOKEN` to a random secret of at least 24 characters (for example, generate one with `python -c "import secrets; print(secrets.token_urlsafe(32))"`).
2. `python server/render_config.py` substitutes `${VARS}` from `server/.env` into `server/config/.config.yaml.example` and writes the gitignored `server/data/.config.yaml`, which is mounted at `/opt/xiaozhi-esp32-server/data/.config.yaml` in the container.
3. The server's `BunoVoice` TTS provider posts text to the local authenticated service at `BUNO_VOICE_SERVICE_URL`. Start that service before the Docker server; OpenVoice conversion is mandatory.

The renderer:
- refuses to run if `GEMINI_API_KEY` / `OPENAI_API_KEY` are missing or still `your_...` placeholders;
- validates `BUNO_LLM` (`GeminiLLM`, `GeminiOpenAILLM`, `OpenAILLM`) and `BUNO_ASR` (`GeminiASR`, `OpenaiASR`, `GroqASR`);
- auto-detects `PC_LAN_IP` for `ws://<PC-LAN-IP>:8000/xiaozhi/v1/` (override with `PC_LAN_IP` in `.env`);
- never prints secret values.

## Local PC Quick Start (Same Wi-Fi LAN as ESP-A)

### 1. Prepare `.env` and render the config

```powershell
if (!(Test-Path server/.env)) { Copy-Item server/.env.example server/.env }
# Preserve an existing .env; merge the new BUNO_VOICE_* settings without overwriting secrets.
# Set real API keys and a random BUNO_VOICE_TOKEN in that file.
python server/render_config.py
```

Check `server/data/.config.yaml` was written (it is gitignored; do not commit it).

### 2. Start the voice service

OpenVoice is installed on this PC at `F:\Buno-Tools\OpenVoice`, including its V2 converter checkpoint and an isolated Python environment. Start the service from the repository root in a separate PowerShell window:

```powershell
& 'F:\Buno-Tools\OpenVoice\.venv\Scripts\python.exe' -m server.voice_service.app
```

The service loads all four approved reference tone colors before listening on `BUNO_VOICE_HOST:BUNO_VOICE_PORT` (default `0.0.0.0:8765`) and requires the configured bearer token. Keep the port limited to the trusted LAN/host firewall; never expose it publicly. `/healthz` reports process/model readiness without returning reference audio.

### 3. Start the server (Docker — recommended)

Requires Docker Desktop with Compose on the PC (Windows: enable WSL2 first via `wsl --install`, then install Docker Desktop).

```powershell
cd server
docker compose up -d
docker compose logs -f
```

- WebSocket: `ws://<PC-LAN-IP>:8000/xiaozhi/v1/`
- OTA/HTTP: `http://<PC-LAN-IP>:8003/xiaozhi/ota/`

### 3b. Fallback: run upstream from source (no Docker)

Windows source runs are not upstream's primary path and may be blocked by local application-control policy. This PC's runtime prerequisites are stored only under `F:\Buno-Tools`: `opus.dll` (Xiph libopus from the PyOgg 0.6.14a1 Windows wheel; wheel SHA-256 verified against PyPI) and `ffmpeg.exe` (FFmpeg 9.0.2 bundled with `imageio-ffmpeg` 0.8.2; binary SHA-256 verified). To make both discoverable, add the venv's `Scripts` directory to `PATH` before starting `app.py`:

```powershell
$server = 'F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server'
$env:PATH = "$server\.venv\Scripts;$env:PATH"
$env:TEMP = 'F:\Buno-Tools\tmp'
$env:TMP = 'F:\Buno-Tools\tmp'
Set-Location $server
& "$server\.venv\Scripts\python.exe" app.py
```

Before starting the source server, install Buno's Gemini ASR provider into the checkout (only the two clean-room files are copied; upstream files are not modified):

```powershell
python server/install_asr_provider.py
# or pass --server-dir <path-to-xiaozhi-server> / set BUNO_XIAOZHI_SERVER_DIR
```

`SileroVAD` uses `models/snakers4_silero-vad`. On this PC, the native Opus/FFmpeg checks pass. If Smart App Control blocks Gemini's native `grpcio` `cygrpc` extension, set `BUNO_LLM=GeminiOpenAILLM` in the ignored `server/.env` and rerender. This uses Google's OpenAI-compatible Gemini REST endpoint, not a new final voice, and avoids the blocked native gRPC module. Do not disable or bypass Smart App Control.

### 4. Point ESP-A (`buno-mind`) at the server

During XiaoZhi provisioning / OTA config, set the OTA URL to `http://<YOUR_PC_LAN_IP>:8003/xiaozhi/ota/` (or the direct WebSocket `ws://<YOUR_PC_LAN_IP>:8000/xiaozhi/v1/`). The rendered `server.websocket` already points to the auto-detected LAN IP.

## Switching LLM (Gemini ⇄ GPT)

Edit `server/.env`:

| `BUNO_LLM` | Meaning |
|---|---|
| `GeminiLLM` (default) | Gemini via `google-generativeai`, model `GEMINI_MODEL` (default `gemini-3.5-flash-lite`) |
| `GeminiOpenAILLM` | Gemini through Google's OpenAI-compatible REST endpoint and the existing OpenAI client; avoids importing native `grpcio`. Use this on Windows if Smart App Control blocks `cygrpc`. It still uses `GEMINI_API_KEY` and `GEMINI_MODEL`. |
| `OpenAILLM` | GPT via OpenAI-compatible endpoint, model `OPENAI_MODEL` (default `gpt-4o-mini`) |

Then re-run `python server/render_config.py` and restart the server. Google documents streaming and function calling on its OpenAI-compatible endpoint: <https://ai.google.dev/gemini-api/docs/openai>.

## Switching ASR (GeminiASR / OpenaiASR / GroqASR)

Edit `server/.env`:

| `BUNO_ASR` | Meaning |
|---|---|
| `GeminiASR` (default) | Gemini multimodal audio transcription via `generateContent` using `GEMINI_API_KEY` and `GEMINI_MODEL`; handles Bangla + English in the same request. |
| `OpenaiASR` | OpenAI Whisper (`ASR_MODEL`, default `whisper-1`) via `OPENAI_API_KEY`; requires OpenAI API credits. |
| `GroqASR` | Groq Whisper (`whisper-large-v3-turbo`) via `GROQ_API_KEY`. |

Then re-run `python server/render_config.py` and restart the server. Docker Compose mounts `server/asr_providers/{buno_gemini.py,gemini_asr_core.py}` read-only into the container; source runs need `python server/install_asr_provider.py`. Never select SenseVoice/FunASR for Bangla.

## Voice selection and tuning

- `BUNO_VOICE=main` pairs `Buno_EMO_English_v1.mp3` with `Buno Bangla main voice.mp3`; `secondary` pairs `Buno_voice_2_English.mp3` with `Buno Bangla secondary.mp3`.
- `BUNO_VOICE_ENGINE` is locked to `openvoice`. `edgetts` is only an internal pronunciation-aware base and can never be selected as an unconverted output.
- Only those four files may be used for reference conversion. `render_config.py` rejects alternate paths; do not modify, delete, or add reference files without Mahadi's permission.
- `BUNO_VOICE_BASE_BN=bn-BD-PradeepNeural` and `BUNO_VOICE_BASE_EN=en-US-BrianNeural` are fixed intermediate bases, not the final voice.
- `BUNO_VOICE_PITCH` (`-10..20 Hz`) and `BUNO_VOICE_RATE` (`-20..20%`) are independent EdgeTTS controls; keep rate at `0` while changing pitch. Raising pitch does not change the rate, and the bounded pitch avoids extreme high-pitch/female-sounding settings.
- Reference paths are validated by `render_config.py`. Relative paths are resolved from the repository root.
- After changing `BUNO_VOICE`, re-render the config and restart both the voice-service process and Docker server.

Generate the six comparison clips (three requested lines for each reference voice):

```powershell
& 'F:\Buno-Tools\OpenVoice\.venv\Scripts\python.exe' -m server.voice_service.generate_clone_samples
```

Samples and a factual generation report are written to `docs/voice_samples/clone_test/`. Generation does not lock a voice; Mahadi decides after listening. Each language uses its own role-matched reference. OpenVoice changes tone color only, not the base TTS's pronunciation, accent, or emotion.

## Offline voice fallback

With no Wi-Fi, local wake-word detection, expressions, touch/reflex behavior, and pre-recorded main-voice phrases continue; cloud conversation and fresh TTS do not. The phrase-bank recording list and M10 follow-up are in `docs/STATUS.md`.

## Current local status (2026-12-21)

- `server/render_config.py`, the config template, the Gemini ASR core/adapter, and the provider installer are covered by host tests (`tools/tests/test_server_config.py`, `tools/tests/test_gemini_asr.py`).
- **F-drive runtime restored (no `C:` installs):** OpenVoice venv at `F:\Buno-Tools\OpenVoice\.venv` (V2 converter checkpoint loaded, all approved tone colors), XiaoZhi server venv at `F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server\.venv`, plus staged `opus.dll`/`ffmpeg.exe`. The source server starts with `BUNO_LLM=GeminiOpenAILLM` (no `grpcio`/`cygrpc`) and `GeminiASR`, listens on ports `8000`/`8003`, and advertises OTA at `http://<PC-LAN-IP>:8003/xiaozhi/ota/` with WebSocket `ws://<PC-LAN-IP>:8000/xiaozhi/v1/` (observed `192.168.1.6` during the first component run and `192.168.1.5` after a later restart; the PC uses DHCP, so confirm the current IP in the server log).
- **Live component checks (not a G3 pass):** Gemini text replies through the server provider returned real English and Bangla replies (~1.3-2.4 s); `BunoVoice` returned non-empty `audio/mpeg` from OpenVoice for English (23,196 bytes, 2.90 s) and Bangla (33,018 bytes, 4.13 s); `GeminiASR` (`gemini-3.5-flash-lite`) transcribed English and Bangla reference clips and TTS outputs correctly through the upstream provider wrapper (4.6-7.1 s per clip). **Physical ESP-A mic/speaker E2E, G3 accuracy/latency evaluation, and provider-profile tests on hardware remain pending.**
- **OpenAI Whisper live ASR is blocked:** the OpenAI key authenticates (`/v1/models` HTTP 200) but transcription returns HTTP 429 `insufficient_quota` (`credit_balance_exhausted`). GeminiASR is the main ASR and does not need OpenAI credits; do not claim Whisper was verified. Optional Groq Whisper needs a `GROQ_API_KEY`.
- The F-drive OpenVoice V2 runtime extracts all four approved language/role tone colors; this does not constitute a subjective voice-quality approval or a passed G3 test. Do not copy, display, or commit `server/.env`.
- Report any startup errors from `docker compose logs -f` or `python app.py` so we can fix them.

## Security Rules

- **Never commit** `server/.env`, `server/data/`, or `server/logs/` (all gitignored).
- Keep the server on your **home LAN only** during development (`server.auth.enabled: false` is for LAN dev only).
- Before deploying to a public VPS: enforce TLS (`wss://`), device token auth, firewall rules, and do not expose admin consoles to the open internet.
