#!/usr/bin/env python3
"""Buno voice engine: EdgeTTS base speech + OpenVoice V2 tone-color conversion.

This is the host-side engine used by ``buno_openvoice_service.py`` and by the
offline sample generator. It deliberately avoids OpenVoice's text frontend
(``openvoice.api`` / ``openvoice.se_extractor``): Buno uses EdgeTTS as the
language-aware base TTS (Bangla: bn-BD-PradeepNeural, English:
en-US-BrianNeural) and only needs OpenVoice's tone-color converter.

Tone-color extraction/conversion is adapted from OpenVoice (MIT License,
Copyright (c) 2024 MyShell.ai); see ``LICENSE.OpenVoice.txt`` in this folder.

Runtime requirements (installed under F:\\Buno-Tools\\OpenVoice\\.venv on this
PC, no C-drive installs): torch CPU, numpy, librosa, soundfile, lameenc and
edge-tts. ``soxr`` is optional; the local venv uses a small scipy-backed stub
when Windows Application Control blocks soxr's native DLL, but the engine does
not depend on that stub.
"""

from __future__ import annotations

import asyncio
import logging
import os
import re
import sys
import tempfile
import threading
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Mapping

LOGGER = logging.getLogger("buno.voice")

REPO_ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OPENVOICE_DIR = Path(
    os.environ.get("BUNO_OPENVOICE_DIR") or r"F:\Buno-Tools\OpenVoice"
)
DEFAULT_REFERENCES = {
    "main": {
        "en": REPO_ROOT
        / "docs"
        / "voice_samples"
        / "reference"
        / "Buno_EMO_English_v1.mp3",
        "bn": REPO_ROOT
        / "docs"
        / "voice_samples"
        / "reference"
        / "Buno Bangla main voice.mp3",
    },
    "secondary": {
        "en": REPO_ROOT
        / "docs"
        / "voice_samples"
        / "reference"
        / "Buno_voice_2_English.mp3",
        "bn": REPO_ROOT
        / "docs"
        / "voice_samples"
        / "reference"
        / "Buno Bangla secondary.mp3",
    },
}
REFERENCE_ENV_KEYS = {
    ("main", "en"): "BUNO_VOICE_REFERENCE_MAIN_EN",
    ("main", "bn"): "BUNO_VOICE_REFERENCE_MAIN_BN",
    ("secondary", "en"): "BUNO_VOICE_REFERENCE_SECONDARY_EN",
    ("secondary", "bn"): "BUNO_VOICE_REFERENCE_SECONDARY_BN",
}
DEFAULT_BASE_VOICES = {
    "bn": "bn-BD-PradeepNeural",
    "en": "en-US-BrianNeural",
}
VOICE_ROLES = ("main", "secondary")
REFERENCE_SAMPLE_RATE = 22050
TAU_DEFAULT = 0.3


def detect_language(text: str) -> str:
    """Return ``bn`` when the text contains Bengali script, else ``en``."""
    if any(0x0980 <= ord(ch) <= 0x09FF for ch in text):
        return "bn"
    return "en"


def _format_percent(value: str | int | float) -> str:
    raw = str(value).strip()
    if raw.endswith("%"):
        raw = raw[:-1].strip()
    if raw == "":
        raw = "0"
    number = int(round(float(raw)))
    return f"{number:+d}%"


def _format_pitch(value: str | int | float) -> str:
    raw = str(value).strip()
    if raw.lower().endswith("hz"):
        raw = raw[:-2].strip()
    if raw == "":
        raw = "0"
    number = int(round(float(raw)))
    return f"{number:+d}Hz"


def format_edge_rate(value: str | int | float) -> str:
    return _format_percent(value)


def format_edge_volume(value: str | int | float) -> str:
    return _format_percent(value)


def format_edge_pitch(value: str | int | float) -> str:
    return _format_pitch(value)


def _encode_mp3(audio: "Any", sample_rate: int, bit_rate: int = 64) -> bytes:
    """Encode float32 mono PCM (-1..1) to MP3 using the bundled lameenc wheel."""
    import lameenc
    import numpy as np

    pcm = np.clip(np.asarray(audio, dtype=np.float32), -1.0, 1.0)
    pcm16 = (pcm * 32767.0).astype(np.int16)
    encoder = lameenc.Encoder()
    encoder.set_bit_rate(int(bit_rate))
    encoder.set_in_sample_rate(int(sample_rate))
    encoder.set_channels(1)
    encoder.set_quality(2)
    return bytes(encoder.encode(pcm16.tobytes()) + encoder.flush())


