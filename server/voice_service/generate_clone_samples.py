#!/usr/bin/env python3
"""Generate the six requested main/secondary English and Bangla voice samples."""

from __future__ import annotations

import argparse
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


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--engine",
        choices=("openvoice", "edgetts"),
        help="override BUNO_VOICE_ENGINE for this sample run",
    )
    args = parser.parse_args(argv)

    env = resolve_env(DEFAULT_ENV)
    voice_engine_name = args.engine or env["BUNO_VOICE_ENGINE"]
    if env["BUNO_VOICE"] not in ("main", "secondary"):
        parser.error("BUNO_VOICE must be main or secondary")

    engine = load_engine_from_env(env=env)
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    rows: list[tuple[str, str, str, int, float]] = []

    for role in ("main", "secondary"):
        for sample_name, text in SAMPLE_LINES:
            result = engine.synthesize(
                text,
                voice=role,
                apply_openvoice=(voice_engine_name == "openvoice"),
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
        f"Engine: `{voice_engine_name}`. Main and secondary tone colors are extracted from their English reference MP3s.",
        "Base TTS: Bangla `bn-BD-PradeepNeural`; English `en-US-BrianNeural`.",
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
            "The Bangla samples are the required cross-language tone-color check. "
            "OpenVoice converts tone color only; the base TTS still determines Bangla pronunciation, accent, and emotion. "
            "No voice is selected or locked by generating these samples; Mahadi's listening decision is pending.",
            "",
        ]
    )
    (OUTPUT_DIR / "README.md").write_text("\n".join(lines), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
