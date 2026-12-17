"""Host tests for server/render_config.py (no PyYAML or network required)."""

from __future__ import annotations

import importlib.util
import os
import pathlib
import re
import tempfile
import unittest
from unittest import mock

ROOT = pathlib.Path(__file__).resolve().parents[2]
RENDER_SCRIPT = ROOT / "server" / "render_config.py"
TEMPLATE = ROOT / "server" / "config" / ".config.yaml.example"
ENV_EXAMPLE = ROOT / "server" / ".env.example"

FAKE_KEYS = {
    "GEMINI_API_KEY": "fake-gemini-key-for-test",
    "OPENAI_API_KEY": "fake-openai-key-for-test",
}
FAKE_VOICE_TOKEN = "test-only-buno-voice-service-token"


def load_render_module():
    spec = importlib.util.spec_from_file_location("buno_render_config", RENDER_SCRIPT)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


def valid_env():
    module = load_render_module()
    env = dict(module.DEFAULTS)
    env.update(FAKE_KEYS)
    env["BUNO_VOICE_TOKEN"] = FAKE_VOICE_TOKEN
    env["PC_LAN_IP"] = "192.168.1.50"
    return env


class ServerConfigTests(unittest.TestCase):
    def setUp(self):
        self.mod = load_render_module()

    def test_env_example_has_required_placeholders(self):
        values = self.mod.parse_env_file(ENV_EXAMPLE)
        for key in (
            "GEMINI_API_KEY",
            "OPENAI_API_KEY",
            "BUNO_LLM",
            "BUNO_VOICE",
            "BUNO_VOICE_ENGINE",
            "BUNO_VOICE_TOKEN",
            "BUNO_VOICE_REFERENCE_MAIN",
            "BUNO_VOICE_REFERENCE_SECONDARY",
            "EDGE_VOICE",
            "EDGE_PITCH",
        ):
            self.assertIn(key, values)
        # Placeholder values must be rejected until the user fills in real keys.
        clean_env = {k: v for k, v in os.environ.items() if k not in FAKE_KEYS and k != "PC_LAN_IP"}
        with mock.patch.dict(os.environ, clean_env, clear=True):
            resolved = self.mod.resolve_env(ENV_EXAMPLE)
        with self.assertRaises(ValueError):
            self.mod.render_template(TEMPLATE.read_text(encoding="utf-8"), resolved)

    def test_env_parsing_quotes_export_and_comments(self):
        with tempfile.TemporaryDirectory() as tmp:
            env_path = pathlib.Path(tmp) / ".env"
            env_path.write_text(
                "# comment\n"
                "export GEMINI_API_KEY='abc123'\n"
                'OPENAI_API_KEY="def456"\n'
                "BUNO_LLM=OpenAILLM\n"
                "EMPTY=\n",
                encoding="utf-8",
            )
            values = self.mod.parse_env_file(env_path)
        self.assertEqual(values["GEMINI_API_KEY"], "abc123")
        self.assertEqual(values["OPENAI_API_KEY"], "def456")
        self.assertEqual(values["BUNO_LLM"], "OpenAILLM")
        self.assertEqual(values["EMPTY"], "")

    def test_env_parsing_rejects_malformed_line(self):
        with tempfile.TemporaryDirectory() as tmp:
            env_path = pathlib.Path(tmp) / ".env"
            env_path.write_text("NOT_A_PAIR\n", encoding="utf-8")
            with self.assertRaises(ValueError):
                self.mod.parse_env_file(env_path)

    def test_render_gemini_default(self):
        template = TEMPLATE.read_text(encoding="utf-8")
        env = valid_env()
        rendered = self.mod.render_template(template, env)
        self.assertNotIn("${", rendered)
        self.assertIn("LLM: GeminiLLM", rendered)
        self.assertIn("ASR: OpenaiASR", rendered)
        self.assertIn("TTS: BunoVoice", rendered)
        self.assertIn("type: custom", rendered)
        self.assertIn('voice: "main"', rendered)
        self.assertIn('engine: "openvoice"', rendered)
        self.assertIn("api_key: fake-gemini-key-for-test", rendered)
        self.assertIn("api_key: fake-openai-key-for-test", rendered)
        self.assertIn("ws://192.168.1.50:8000/xiaozhi/v1/", rendered)
        self.assertIn("voice: bn-BD-PradeepNeural", rendered)
        # SenseVoice/FunASR must never be selected or configured for Bangla ASR.
        self.assertNotIn("ASR: FunASR", rendered)
        self.assertNotIn("FunASR:", rendered)
        self.assertNotIn("SenseVoiceASR", rendered)
        self.assertNotIn("selected_module.ASR: FunASR", rendered)

    def test_render_llm_switch_to_gpt(self):
        template = TEMPLATE.read_text(encoding="utf-8")
        env = valid_env()
        env["PC_LAN_IP"] = "10.0.0.7"
        env["BUNO_LLM"] = "OpenAILLM"
        env["OPENAI_MODEL"] = "gpt-4.1-mini"
        rendered = self.mod.render_template(template, env)
        self.assertIn("LLM: OpenAILLM", rendered)
        self.assertIn('model_name: "gpt-4.1-mini"', rendered)

    def test_missing_or_placeholder_key_rejected(self):
        template = TEMPLATE.read_text(encoding="utf-8")
        env = dict(self.mod.DEFAULTS)
        env["OPENAI_API_KEY"] = "fake-openai-key-for-test"
        env["BUNO_VOICE_TOKEN"] = FAKE_VOICE_TOKEN
        env["PC_LAN_IP"] = "10.0.0.7"
        with self.assertRaises(ValueError):
            self.mod.render_template(template, env)
        env["GEMINI_API_KEY"] = "your_gemini_api_key_here"
        with self.assertRaises(ValueError):
            self.mod.render_template(template, env)

    def test_invalid_llm_name_rejected(self):
        template = TEMPLATE.read_text(encoding="utf-8")
        env = valid_env()
        env["PC_LAN_IP"] = "10.0.0.7"
        env["BUNO_LLM"] = "SenseVoiceLLM"
        with self.assertRaises(ValueError):
            self.mod.render_template(template, env)

    def test_unresolved_placeholder_rejected(self):
        with self.assertRaises(ValueError):
            self.mod.render_template("key: ${UNKNOWN_VAR}\n", valid_env())

    def test_default_placeholder_syntax_supported(self):
        out = self.mod.render_template("a: ${MISSING:-fallback}\n", valid_env())
        self.assertEqual(out, "a: fallback\n")

    def test_voice_settings_reject_invalid_choices_and_missing_references(self):
        env = valid_env()
        env["BUNO_VOICE"] = "tertiary"
        with self.assertRaisesRegex(ValueError, "BUNO_VOICE must be one of"):
            self.mod.render_template("voice: ${BUNO_VOICE}\n", env)

        env["BUNO_VOICE"] = "main"
        env["BUNO_VOICE_ENGINE"] = "gpt-sovits"
        with self.assertRaisesRegex(ValueError, "BUNO_VOICE_ENGINE must be one of"):
            self.mod.render_template("engine: ${BUNO_VOICE_ENGINE}\n", env)

        env["BUNO_VOICE_ENGINE"] = "openvoice"
        env["BUNO_VOICE_REFERENCE_MAIN"] = "docs/voice_samples/reference/missing.mp3"
        with self.assertRaisesRegex(ValueError, "BUNO_VOICE_REFERENCE_MAIN does not exist"):
            self.mod.render_template("voice: ${BUNO_VOICE}\n", env)

    def test_secondary_voice_and_edgetts_fallback_render(self):
        env = valid_env()
        env["BUNO_VOICE"] = "secondary"
        env["BUNO_VOICE_ENGINE"] = "edgetts"
        rendered = self.mod.render_template(
            TEMPLATE.read_text(encoding="utf-8"), env
        )
        self.assertIn('voice: "secondary"', rendered)
        self.assertIn('engine: "edgetts"', rendered)

    def test_voice_pitch_and_rate_are_bounded(self):
        env = valid_env()
        env["BUNO_VOICE_PITCH"] = "21"
        with self.assertRaisesRegex(ValueError, "BUNO_VOICE_PITCH must be between"):
            self.mod.render_template("pitch: ${BUNO_VOICE_PITCH}\n", env)

        env["BUNO_VOICE_PITCH"] = "0"
        env["BUNO_VOICE_RATE"] = "21"
        with self.assertRaisesRegex(ValueError, "BUNO_VOICE_RATE must be between"):
            self.mod.render_template("rate: ${BUNO_VOICE_RATE}\n", env)

    def test_required_male_base_voices_are_enforced(self):
        env = valid_env()
        env["BUNO_VOICE_BASE_EN"] = "en-US-AvaNeural"
        with self.assertRaisesRegex(ValueError, "BUNO_VOICE_BASE_EN must be en-US-BrianNeural"):
            self.mod.render_template("voice: ${BUNO_VOICE_BASE_EN}\n", env)

    def test_selected_module_blocks_exist_in_template(self):
        text = TEMPLATE.read_text(encoding="utf-8")
        selected = re.findall(r"^\s{2}(\w+):\s+\S+", text.split("selected_module:", 1)[1].split("\n\n", 1)[0], re.M)
        self.assertEqual(
            selected,
            ["VAD", "ASR", "LLM", "VLLM", "TTS", "Memory", "Intent"],
        )
        # Each module referenced by selected_module must have a provider block
        # with the exact upstream provider names/types.
        for heading in ("\nVAD:\n", "\nASR:\n", "\nLLM:\n", "\nVLLM:\n", "\nTTS:\n"):
            self.assertIn(heading, text)
        for line in (
            "  OpenaiASR:\n    type: openai",
            "  SileroVAD:\n    type: silero",
            "  GeminiLLM:\n    type: gemini",
            "  OpenAILLM:\n    type: openai",
            "  GeminiVLLM:\n",
            "  BunoVoice:\n    type: custom",
            "  EdgeTTS:\n    type: edge",
        ):
            self.assertIn(line, text)

    def test_main_writes_redacted_rendered_config(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = pathlib.Path(tmp)
            env_path = tmp_path / ".env"
            env_path.write_text(
                "GEMINI_API_KEY=fake-gemini-key-for-test\n"
                "OPENAI_API_KEY=fake-openai-key-for-test\n"
                f"BUNO_VOICE_TOKEN={FAKE_VOICE_TOKEN}\n"
                "PC_LAN_IP=192.168.50.20\n",
                encoding="utf-8",
            )
            out_path = tmp_path / "data" / ".config.yaml"
            clean_env = {k: v for k, v in os.environ.items() if k not in FAKE_KEYS and k not in ("PC_LAN_IP", "BUNO_LLM")}
            with mock.patch.dict(os.environ, clean_env, clear=True):
                rc = self.mod.main(
                    ["--env-file", str(env_path), "--template", str(TEMPLATE), "--output", str(out_path)]
                )
            self.assertEqual(rc, 0)
            rendered = out_path.read_text(encoding="utf-8")
            self.assertIn("ws://192.168.50.20:8000/xiaozhi/v1/", rendered)
            self.assertNotIn("${", rendered)

            # Optional: if PyYAML is available locally, confirm real YAML parses.
            try:
                import yaml  # type: ignore
            except ImportError:
                return
            parsed = yaml.safe_load(rendered)
            self.assertEqual(parsed["selected_module"]["LLM"], "GeminiLLM")
            self.assertEqual(
                parsed["LLM"]["GeminiLLM"]["api_key"], "fake-gemini-key-for-test"
            )
            self.assertIsInstance(parsed["TTS"]["EdgeTTS"]["pitch"], int)


if __name__ == "__main__":
    unittest.main()