class ToneColorConverter:
    """Minimal OpenVoice V2 tone-color converter (CPU/GPU, no text frontend)."""

    def __init__(
        self,
        openvoice_dir: Path,
        checkpoints_dir: Path | None = None,
        device: str = "cpu",
    ) -> None:
        if str(openvoice_dir) not in sys.path:
            sys.path.insert(0, str(openvoice_dir))
        import torch
        from openvoice import utils as ov_utils
        from openvoice.mel_processing import spectrogram_torch
        from openvoice.models import SynthesizerTrn

        checkpoint_dir = Path(checkpoints_dir or Path(openvoice_dir) / "checkpoints_v2")
        converter_dir = checkpoint_dir / "converter"
        config_path = converter_dir / "config.json"
        checkpoint_path = converter_dir / "checkpoint.pth"
        if not config_path.is_file() or not checkpoint_path.is_file():
            raise FileNotFoundError(
                "OpenVoice V2 converter checkpoint not found under "
                f"{converter_dir} (expected config.json + checkpoint.pth)"
            )

        self.torch = torch
        self._spectrogram_torch = spectrogram_torch
        self.device = device
        self.hps = ov_utils.get_hparams_from_file(str(config_path))
        model = SynthesizerTrn(
            len(getattr(self.hps, "symbols", [])),
            self.hps.data.filter_length // 2 + 1,
            n_speakers=self.hps.data.n_speakers,
            **self.hps.model,
        ).to(device)
        model.eval()
        checkpoint = torch.load(str(checkpoint_path), map_location=device)
        model.load_state_dict(checkpoint["model"], strict=False)
        self.model = model

    @property
    def sample_rate(self) -> int:
        return int(self.hps.data.sampling_rate)

    def _load_audio(self, path: str | Path) -> "Any":
        import librosa

        audio, _ = librosa.load(str(path), sr=self.sample_rate)
        return self.torch.FloatTensor(audio).unsqueeze(0).to(self.device)

    def _spectrogram(self, audio_tensor: "Any") -> "Any":
        hps = self.hps
        return self._spectrogram_torch(
            audio_tensor,
            hps.data.filter_length,
            hps.data.sampling_rate,
            hps.data.hop_length,
            hps.data.win_length,
            center=False,
        ).to(self.device)

    def extract_se(self, audio_path: str | Path) -> "Any":
        with self.torch.no_grad():
            y = self._load_audio(audio_path)
            spec = self._spectrogram(y)
            g = self.model.ref_enc(spec.transpose(1, 2)).unsqueeze(-1)
            return g.detach()

    def convert_from_se(
        self,
        audio_src_path: str | Path,
        src_se: "Any",
        tgt_se: "Any",
        tau: float = TAU_DEFAULT,
    ) -> "Any":
        import numpy as np

        with self.torch.no_grad():
            y = self._load_audio(audio_src_path)
            spec = self._spectrogram(y)
            spec_lengths = self.torch.LongTensor([spec.size(-1)]).to(self.device)
            converted = self.model.voice_conversion(
                spec,
                spec_lengths,
                sid_src=src_se.to(self.device),
                sid_tgt=tgt_se.to(self.device),
                tau=tau,
            )[0][0, 0].data.cpu().float().numpy()
        return np.asarray(converted, dtype=np.float32)

    def convert(
        self,
        audio_src_path: str | Path,
        src_se: "Any",
        tgt_se: "Any",
        output_wav_path: str | Path,
        tau: float = TAU_DEFAULT,
    ) -> Path:
        import soundfile as sf

        audio = self.convert_from_se(audio_src_path, src_se, tgt_se, tau=tau)
        out_path = Path(output_wav_path)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        sf.write(str(out_path), audio, self.sample_rate)
        return out_path


@dataclass
class SynthResult:
    audio: bytes
    info: dict[str, Any]


@dataclass
class VoiceEngineConfig:
    openvoice_dir: Path = DEFAULT_OPENVOICE_DIR
    checkpoints_dir: Path | None = None
    references: dict[str, dict[str, Path]] = field(
        default_factory=lambda: {
            role: dict(languages) for role, languages in DEFAULT_REFERENCES.items()
        }
    )
    base_voices: dict[str, str] = field(
        default_factory=lambda: dict(DEFAULT_BASE_VOICES)
    )
    device: str = "auto"
    tau: float = TAU_DEFAULT
    mp3_bitrate: int = 64
    cache_dir: Path | None = None


