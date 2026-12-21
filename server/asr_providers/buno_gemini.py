"""Clean-room Gemini multimodal ASR adapter for the local XiaoZhi server.

Install this module (and ``gemini_asr_core.py``) into the upstream
``core/providers/asr/`` directory, then select ``GeminiASR`` with
``type: buno_gemini`` in the rendered config. Audio is sent inline to Gemini
with the API key in the ``x-goog-api-key`` header so keys never appear in URLs
or error messages.
"""

from __future__ import annotations

import asyncio
import os
import time
from typing import List, Optional, Tuple

import requests

from config.logger import setup_logging
from core.providers.asr.base import ASRProviderBase
from core.providers.asr.dto.dto import InterfaceType

from .gemini_asr_core import (
    DEFAULT_BASE_URL,
    DEFAULT_MODEL,
    DEFAULT_PROMPT,
    MAX_OUTPUT_TOKENS,
    build_generate_content_request,
    extract_transcription,
    gemini_endpoint,
)

TAG = __name__
logger = setup_logging()

DEFAULT_TIMEOUT_SECONDS = 60.0
MAX_RESPONSE_CHARS = 300


class ASRProvider(ASRProviderBase):
    def __init__(self, config: dict, delete_audio_file: bool):
        super().__init__()
        self.interface_type = InterfaceType.NON_STREAM
        self.api_key = (
            config.get("api_key") or os.environ.get("GEMINI_API_KEY") or ""
        ).strip()
        if not self.api_key or "your_" in self.api_key.lower():
            raise ValueError("GeminiASR requires a real GEMINI_API_KEY / api_key")

        self.model_name = (config.get("model_name") or DEFAULT_MODEL).strip()
        self.base_url = (config.get("base_url") or DEFAULT_BASE_URL).strip()
        self.prompt = (config.get("prompt") or DEFAULT_PROMPT).strip()
        try:
            self.timeout = float(config.get("timeout", DEFAULT_TIMEOUT_SECONDS))
            self.max_output_tokens = int(
                config.get("max_output_tokens", MAX_OUTPUT_TOKENS)
            )
        except (TypeError, ValueError) as exc:
            raise ValueError(
                "GeminiASR timeout and max_output_tokens must be numeric"
            ) from exc
        if self.timeout <= 0:
            raise ValueError("GeminiASR timeout must be positive")
        if self.max_output_tokens <= 0:
            raise ValueError("GeminiASR max_output_tokens must be positive")

        self.output_dir = config.get("output_dir", "tmp/")
        self.delete_audio_file = delete_audio_file
        os.makedirs(self.output_dir, exist_ok=True)
        self._endpoint = gemini_endpoint(self.base_url, self.model_name)

    def requires_file(self) -> bool:
        return True

    def prefers_temp_file(self) -> bool:
        return True

    def _transcribe_wav(self, wav_path: str) -> str:
        with open(wav_path, "rb") as audio_file:
            audio_bytes = audio_file.read()
        body = build_generate_content_request(
            audio_bytes,
            mime_type="audio/wav",
            prompt=self.prompt,
            max_output_tokens=self.max_output_tokens,
        )
        response = requests.post(
            self._endpoint,
            headers={"x-goog-api-key": self.api_key},
            json=body,
            timeout=self.timeout,
        )
        if response.status_code != 200:
            body_preview = (response.text or "").strip()[:MAX_RESPONSE_CHARS]
            raise RuntimeError(
                f"Gemini ASR HTTP {response.status_code}: {body_preview}"
            )
        return extract_transcription(response.json())

    async def speech_to_text(
        self, opus_data: List[bytes], session_id: str, artifacts=None
    ) -> Tuple[Optional[str], Optional[str]]:
        file_path = artifacts.file_path if artifacts is not None else None
        if artifacts is None or not artifacts.pcm_bytes:
            return "", file_path
        wav_path = artifacts.temp_path or artifacts.file_path
        if not wav_path or not os.path.exists(wav_path):
            logger.bind(tag=TAG).error(
                "Gemini ASR has no temporary WAV artifact to transcribe"
            )
            return "", file_path

        started = time.monotonic()
        try:
            text = await asyncio.to_thread(self._transcribe_wav, wav_path)
            elapsed = time.monotonic() - started
            logger.bind(tag=TAG).info(
                f"Gemini ASR ({self.model_name}) {elapsed:.2f}s chars={len(text)}"
            )
            return text, file_path
        except Exception as exc:  # noqa: BLE001 - ASR failures return empty text
            logger.bind(tag=TAG).error(
                f"Gemini ASR failed: {type(exc).__name__}: {exc}"
            )
            return "", file_path
