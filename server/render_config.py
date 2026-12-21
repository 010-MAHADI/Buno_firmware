#!/usr/bin/env python3
"""Render server/data/.config.yaml from server/.env + the safe YAML template.

Secrets live only in server/.env (gitignored) or the process environment.
The template server/config/.config.yaml.example contains only ${VAR} placeholders
and is safe to commit.

Usage:
    python server/render_config.py [--env-file PATH] [--template PATH] [--output PATH]
"""

from __future__ import annotations

import argparse
import os
import pathlib
import re
import socket
import sys
from urllib.parse import urlparse

SERVER_DIR = pathlib.Path(__file__).resolve().parent
DEFAULT_ENV = SERVER_DIR / ".env"
DEFAULT_TEMPLATE = SERVER_DIR / "config" / ".config.yaml.example"
DEFAULT_OUTPUT = SERVER_DIR / "data" / ".config.yaml"

PLACEHOLDER_RE = re.compile(r"\$\{([A-Za-z_][A-Za-z0-9_]*)(?::-([^}]*))?\}")

DEFAULTS = {
    "BUNO_LLM": "GeminiLLM",
    "GEMINI_MODEL": "gemini-3.5-flash-lite",
    "OPENAI_MODEL": "gpt-4o-mini",
    "BUNO_ASR": "GeminiASR",
    "ASR_MODEL": "whisper-1",
    "GROQ_API_KEY": "",
    "BUNO_VOICE": "main",
    "BUNO_VOICE_ENGINE": "openvoice",
    "BUNO_VOICE_SERVICE_URL": "http://127.0.0.1:8765/tts",
    "BUNO_VOICE_TOKEN": "",
    "BUNO_VOICE_REFERENCE_MAIN_EN": "docs/voice_samples/reference/Buno_EMO_English_v1.mp3",
    "BUNO_VOICE_REFERENCE_MAIN_BN": "docs/voice_samples/reference/Buno Bangla main voice.mp3",
    "BUNO_VOICE_REFERENCE_SECONDARY_EN": "docs/voice_samples/reference/Buno_voice_2_English.mp3",
    "BUNO_VOICE_REFERENCE_SECONDARY_BN": "docs/voice_samples/reference/Buno Bangla secondary.mp3",
    "BUNO_OPENVOICE_DIR": r"F:\Buno-Tools\OpenVoice",
    "BUNO_VOICE_BASE_BN": "bn-BD-PradeepNeural",
    "BUNO_VOICE_BASE_EN": "en-US-BrianNeural",
    "BUNO_VOICE_RATE": "0",
    "BUNO_VOICE_PITCH": "0",
    "BUNO_VOICE_VOLUME": "50",
    "BUNO_VOICE_TAU": "0.3",
    "BUNO_VOICE_TTS_TIMEOUT": "120",
    "BUNO_VOICE_HOST": "0.0.0.0",
    "BUNO_VOICE_PORT": "8765",
    "HTTP_PROXY_URL": "",
    "HTTPS_PROXY_URL": "",
}

REQUIRED = ("GEMINI_API_KEY", "OPENAI_API_KEY")
ALLOWED_LLM = ("GeminiLLM", "GeminiOpenAILLM", "OpenAILLM")
ALLOWED_ASR = ("GeminiASR", "OpenaiASR", "GroqASR")
ALLOWED_VOICES = ("main", "secondary")
ALLOWED_VOICE_ENGINES = ("openvoice",)
VOICE_REFERENCE_FILES = {
    "BUNO_VOICE_REFERENCE_MAIN_EN": "Buno_EMO_English_v1.mp3",
    "BUNO_VOICE_REFERENCE_MAIN_BN": "Buno Bangla main voice.mp3",
    "BUNO_VOICE_REFERENCE_SECONDARY_EN": "Buno_voice_2_English.mp3",
    "BUNO_VOICE_REFERENCE_SECONDARY_BN": "Buno Bangla secondary.mp3",
}


def _voice_reference_path(value: str) -> pathlib.Path:
    path = pathlib.Path(value).expanduser()
    if not path.is_absolute():
        path = SERVER_DIR.parent / path
    return path.resolve()