class BunoVoiceEngine:
    """Thread-safe engine producing MP3 bytes for Buno's main/secondary voice."""

    def __init__(self, config: VoiceEngineConfig | None = None) -> None:
        self.config = config or VoiceEngineConfig()
        self._lock = threading.Lock()
        self._converter: ToneColorConverter | None = None
        self._target_ses: dict[str, dict[str, Any]] = {}
        self._device = "cpu"

    @property
    def loaded(self) -> bool:
        return self._converter is not None and len(self._target_ses) == len(VOICE_ROLES)

    def _validate_reference_paths(self) -> None:
        for role in VOICE_ROLES:
            for language in ("en", "bn"):
                actual = Path(self.config.references[role][language]).resolve()
                expected = DEFAULT_REFERENCES[role][language].resolve()
                if actual != expected:
                    raise ValueError(
                        f"Only the approved {role}/{language} reference is allowed: "
                        f"{expected}"
                    )

    def load(self) -> None:
        if self.loaded:
            return
        self._validate_reference_paths()
        import torch

        device = self.config.device
        if device == "auto":
            device = "cuda" if torch.cuda.is_available() else "cpu"
        started = time.time()
        converter = ToneColorConverter(
            self.config.openvoice_dir,
            self.config.checkpoints_dir,
            device=device,
        )
        target_ses: dict[str, dict[str, Any]] = {}
        cache_dir = self.config.cache_dir or (
            Path(self.config.openvoice_dir) / "se_cache"
        )
        cache_dir.mkdir(parents=True, exist_ok=True)
        for role in VOICE_ROLES:
            target_ses[role] = {}
            for language in ("en", "bn"):
                ref_path = Path(self.config.references[role][language])
                if not ref_path.is_file():
                    raise FileNotFoundError(
                        f"Reference voice missing for {role}/{language}: {ref_path}"
                    )
                se = converter.extract_se(ref_path)
                target_ses[role][language] = se
                torch.save(
                    se.cpu(), str(cache_dir / f"buno_{role}_{language}_se.pth")
                )
        self._converter = converter
        self._target_ses = target_ses
        self._device = device
        LOGGER.info(
            "Loaded OpenVoice converter + %d tone colors on %s in %.1fs",
            len(target_ses),
            device,
            time.time() - started,
        )

    def health(self) -> dict[str, Any]:
        return {
            "status": "ok" if self.loaded else "not_loaded",
            "device": self._device,
            "openvoice_dir": str(self.config.openvoice_dir),
            "base_voices": dict(self.config.base_voices),
            "voices": {
                role: {
                    "references": {
                        language: str(path)
                        for language, path in self.config.references[role].items()
                    },
                    "tone_colors_loaded": {
                        language: language in self._target_ses.get(role, {})
                        for language in ("en", "bn")
                    },
                }
                for role in VOICE_ROLES
            },
        }

    async def _edge_tts_bytes(
        self,
        text: str,
        voice: str,
        rate: str,
        volume: str,
        pitch: str,
        attempts: int = 4,
    ) -> bytes:
        import edge_tts

        last_error: Exception | None = None
        for attempt in range(1, attempts + 1):
            try:
                communicate = edge_tts.Communicate(
                    text,
                    voice=voice,
                    rate=rate,
                    volume=volume,
                    pitch=pitch,
                )
                chunks: list[bytes] = []
                async for chunk in communicate.stream():
                    if chunk["type"] == "audio":
                        chunks.append(chunk["data"])
                data = b"".join(chunks)
                if data:
                    return data
                raise RuntimeError("EdgeTTS returned no audio")
            except Exception as exc:  # network/WebSocket errors are retried
                last_error = exc
                if attempt < attempts:
                    await asyncio.sleep(min(1.5 * attempt, 5.0))
        raise RuntimeError(f"EdgeTTS failed after {attempts} attempts: {last_error}")

    def synthesize(
        self,
        text: str,
        voice: str = "main",
        language: str = "auto",
        rate: str | int | float = 0,
        volume: str | int | float = 50,
        pitch: str | int | float = 0,
        tau: float | None = None,
    ) -> SynthResult:
        """Synthesize ``text`` and return MP3 bytes plus generation metadata.

        Every output is converted to the selected language-specific Buno
        reference. EdgeTTS is only the language-aware base TTS.
        """
        if not text or not text.strip():
            raise ValueError("text must not be empty")
        if voice not in VOICE_ROLES:
            raise ValueError(f"voice must be one of {', '.join(VOICE_ROLES)}")
        if language not in ("auto", "bn", "en"):
            raise ValueError("language must be auto, bn or en")
        if language == "auto":
            language = detect_language(text)
        base_voice = self.config.base_voices[language]
        edge_rate = format_edge_rate(rate)
        edge_volume = format_edge_volume(volume)
        edge_pitch = format_edge_pitch(pitch)
        started = time.time()

        with self._lock:
            if not self.loaded:
                self.load()
            base_mp3 = asyncio.run(
                self._edge_tts_bytes(
                    text, base_voice, edge_rate, edge_volume, edge_pitch
                )
            )

            info: dict[str, Any] = {
                "voice": voice,
                "language": language,
                "base_voice": base_voice,
                "edge_rate": edge_rate,
                "edge_pitch": edge_pitch,
                "edge_volume": edge_volume,
                "engine": "openvoice",
            }

            assert self._converter is not None
            tmp_base = self.config.cache_dir or (
                Path(self.config.openvoice_dir) / "tmp"
            )
            tmp_base.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(
                prefix="buno-voice-", dir=str(tmp_base)
            ) as tmpdir:
                base_path = Path(tmpdir) / "base.mp3"
                base_path.write_bytes(base_mp3)
                src_se = self._converter.extract_se(base_path)
                converted = self._converter.convert_from_se(
                    base_path,
                    src_se,
                    self._target_ses[voice][language],
                    tau=self.config.tau if tau is None else float(tau),
                )
            mp3 = _encode_mp3(
                converted, self._converter.sample_rate, self.config.mp3_bitrate
            )
            info["duration_s"] = round(
                float(len(converted) / self._converter.sample_rate), 3
            )
            info["elapsed_s"] = round(time.time() - started, 3)
            return SynthResult(audio=mp3, info=info)

