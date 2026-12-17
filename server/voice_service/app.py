#!/usr/bin/env python3
"""Small authenticated HTTP adapter for Buno's OpenVoice/EdgeTTS engine."""

from __future__ import annotations

import hmac
import json
import logging
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any

from server.render_config import DEFAULT_ENV, resolve_env, validate_voice_settings
from server.voice_service.buno_voice_engine import BunoVoiceEngine, load_engine_from_env

LOGGER = logging.getLogger("buno.voice.http")
MAX_TEXT_CHARS = 8192
MAX_REQUEST_BYTES = MAX_TEXT_CHARS * 4 + 4096
VOICE_ROLES = ("main", "secondary")
VOICE_ENGINES = ("openvoice", "edgetts")


def parse_tts_request(
    payload: Any, default_voice: str, default_engine: str
) -> tuple[str, str, str]:
    if not isinstance(payload, dict):
        raise ValueError("request body must be a JSON object")

    text = payload.get("text")
    if not isinstance(text, str) or not text.strip():
        raise ValueError("text must be a non-empty string")
    if len(text) > MAX_TEXT_CHARS:
        raise ValueError(f"text must be no longer than {MAX_TEXT_CHARS} characters")

    voice = payload.get("voice", default_voice)
    if voice not in VOICE_ROLES:
        raise ValueError(f"voice must be one of {', '.join(VOICE_ROLES)}")

    engine = payload.get("engine", default_engine)
    if engine not in VOICE_ENGINES:
        raise ValueError(f"engine must be one of {', '.join(VOICE_ENGINES)}")

    return text.strip(), voice, engine


def create_handler(engine: BunoVoiceEngine, env: dict[str, str]):
    token = env["BUNO_VOICE_TOKEN"].encode("utf-8")
    selected_voice = env["BUNO_VOICE"]
    selected_engine = env["BUNO_VOICE_ENGINE"]

    class VoiceRequestHandler(BaseHTTPRequestHandler):
        def _send_json(self, status: int, payload: dict[str, Any]) -> None:
            data = json.dumps(payload).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self) -> None:
            if self.path != "/healthz":
                self._send_json(404, {"error": "not found"})
                return
            self._send_json(
                200,
                {
                    "status": "ok",
                    "engine": selected_engine,
                    "voice": selected_voice,
                    "model_loaded": engine.loaded,
                },
            )

        def do_POST(self) -> None:
            if self.path != "/tts":
                self._send_json(404, {"error": "not found"})
                return
            supplied = self.headers.get("Authorization", "")
            expected = b"Bearer " + token
            if not hmac.compare_digest(supplied.encode("utf-8"), expected):
                self._send_json(401, {"error": "unauthorized"})
                return

            try:
                content_length = int(self.headers.get("Content-Length", ""))
                if content_length <= 0 or content_length > MAX_REQUEST_BYTES:
                    raise ValueError("invalid request body size")
                raw = self.rfile.read(content_length)
                payload = json.loads(raw.decode("utf-8"))
                text, voice, selected_engine_name = parse_tts_request(
                    payload, selected_voice, selected_engine
                )
            except (UnicodeDecodeError, json.JSONDecodeError, ValueError) as exc:
                self._send_json(400, {"error": str(exc)})
                return

            try:
                result = engine.synthesize(
                    text,
                    voice=voice,
                    apply_openvoice=(selected_engine_name == "openvoice"),
                    rate=env["BUNO_VOICE_RATE"],
                    volume=env["BUNO_VOICE_VOLUME"],
                    pitch=env["BUNO_VOICE_PITCH"],
                    tau=float(env["BUNO_VOICE_TAU"]),
                )
            except Exception:
                LOGGER.exception("Voice synthesis failed")
                self._send_json(502, {"error": "voice synthesis failed; see service log"})
                return

            self.send_response(200)
            self.send_header("Content-Type", "audio/mpeg")
            self.send_header("Content-Length", str(len(result.audio)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(result.audio)

        def log_message(self, fmt: str, *args: Any) -> None:
            LOGGER.info("%s - %s", self.address_string(), fmt % args)

    return VoiceRequestHandler


def serve(
    env: dict[str, str] | None = None,
    engine: BunoVoiceEngine | None = None,
) -> None:
    config = resolve_env(DEFAULT_ENV) if env is None else env
    validate_voice_settings(config)
    voice_engine = engine or load_engine_from_env(env=config)
    if config["BUNO_VOICE_ENGINE"] == "openvoice":
        voice_engine.load()
    host = config["BUNO_VOICE_HOST"]
    port = int(config["BUNO_VOICE_PORT"])
    server = ThreadingHTTPServer((host, port), create_handler(voice_engine, config))
    LOGGER.info("Buno voice service listening on %s:%d", host, port)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        LOGGER.info("Stopping Buno voice service")
    finally:
        server.server_close()


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    serve()