def validate_voice_settings(env: dict[str, str]) -> None:
    """Validate the selected voice backend and both source reference files."""
    voice = env.get("BUNO_VOICE", "")
    if voice not in ALLOWED_VOICES:
        raise ValueError(f"BUNO_VOICE must be one of {', '.join(ALLOWED_VOICES)}")

    engine = env.get("BUNO_VOICE_ENGINE", "")
    if engine not in ALLOWED_VOICE_ENGINES:
        raise ValueError(
            f"BUNO_VOICE_ENGINE must be one of {', '.join(ALLOWED_VOICE_ENGINES)}"
        )

    for name, expected in (
        ("BUNO_VOICE_BASE_BN", "bn-BD-PradeepNeural"),
        ("BUNO_VOICE_BASE_EN", "en-US-BrianNeural"),
    ):
        if env.get(name) != expected:
            raise ValueError(f"{name} must be {expected}")

    token = env.get("BUNO_VOICE_TOKEN", "").strip()
    if len(token) < 24 or "your_" in token.lower() or "replace_" in token.lower():
        raise ValueError(
            "BUNO_VOICE_TOKEN must be a locally generated secret of at least 24 characters"
        )

    for name, filename in VOICE_REFERENCE_FILES.items():
        raw_path = env.get(name, "").strip()
        if not raw_path:
            raise ValueError(f"{name} must point to {filename}")
        path = _voice_reference_path(raw_path)
        expected = (
            SERVER_DIR.parent / "docs" / "voice_samples" / "reference" / filename
        ).resolve()
        if path != expected:
            raise ValueError(
                f"{name} is locked to the approved reference file {expected}"
            )
        if not path.is_file():
            raise ValueError(f"{name} does not exist: {path}")

    service_url = urlparse(env.get("BUNO_VOICE_SERVICE_URL", ""))
    if service_url.scheme not in ("http", "https") or not service_url.netloc:
        raise ValueError("BUNO_VOICE_SERVICE_URL must be an absolute HTTP(S) URL")

    for name, low, high in (
        ("BUNO_VOICE_RATE", -20, 20),
        ("BUNO_VOICE_PITCH", -10, 20),
        ("BUNO_VOICE_VOLUME", 0, 100),
    ):
        try:
            value = int(env.get(name, ""))
        except ValueError as exc:
            raise ValueError(f"{name} must be an integer") from exc
        if not low <= value <= high:
            raise ValueError(f"{name} must be between {low} and {high}")

    try:
        tau = float(env.get("BUNO_VOICE_TAU", ""))
        timeout = int(env.get("BUNO_VOICE_TTS_TIMEOUT", ""))
        port = int(env.get("BUNO_VOICE_PORT", ""))
    except ValueError as exc:
        raise ValueError("BUNO_VOICE_TAU, BUNO_VOICE_TTS_TIMEOUT and BUNO_VOICE_PORT must be numeric") from exc
    if not 0 < tau <= 1:
        raise ValueError("BUNO_VOICE_TAU must be greater than 0 and at most 1")
    if not 1 <= timeout <= 600:
        raise ValueError("BUNO_VOICE_TTS_TIMEOUT must be between 1 and 600 seconds")
    if not 1 <= port <= 65535:
        raise ValueError("BUNO_VOICE_PORT must be between 1 and 65535")


def parse_env_file(path: pathlib.Path) -> dict[str, str]:
    """Parse a simple KEY=VALUE .env file (no shell expansion)."""
    values: dict[str, str] = {}
    if not path.exists():
        return values
    for lineno, raw in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("export "):
            line = line[7:].strip()
        if "=" not in line:
            raise ValueError(f"{path}:{lineno}: expected KEY=VALUE")
        key, value = line.split("=", 1)
        key = key.strip()
        value = value.strip()
        if len(value) >= 2 and value[0] == value[-1] and value[0] in ("'", '"'):
            value = value[1:-1]
        if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", key):
            raise ValueError(f"{path}:{lineno}: invalid variable name {key!r}")
        values[key] = value
    return values


def detect_lan_ip() -> str:
    """Best-effort local LAN IP (never sends packets)."""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.connect(("8.8.8.8", 80))
            ip = sock.getsockname()[0]
            if ip and not ip.startswith("127."):
                return ip
    except OSError:
        pass
    try:
        ip = socket.gethostbyname(socket.gethostname())
        if ip and not ip.startswith("127."):
            return ip
    except OSError:
        pass
    return "127.0.0.1"


def resolve_env(env_file: pathlib.Path | None) -> dict[str, str]:
    env = dict(DEFAULTS)
    file_values = parse_env_file(env_file) if env_file is not None else {}
    # Process environment wins over .env so CI/shell overrides work.
    for key, value in file_values.items():
        env[key] = value
    for key in list(env.keys()) + list(REQUIRED) + ["PC_LAN_IP"]:
        if key in os.environ and os.environ[key] != "":
            env[key] = os.environ[key]
    if not env.get("PC_LAN_IP"):
        env["PC_LAN_IP"] = detect_lan_ip()
    return env


def render_template(template_text: str, env: dict[str, str]) -> str:
    """Substitute ${VAR} / ${VAR:-default} placeholders; validate required values."""
    for key in REQUIRED:
        if not env.get(key) or "your_" in env[key].lower():
            raise ValueError(f"Missing {key}: set it in server/.env (copy server/.env.example)")
    if (env.get("BUNO_LLM") or "GeminiLLM") not in ALLOWED_LLM:
        raise ValueError(f"BUNO_LLM must be one of {', '.join(ALLOWED_LLM)}")
    if (env.get("BUNO_ASR") or "GeminiASR") not in ALLOWED_ASR:
        raise ValueError(f"BUNO_ASR must be one of {', '.join(ALLOWED_ASR)}")
    validate_voice_settings(env)

    def replace(match: re.Match[str]) -> str:
        name, default = match.group(1), match.group(2)
        if name in env:
            # Empty values are valid for optional keys (e.g. GROQ_API_KEY, proxy URLs).
            return env[name]
        if default is not None:
            return default
        raise ValueError(f"Template references ${{{name}}} but it is not set")

    rendered = PLACEHOLDER_RE.sub(replace, template_text)
    if "${" in rendered:
        raise ValueError("Unresolved ${...} placeholder remains after rendering")
    return rendered


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Render Buno server/data/.config.yaml")
    parser.add_argument("--env-file", type=pathlib.Path, default=DEFAULT_ENV)
    parser.add_argument("--template", type=pathlib.Path, default=DEFAULT_TEMPLATE)
    parser.add_argument("--output", type=pathlib.Path, default=DEFAULT_OUTPUT)
    args = parser.parse_args(argv)

    template_text = args.template.read_text(encoding="utf-8")
    try:
        env = resolve_env(args.env_file)
        rendered = render_template(template_text, env)
    except ValueError as exc:
        print(f"render_config: {exc}", file=sys.stderr)
        return 1

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(rendered, encoding="utf-8", newline="\n")
    # Never print secret values.
    print(
        f"Wrote {args.output} (secrets redacted, lan_ip={env.get('PC_LAN_IP')}, "
        f"llm={env.get('BUNO_LLM')}, asr={env.get('BUNO_ASR')})"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
