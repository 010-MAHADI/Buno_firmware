from __future__ import annotations

import base64
import json
import pathlib
import tempfile
import unittest
from unittest import mock
import urllib.request

from server import vision_proxy
from tools.vision_test import camera_vision_test


class VisionProxyTests(unittest.TestCase):
    def test_reads_gemini_settings_from_env_without_printing_them(self):
        with tempfile.TemporaryDirectory() as directory:
            env_file = pathlib.Path(directory) / ".env"
            env_file.write_text(
                'GEMINI_API_KEY="fixture-secret"\nGEMINI_MODEL=model-test\n',
                encoding="utf-8",
            )
            self.assertEqual(
                vision_proxy.read_server_settings(env_file),
                ("fixture-secret", "model-test"),
            )

    def test_image_payload_is_jpeg_and_bangla_prompt_is_preserved(self):
        image = b"\xff\xd8\xffjpeg-data"
        prompt = "বাংলায় উত্তর দাও"
        payload = vision_proxy.build_gemini_payload(image, prompt)
        parts = payload["contents"][0]["parts"]
        self.assertEqual(
            base64.b64decode(parts[0]["inline_data"]["data"]), image
        )
        self.assertEqual(parts[0]["inline_data"]["mime_type"], "image/jpeg")
        self.assertEqual(parts[1]["text"], prompt)
        with self.assertRaisesRegex(ValueError, "JPEG"):
            vision_proxy.build_gemini_payload(b"not-jpeg", prompt)

    def test_gemini_response_requires_real_nonempty_text(self):
        self.assertEqual(
            vision_proxy.extract_gemini_answer(
                {
                    "candidates": [
                        {"content": {"parts": [{"text": "  একটি মুখ  "}]}}
                    ]
                }
            ),
            "একটি মুখ",
        )
        with self.assertRaisesRegex(ValueError, "empty answer"):
            vision_proxy.extract_gemini_answer(
                {"candidates": [{"content": {"parts": [{"text": " "}]}}]}
            )

    def test_api_key_is_sent_in_header_not_url_or_body(self):
        image = b"\xff\xd8\xffjpeg-data"
        secret = "fixture-secret"
        api_response = mock.MagicMock()
        api_response.__enter__.return_value.read.return_value = json.dumps(
            {"candidates": [{"content": {"parts": [{"text": "বাস্তব উত্তর"}]}}]}
        ).encode()
        with mock.patch.object(
            urllib.request, "urlopen", return_value=api_response
        ) as urlopen:
            answer = vision_proxy.request_gemini(
                image, "বাংলায় উত্তর", secret, "model-test"
            )
        sent_request = urlopen.call_args.args[0]
        self.assertEqual(answer, "বাস্তব উত্তর")
        self.assertEqual(sent_request.get_header("X-goog-api-key"), secret)
        self.assertNotIn(secret, sent_request.full_url)
        self.assertNotIn(secret.encode(), sent_request.data)

    def test_secret_like_model_output_is_suppressed(self):
        self.assertTrue(
            vision_proxy.answer_contains_credential(
                "model output AIza012345678901234567890123456789", "other-secret"
            )
        )
        self.assertTrue(
            vision_proxy.answer_contains_credential("fixture-secret", "fixture-secret")
        )


class CameraVisionClientTests(unittest.TestCase):
    def test_client_rejects_empty_or_echoed_answers(self):
        with self.assertRaisesRegex(ValueError, "empty answer"):
            camera_vision_test.extract_answer({"response": " "}, "প্রশ্ন")
        with self.assertRaisesRegex(ValueError, "echoed"):
            camera_vision_test.extract_answer(
                {"response": "প্রশ্ন"}, "প্রশ্ন"
            )
        self.assertEqual(
            camera_vision_test.extract_answer(
                {"response": "ছবিতে একটি মুখ আছে"}, "প্রশ্ন"
            ),
            "ছবিতে একটি মুখ আছে",
        )

    def test_client_builds_jpeg_request_and_rejects_non_jpeg(self):
        payload = json.loads(
            camera_vision_test.build_vision_request(
                b"\xff\xd8\xffimage", "বাংলায় বর্ণনা"
            )
        )
        self.assertEqual(base64.b64decode(payload["image_base64"]), b"\xff\xd8\xffimage")
        self.assertEqual(payload["prompt"], "বাংলায় বর্ণনা")
        with self.assertRaisesRegex(ValueError, "JPEG"):
            camera_vision_test.build_vision_request(b"bad", "prompt")


if __name__ == "__main__":
    unittest.main()