def load_engine_from_env(
    device: str | None = None,
    env: Mapping[str, str] | None = None,
) -> BunoVoiceEngine:
    """Build an engine using BUNO_* environment overrides (used by service)."""
    settings = os.environ if env is None else env

    def configured_path(name: str, fallback: Path) -> Path:
        raw_path = settings.get(name)
        if not raw_path:
            return fallback
        path = Path(raw_path).expanduser()
        return path if path.is_absolute() else (REPO_ROOT / path).resolve()

    openvoice_dir = Path(
        settings.get("BUNO_OPENVOICE_DIR") or DEFAULT_OPENVOICE_DIR
    )
    checkpoints_dir_raw = settings.get("BUNO_OPENVOICE_CHECKPOINTS")
    config = VoiceEngineConfig(
        openvoice_dir=configured_path("BUNO_OPENVOICE_DIR", openvoice_dir),
        checkpoints_dir=(
            configured_path(
                "BUNO_OPENVOICE_CHECKPOINTS", Path(checkpoints_dir_raw)
            )
            if checkpoints_dir_raw
            else None
        ),
        references={
            role: {
                language: configured_path(
                    REFERENCE_ENV_KEYS[(role, language)],
                    DEFAULT_REFERENCES[role][language],
                )
                for language in ("en", "bn")
            }
            for role in VOICE_ROLES
        },
        base_voices={
            "bn": settings.get("BUNO_VOICE_BASE_BN")
            or DEFAULT_BASE_VOICES["bn"],
            "en": settings.get("BUNO_VOICE_BASE_EN")
            or DEFAULT_BASE_VOICES["en"],
        },
        device=device or settings.get("BUNO_VOICE_DEVICE", "auto"),
        tau=float(settings.get("BUNO_VOICE_TAU", TAU_DEFAULT)),
        mp3_bitrate=int(settings.get("BUNO_VOICE_MP3_BITRATE", "64")),
    )
    return BunoVoiceEngine(config)


__all__ = [
    "BunoVoiceEngine",
    "DEFAULT_BASE_VOICES",
    "DEFAULT_REFERENCES",
    "REFERENCE_ENV_KEYS",
    "SynthResult",
    "ToneColorConverter",
    "VoiceEngineConfig",
    "detect_language",
    "format_edge_pitch",
    "format_edge_rate",
    "format_edge_volume",
    "load_engine_from_env",
]
