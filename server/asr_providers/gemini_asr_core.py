"""Pure helpers for Buno's clean-room Gemini multimodal ASR provider.

Gemini's ``generateContent`` endpoint accepts inline audio and can transcribe
both Bangla and English without a separate Whisper service. This module has no
upstream XiaoZhi imports so it can be host-tested directly.
"""

from __future__ import annotations

import base64
from typing import Any

DEFAULT_BASE_URL = "https://generativelanguage.googleapis.com/v1beta"
DEFAULT_MODEL = "gemini-3.5-flash-lite"
DEFAULT_PROMPT = (
    "Transcribe the speech in this audio exactly in its original language "
    "(Bangla or English). Return only the transcribed text, with no explanation."
)
MAX_OUTPUT_TOKENS = 512


def gemini_endpoint(base_url: str | None, model: str) -> str:
    """Build the ``generateContent`` URL for ``model`` without any credentials."""
    resolved_model = (model or "").strip()
    if not resolved_model:
        raise ValueError("Gemini ASR model name must not be empty")
    base = (base_url or DEFAULT_BASE_URL).strip().rstrip("/")
    if not base.startswith(("https://", "http://")):
        raise ValueError("Gemini ASR base_url must be an absolute HTTP(S) URL")
    return f"{base}/models/{resolved_model}:generateContent"


def build_generate_content_request(
    audio_bytes: bytes,
    mime_type: str = "audio/wav",
    prompt: str = DEFAULT_PROMPT,
    max_output_tokens: int = MAX_OUTPUT_TOKENS,
) -> dict[str, Any]:
    """Build an inline-audio Gemini transcription request body."""
    if not audio_bytes:
        raise ValueError("audio_bytes must not be empty")
    if not mime_type or "/" not in mime_type:
        raise ValueError("mime_type must look like audio/wav")
    if not prompt or not prompt.strip():
        raise ValueError("prompt must not be empty")
    if max_output_tokens <= 0:
        raise ValueError("max_output_tokens must be positive")

    encoded = base64.b64encode(audio_bytes).decode("ascii")
    return {
        "contents": [
            {
                "role": "user",
                "parts": [
                    {
                        "inline_data": {
                            "mime_type": mime_type,
                            "data": encoded,
                        }
                    },
                    {"text": prompt.strip()},
                ],
            }
        ],
        "generationConfig": {
            "temperature": 0,
            "maxOutputTokens": int(max_output_tokens),
        },
    }


def extract_transcription(response: dict[str, Any]) -> str:
    """Extract plain transcript text, ignoring thought parts and diagnostics."""
    if not isinstance(response, dict):
        raise ValueError("Gemini ASR response must be a JSON object")

    prompt_feedback = response.get("promptFeedback") or {}
    if prompt_feedback.get("blockReason"):
        raise ValueError(
            f"Gemini ASR prompt blocked: {prompt_feedback['blockReason']}"
        )

    candidates = response.get("candidates") or []
    if not candidates:
        raise ValueError("Gemini ASR returned no candidates")

    candidate = candidates[0] or {}
    content = candidate.get("content") or {}
    parts = content.get("parts") or []
    texts: list[str] = []
    for part in parts:
        if not isinstance(part, dict) or part.get("thought"):
            continue
        text = part.get("text")
        if isinstance(text, str) and text.strip():
            texts.append(text.strip())

    transcript = " ".join(texts).strip()
    if not transcript:
        finish_reason = candidate.get("finishReason") or "UNKNOWN"
        raise ValueError(
            f"Gemini ASR returned no transcript (finishReason={finish_reason})"
        )
    return transcript
