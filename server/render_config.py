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

SERVER_DIR = pathlib.Path(__file__).resolve().parent
DEFAULT_ENV = SERVER_DIR / ".env"
DEFAULT_TEMPLATE = SERVER_DIR / "config" / ".config.yaml.example"
DEFAULT_OUTPUT = SERVER_DIR / "data" / ".config.yaml"

PLACEHOLDER_RE = re.compile(r"\$\{([A-Za-z_][A-Za-z0-9_]*)(?::-([^}]*))?\}")

DEFAULTS = {
    "BUNO_LLM": "GeminiLLM",
    "GEMINI_MODEL": "gemini-2.5-flash",
    "OPENAI_MODEL": "gpt-4o-mini",
    "ASR_MODEL": "whisper-1",
    "GROQ_API_KEY": "",
    "EDGE_VOICE": "bn-BD-PradeepNeural",
    "EDGE_RATE": "0",
    "EDGE_PITCH": "10",
    "EDGE_VOLUME": "50",
    "HTTP_PROXY_URL": "",
    "HTTPS_PROXY_URL": "",
}

REQUIRED = ("GEMINI_API_KEY", "OPENAI_API_KEY")
ALLOWED_LLM = ("GeminiLLM", "OpenAILLM")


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
    print(f"Wrote {args.output} (API keys redacted, lan_ip={env.get('PC_LAN_IP')}, llm={env.get('BUNO_LLM')})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
