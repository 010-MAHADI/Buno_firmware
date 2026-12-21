"""Host tests for Buno's clean-room Gemini ASR provider and installer."""

from __future__ import annotations

import asyncio
import base64
import importlib
import logging
import pathlib
import sys
import tempfile
import types
import unittest
from types import SimpleNamespace
from unittest import mock

from server.asr_providers import gemini_asr_core as core
from server.install_asr_provider import PROVIDER_FILES, install_provider

ROOT = pathlib.Path(__file__).resolve().parents[2]
PROVIDER_DIR = ROOT / "server" / "asr_providers"


def _load_adapter_module():
    """Load buno_gemini.py with minimal stubs for upstream-only imports."""
    fake_base = types.ModuleType("core.providers.asr.base")

    class FakeBase:
        pass

    fake_base.ASRProviderBase = FakeBase
    fake_dto = types.ModuleType("core.providers.asr.dto.dto")
    fake_dto.InterfaceType = SimpleNamespace(NON_STREAM="non_stream")
    # CI's host-test image does not install the upstream server's requests
    # dependency; the adapter only needs a patchable ``post`` attribute.
    fake_requests = types.ModuleType("requests")
    fake_requests.post = mock.Mock()

    class FakeLogger:
        def __init__(self):
            self._logger = logging.getLogger("buno.test.gemini_asr")

        def bind(self, **_kwargs):
            return self

        def info(self, message):
            self._logger.info(message)

        def error(self, message):
            self._logger.error(message)

    fake_logger = types.ModuleType("config.logger")
    fake_logger.setup_logging = lambda: FakeLogger()

    stubs = {
        "core": types.ModuleType("core"),
        "core.providers": types.ModuleType("core.providers"),
        "core.providers.asr": types.ModuleType("core.providers.asr"),
        "core.providers.asr.base": fake_base,
        "core.providers.asr.dto": types.ModuleType("core.providers.asr.dto"),
        "core.providers.asr.dto.dto": fake_dto,
        "config": types.ModuleType("config"),
        "config.logger": fake_logger,
        "requests": fake_requests,
    }
    for name in ("core", "core.providers", "core.providers.asr", "core.providers.asr.dto", "config"):
        stubs[name].__path__ = []
    with mock.patch.dict(sys.modules, stubs):
        sys.modules.pop("server.asr_providers.buno_gemini", None)
        return importlib.import_module("server.asr_providers.buno_gemini")


class GeminiAsrCoreTests(unittest.TestCase):
    def test_endpoint_building_rejects_empty_model_and_bad_scheme(self):
        self.assertEqual(
            core.gemini_endpoint(None, "gemini-3.5-flash-lite"),
            "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.5-flash-lite:generateContent",
        )
        self.assertEqual(
            core.gemini_endpoint("http://127.0.0.1:9999/v1beta/", "m"),
            "http://127.0.0.1:9999/v1beta/models/m:generateContent",
        )
        with self.assertRaisesRegex(ValueError, "model name"):
            core.gemini_endpoint(None, "  ")
        with self.assertRaisesRegex(ValueError, "absolute HTTP"):
            core.gemini_endpoint("file:///tmp/gemini", "m")

    def test_request_body_inlines_base64_audio_without_secrets(self):
        audio = b"RIFFfake-wav"
        body = core.build_generate_content_request(audio, mime_type="audio/wav")
        parts = body["contents"][0]["parts"]
        self.assertEqual(parts[0]["inline_data"]["mime_type"], "audio/wav")
        self.assertEqual(
            base64.b64decode(parts[0]["inline_data"]["data"]), audio
        )
        self.assertEqual(parts[1]["text"], core.DEFAULT_PROMPT)
        self.assertEqual(body["generationConfig"]["temperature"], 0)
        self.assertEqual(
            body["generationConfig"]["maxOutputTokens"], core.MAX_OUTPUT_TOKENS
        )
        self.assertNotIn("api_key", str(body).lower())

        with self.assertRaisesRegex(ValueError, "must not be empty"):
            core.build_generate_content_request(b"")
        with self.assertRaisesRegex(ValueError, "mime_type"):
            core.build_generate_content_request(audio, mime_type="wav")
        with self.assertRaisesRegex(ValueError, "max_output_tokens"):
            core.build_generate_content_request(audio, max_output_tokens=0)

    def test_extract_transcription_joins_text_and_ignores_thought_parts(self):
        response = {
            "candidates": [
                {
                    "content": {
                        "parts": [
                            {"text": "internal reasoning", "thought": True},
                            {"text": " হ্যালো "},
                            {"text": "Buno!"},
                        ]
                    },
                    "finishReason": "STOP",
                }
            ]
        }
        self.assertEqual(core.extract_transcription(response), "হ্যালো Buno!")

    def test_extract_transcription_rejects_blocked_or_empty_responses(self):
        with self.assertRaisesRegex(ValueError, "blocked"):
            core.extract_transcription({"promptFeedback": {"blockReason": "SAFETY"}})
        with self.assertRaisesRegex(ValueError, "no candidates"):
            core.extract_transcription({"candidates": []})
        with self.assertRaisesRegex(ValueError, "finishReason=MAX_TOKENS"):
            core.extract_transcription(
                {
                    "candidates": [
                        {
                            "content": {"parts": [{"text": " ", "thought": False}]},
                            "finishReason": "MAX_TOKENS",
                        }
                    ]
                }
            )
        with self.assertRaisesRegex(ValueError, "JSON object"):
            core.extract_transcription([])  # type: ignore[arg-type]


