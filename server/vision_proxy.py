"""Local Gemini image proxy for Buno's laptop camera test."""

from __future__ import annotations

import base64
import binascii
import json
import re
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
ENV_PATH = ROOT / "server" / ".env"
HOST = "127.0.0.1"
PORT = 8765
MAX_IMAGE_BYTES = 5 * 1024 * 1024
MAX_REQUEST_BYTES = ((MAX_IMAGE_BYTES + 2) // 3) * 4 + 16 * 1024
DEFAULT_MODEL = "gemini-3.5-flash-lite"
GEMINI_BASE_URL = "https://generativelanguage.googleapis.com/v1beta/models"
SENSITIVE_TEXT = re.compile(
    r"(?:AIza"
    r"[0-9A-Za-z_-]{20,}|"
    "sk-"
    r"[A-Za-z0-9]{20,}|gh[pousr]_[A-Za-z0-9]{20,})"
)


def read_server_settings(env_path: Path = ENV_PATH) -> tuple[str, str]:
    """Read the Gemini credential and model only from server/.env."""
    values: dict[str, str] = {}
    if env_path.is_file():
        for line in env_path.read_text(encoding="utf-8-sig").splitlines():
            stripped = line.strip()
            if not stripped or stripped.startswith("#") or "=" not in stripped:
                continue
            name, value = stripped.split("=", 1)
            if name.strip() in {"GEMINI_API_KEY", "GEMINI_MODEL"}:
                values[name.strip()] = value.strip().strip("\"'")

    api_key = values.get("GEMINI_API_KEY", "")
    if not api_key or api_key == "your_gemini_api_key_here":
        raise ValueError("GEMINI_API_KEY is missing from server/.env")
    model = values.get("GEMINI_MODEL") or DEFAULT_MODEL
    if not re.fullmatch(r"[A-Za-z0-9._-]+", model):
        raise ValueError("GEMINI_MODEL in server/.env is invalid")
    return api_key, model


def build_gemini_payload(image_bytes: bytes, prompt: str) -> dict[str, Any]:
    if not image_bytes:
        raise ValueError("JPEG image is empty")
    if not image_bytes.startswith(b"\xff\xd8\xff"):
        raise ValueError("Image must be a JPEG")
    if len(image_bytes) > MAX_IMAGE_BYTES:
        raise ValueError("JPEG image exceeds the 5 MiB limit")
    if not prompt.strip():
        raise ValueError("Prompt must not be empty")

    return {
        "contents": [
            {
                "parts": [
                    {
                        "inline_data": {
                            "mime_type": "image/jpeg",
                            "data": base64.b64encode(image_bytes).decode("ascii"),
                        }
                    },
                    {"text": prompt.strip()},
                ]
            }
        ],
        "generationConfig": {"temperature": 0.2, "maxOutputTokens": 256},
    }


def extract_gemini_answer(response: dict[str, Any]) -> str:
    if not isinstance(response, dict):
        raise ValueError("Gemini response is not a JSON object")
    candidates = response.get("candidates") or []
    if not candidates:
        raise ValueError("Gemini returned no answer")
    parts = (candidates[0].get("content") or {}).get("parts") or []
    answer = "\n".join(
        part["text"].strip()
        for part in parts
        if isinstance(part, dict)
        and isinstance(part.get("text"), str)
        and part["text"].strip()
        and not part.get("thought")
    ).strip()
    if not answer:
        raise ValueError("Gemini returned an empty answer")
    return answer


def answer_contains_credential(answer: str, api_key: str) -> bool:
    return (bool(api_key) and api_key in answer) or bool(SENSITIVE_TEXT.search(answer))


def request_gemini(
    image_bytes: bytes, prompt: str, api_key: str, model: str
) -> str:
    payload = json.dumps(
        build_gemini_payload(image_bytes, prompt), ensure_ascii=False
    ).encode("utf-8")
    request = urllib.request.Request(
        f"{GEMINI_BASE_URL}/{model}:generateContent",
        data=payload,
        headers={
            "Content-Type": "application/json",
            "x-goog-api-key": api_key,
        },
        method="POST",
    )
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            result = json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as error:
        raise RuntimeError(f"Gemini returned HTTP {error.code}") from None
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError):
        raise RuntimeError("Gemini request failed") from None
    return extract_gemini_answer(result)


class VisionProxyHandler(BaseHTTPRequestHandler):
    def log_message(self, _format: str, *_args: object) -> None:
        return

    def _send_json(self, status: int, payload: dict[str, str]) -> None:
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self) -> None:
        if self.path == "/health":
            self._send_json(200, {"status": "ok"})
        else:
            self._send_json(404, {"error": "Not found"})

    def do_POST(self) -> None:
        if self.path != "/vision":
            self._send_json(404, {"error": "Not found"})
            return

        try:
            content_length = int(self.headers.get("Content-Length", "0"))
            if content_length <= 0 or content_length > MAX_REQUEST_BYTES:
                raise ValueError("Request size is invalid")
            request_data = json.loads(self.rfile.read(content_length))
            if not isinstance(request_data, dict):
                raise ValueError("Request must be a JSON object")
            image_text = request_data.get("image_base64")
            prompt = request_data.get("prompt")
            if not isinstance(image_text, str) or not isinstance(prompt, str):
                raise ValueError("Request requires image_base64 and prompt")
            image_bytes = base64.b64decode(image_text, validate=True)
            api_key, model = read_server_settings()
            answer = request_gemini(image_bytes, prompt, api_key, model)
            if answer_contains_credential(answer, api_key):
                self._send_json(502, {"error": "Credential-like output was suppressed"})
                return
            self._send_json(200, {"response": answer})
        except (ValueError, binascii.Error, json.JSONDecodeError) as error:
            self._send_json(400, {"error": str(error)})
        except RuntimeError as error:
            self._send_json(502, {"error": str(error)})


def main() -> None:
    server = ThreadingHTTPServer((HOST, PORT), VisionProxyHandler)
    print(f"Buno laptop vision endpoint listening on http://{HOST}:{PORT}/vision")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
