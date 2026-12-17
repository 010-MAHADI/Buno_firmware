#!/usr/bin/env python3
"""Generate the six requested main/secondary English and Bangla voice samples."""

from __future__ import annotations

from pathlib import Path

import soundfile as sf

from server.render_config import DEFAULT_ENV, resolve_env
from server.voice_service.buno_voice_engine import load_engine_from_env

ROOT = Path(__file__).resolve().parents[2]
OUTPUT_DIR = ROOT / "docs" / "voice_samples" / "clone_test"
SAMPLE_LINES = (
    (
        "english_greeting",
        "Hello, I'm Buno, your little robot friend. I'm happy to see you.",
    ),
    (
        "bangla_greeting",
        "হ্যালো, আমি বুনো, তোমার ছোট্ট রোবট বন্ধু। তোমাকে দেখে আমি খুব খুশি।",
    ),
    ("bangla_weather", "আজকের আবহাওয়া খুব সুন্দর, তাই না?"),
)


def main() -> int:
    env = resolve_env(DEFAULT_ENV)
    engine = load_engine_from_env(env=env)
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    rows: list[tuple[str, str, str, int, float]] = []

    for role in ("main", "secondary"):
        for sample_name, text in SAMPLE_LINES:
            result = engine.synthesize(
                text,
                voice=role,
                rate=env["BUNO_VOICE_RATE"],
                volume=env["BUNO_VOICE_VOLUME"],
                pitch=env["BUNO_VOICE_PITCH"],
                tau=float(env["BUNO_VOICE_TAU"]),
            )
            filename = f"{role}_{sample_name}.mp3"
            output_path = OUTPUT_DIR / filename
            output_path.write_bytes(result.audio)
            decoded_audio, sample_rate = sf.read(str(output_path))
            rows.append(
                (
                    role,
                    sample_name,
                    filename,
                    len(result.audio),
                    len(decoded_audio) / float(sample_rate),
                )
            )
            print(f"Wrote {output_path} ({len(result.audio)} bytes)")

    lines = [
        "# Voice Clone Test Samples",
        "",
        "OpenVoice converts each language with its own approved main/secondary reference.",
        "Main English: `Buno_EMO_English_v1.mp3`; main Bangla: `Buno Bangla main voice.mp3`.",
        "Secondary English: `Buno_voice_2_English.mp3`; secondary Bangla: `Buno Bangla secondary.mp3`.",
        "EdgeTTS (`en-US-BrianNeural`/`bn-BD-PradeepNeural`) is only a pronunciation-aware base; every output is converted to the matching Buno reference.",
        "Speech rate and pitch are configured independently; the default rate adjustment is `0%`.",
        "",
        "| Voice | Test line | File | Size | Duration |",
        "|---|---|---|---:|---:|",
    ]
    for role, sample_name, filename, size, duration in rows:
        lines.append(
            f"| {role} | {sample_name.replace('_', ' ')} | "
            f"`{filename}` | {size} bytes | {duration:.2f} s |"
        )
    lines.extend(
        [
            "",
            "English and Bangla use their own matching approved reference recordings for each voice role. "
            "OpenVoice converts tone color only; the EdgeTTS base determines pronunciation, accent, and emotion. "
            "No voice is selected or locked by generating these samples; Mahadi's listening decision is pending.",
            "",
        ]
    )
    (OUTPUT_DIR / "README.md").write_text("\n".join(lines), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
