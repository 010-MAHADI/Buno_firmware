"""Host tests for the authenticated Buno voice-service adapter."""

from __future__ import annotations

import json
import threading
import unittest
from http.server import ThreadingHTTPServer
from types import SimpleNamespace
from urllib.error import HTTPError
from urllib.request import Request, urlopen

from server.voice_service.app import create_handler, parse_tts_request
from server.voice_service.buno_voice_engine import (
    detect_language,
    format_edge_pitch,
    format_edge_rate,
    load_engine_from_env,
)


class FakeEngine:
    loaded = True

    def __init__(self):
        self.calls = []

    def synthesize(self, text, **kwargs):
        self.calls.append((text, kwargs))
        return SimpleNamespace(audio=b"mp3-audio", info={})


class VoiceServiceTests(unittest.TestCase):
    def test_request_validation_and_language_detection(self):
        self.assertEqual(
            parse_tts_request(
                {"text": "  হ্যালো  "}, "main", "openvoice"
            ),
            ("হ্যালো", "main", "openvoice"),
        )
        with self.assertRaisesRegex(ValueError, "text must be a non-empty"):
            parse_tts_request({"text": "   "}, "main", "openvoice")
        with self.assertRaisesRegex(ValueError, "voice must be one of"):
            parse_tts_request(
                {"text": "hello", "voice": "other"}, "main", "openvoice"
            )
        self.assertEqual(detect_language("আজ weather সুন্দর"), "bn")
        self.assertEqual(detect_language("Hello, Buno"), "en")

    def test_pitch_and_rate_are_formatted_independently(self):
        self.assertEqual(format_edge_pitch(20), "+20Hz")
        self.assertEqual(format_edge_rate(0), "+0%")

    def test_engine_resolves_relative_references_from_repository_root(self):
        engine = load_engine_from_env(
            env={
                "BUNO_VOICE_REFERENCE_MAIN": "docs/voice_samples/reference/Buno_EMO_English_v1.mp3",
                "BUNO_VOICE_REFERENCE_SECONDARY": "docs/voice_samples/reference/Buno_voice_2_English.mp3",
                "BUNO_VOICE_BASE_BN": "bn-BD-PradeepNeural",
                "BUNO_VOICE_BASE_EN": "en-US-BrianNeural",
            }
        )
        self.assertTrue(engine.config.references["main"].is_file())
        self.assertTrue(engine.config.references["secondary"].is_file())
        self.assertEqual(engine.config.base_voices["bn"], "bn-BD-PradeepNeural")
        self.assertEqual(engine.config.base_voices["en"], "en-US-BrianNeural")

    def test_http_endpoint_requires_token_and_returns_mp3(self):
        engine = FakeEngine()
        env = {
            "BUNO_VOICE": "main",
            "BUNO_VOICE_ENGINE": "edgetts",
            "BUNO_VOICE_TOKEN": "test-only-buno-voice-service-token",
            "BUNO_VOICE_RATE": "0",
            "BUNO_VOICE_PITCH": "20",
            "BUNO_VOICE_VOLUME": "50",
            "BUNO_VOICE_TAU": "0.3",
        }
        server = ThreadingHTTPServer(
            ("127.0.0.1", 0), create_handler(engine, env)
        )
        worker = threading.Thread(target=server.serve_forever)
        worker.start()
        url = f"http://127.0.0.1:{server.server_port}/tts"
        body = json.dumps({"text": "hello", "voice": "secondary"}).encode()
        try:
            with self.assertRaises(HTTPError) as response:
                urlopen(Request(url, data=body, method="POST"), timeout=5)
            self.assertEqual(response.exception.code, 401)

            request = Request(
                url,
                data=body,
                headers={
                    "Authorization": "Bearer " + env["BUNO_VOICE_TOKEN"],
                    "Content-Type": "application/json",
                },
                method="POST",
            )
            with urlopen(request, timeout=5) as response:
                self.assertEqual(response.headers["Content-Type"], "audio/mpeg")
                self.assertEqual(response.read(), b"mp3-audio")
        finally:
            server.shutdown()
            server.server_close()
            worker.join(timeout=5)

        self.assertEqual(len(engine.calls), 1)
        text, options = engine.calls[0]
        self.assertEqual(text, "hello")
        self.assertEqual(options["voice"], "secondary")
        self.assertFalse(options["apply_openvoice"])
        self.assertEqual(options["pitch"], "20")


if __name__ == "__main__":
    unittest.main()