class GeminiAsrAdapterTests(unittest.TestCase):
    def setUp(self):
        self.adapter = _load_adapter_module()
        self.config = {
            "api_key": "test-only-gemini-key",
            "model_name": "gemini-3.5-flash-lite",
            "base_url": core.DEFAULT_BASE_URL,
            "timeout": 5,
            "max_output_tokens": 128,
            "output_dir": tempfile.gettempdir(),
        }
        self.temp_dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp_dir.cleanup)
        self.wav_path = pathlib.Path(self.temp_dir.name) / "clip.wav"
        self.wav_path.write_bytes(b"RIFFtest-audio")

    def _artifacts(self):
        return SimpleNamespace(
            pcm_bytes=b"\x00\x01\x02\x03",
            temp_path=str(self.wav_path),
            file_path=None,
        )

    def test_provider_requires_api_key(self):
        with self.assertRaisesRegex(ValueError, "GEMINI_API_KEY"):
            self.adapter.ASRProvider(
                {**self.config, "api_key": "your_gemini_api_key_here"}, True
            )

    def test_provider_posts_audio_using_header_key(self):
        response = SimpleNamespace(
            status_code=200,
            text="",
            json=lambda: {
                "candidates": [
                    {
                        "content": {"parts": [{"text": "Hello from Buno"}]},
                        "finishReason": "STOP",
                    }
                ]
            },
        )
        provider = self.adapter.ASRProvider(self.config, True)
        with mock.patch.object(
            self.adapter.requests, "post", return_value=response
        ) as post:
            text, file_path = asyncio.run(
                provider.speech_to_text([b"\x00\x01"], "sess-1", self._artifacts())
            )
        self.assertEqual(text, "Hello from Buno")
        self.assertIsNone(file_path)
        args, kwargs = post.call_args
        self.assertEqual(
            args[0],
            "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.5-flash-lite:generateContent",
        )
        self.assertEqual(kwargs["headers"], {"x-goog-api-key": "test-only-gemini-key"})
        self.assertNotIn("test-only-gemini-key", args[0])
        self.assertEqual(kwargs["timeout"], 5.0)
        parts = kwargs["json"]["contents"][0]["parts"]
        self.assertEqual(
            base64.b64decode(parts[0]["inline_data"]["data"]), b"RIFFtest-audio"
        )

    def test_provider_returns_empty_text_on_http_error_or_empty_artifact(self):
        failure = SimpleNamespace(
            status_code=429, text='{"error": {"message": "quota"}}', json=lambda: {}
        )
        provider = self.adapter.ASRProvider(self.config, True)
        with mock.patch.object(self.adapter.requests, "post", return_value=failure):
            text, file_path = asyncio.run(
                provider.speech_to_text([b"\x00\x01"], "sess-1", self._artifacts())
            )
        self.assertEqual(text, "")
        self.assertIsNone(file_path)

        with mock.patch.object(self.adapter.requests, "post") as post:
            text, file_path = asyncio.run(
                provider.speech_to_text(
                    [], "sess-2", SimpleNamespace(pcm_bytes=b"", temp_path=None, file_path=None)
                )
            )
        self.assertEqual(text, "")
        self.assertIsNone(file_path)
        post.assert_not_called()


class AsrProviderInstallerTests(unittest.TestCase):
    def test_install_copies_only_buno_provider_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            server_dir = pathlib.Path(tmp)
            target = server_dir / "core" / "providers" / "asr"
            target.mkdir(parents=True)
            sentinel = target / "openai.py"
            sentinel.write_text("# upstream file", encoding="utf-8")

            copied = install_provider(server_dir)

            self.assertEqual(
                [path.name for path in copied], list(PROVIDER_FILES)
            )
            for name in PROVIDER_FILES:
                self.assertEqual(
                    (target / name).read_bytes(),
                    (PROVIDER_DIR / name).read_bytes(),
                )
            self.assertEqual(sentinel.read_text(encoding="utf-8"), "# upstream file")

    def test_install_rejects_non_upstream_directory(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaisesRegex(ValueError, "provider directory not found"):
                install_provider(pathlib.Path(tmp))


if __name__ == "__main__":
    unittest.main()
