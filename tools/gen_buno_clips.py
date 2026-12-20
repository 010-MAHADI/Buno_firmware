#!/usr/bin/env python3
"""Generate the clean-room Buno ESP-B clip timeline catalog (150 clips).

Outputs:
  firmware_body/main/buno_clips.json       source-of-truth timeline data
  firmware_body/main/buno_clips_data.h     embedded data declarations
  firmware_body/main/buno_clips_data.c     generated C string for firmware

Run with --check in tests/CI to verify generated files are in sync.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
import buno_protocol as proto  # noqa: E402

BODY_MAIN = ROOT / "firmware_body" / "main"
JSON_OUT = BODY_MAIN / "buno_clips.json"
HEADER_OUT = BODY_MAIN / "buno_clips_data.h"
C_OUT = BODY_MAIN / "buno_clips_data.c"

MOD = {
    "NONE": proto.ExprModifier.NONE,
    "TALKING": proto.ExprModifier.TALKING,
    "TIRED": proto.ExprModifier.TIRED,
    "BOUNCY": proto.ExprModifier.BOUNCY,
    "BASHFUL": proto.ExprModifier.BASHFUL,
}

SOUND_FOR_BASE = {
    "NEUTRAL": proto.SoundId.GREETING_CHIRP,
    "HAPPY": proto.SoundId.HAPPY_CHIRP,
    "JOY": proto.SoundId.CONTENT_PURR,
    "LAUGHING": proto.SoundId.GIGGLE,
    "LOVE": proto.SoundId.PURR_LOVE,
    "MISCHIEVOUS": proto.SoundId.BOUNCY_BOING,
    "EMBARRASSED": proto.SoundId.BASHFUL_PEEP,
    "SURPRISED": proto.SoundId.SURPRISED_POP,
    "SHOCKED": proto.SoundId.ELECTRIC_SHOCK,
    "THINKING": proto.SoundId.THINKING_TICK,
    "WINK": proto.SoundId.CURIOUS_UP,
    "SMUG": proto.SoundId.RELIEVED,
    "PROUD": proto.SoundId.HAPPY_CHIRP,
    "CONFUSED": proto.SoundId.CURIOUS,
    "LISTENING": proto.SoundId.CURIOUS_UP,
    "SAD": proto.SoundId.SAD_TONE,
    "CRYING": proto.SoundId.CRYING_WAIL,
    "SLEEPY": proto.SoundId.SLEEPY_SIGH,
    "ANGRY": proto.SoundId.ANGRY_GROWL,
    "ALERT": proto.SoundId.ALERT_BEEP,
    "OFFLINE": proto.SoundId.OFFLINE_TONE,
    "EXCITED": proto.SoundId.BOUNCY_BOING,
    "SHY": proto.SoundId.BASHFUL_PEEP,
    "CURIOUS": proto.SoundId.CURIOUS,
    "SUSPICIOUS": proto.SoundId.THINKING_TICK,
    "DISAPPOINTED": proto.SoundId.SAD_TONE,
    "WORRIED": proto.SoundId.CURIOUS_DOWN,
    "SCARED": proto.SoundId.STARTLED,
    "ANNOYED": proto.SoundId.ANNOYED,
    "BORED": proto.SoundId.SLEEPY_SIGH,
    "YAWN": proto.SoundId.YAWN,
    "ASLEEP": proto.SoundId.NIGHT_LULLABY,
    "WAKING": proto.SoundId.WAKING_CHIRP,
    "DIZZY": proto.SoundId.DIZZY_WOBBLE,
    "LOW_BATTERY": proto.SoundId.LOW_BATTERY_BEEP,
    "CHARGING": proto.SoundId.CHARGING_HUM,
}

AMBIENT_SOUNDS = {
    "AMBIENT_GLANCE_LEFT": proto.SoundId.CURIOUS_DOWN,
    "AMBIENT_GLANCE_RIGHT": proto.SoundId.CURIOUS_UP,
    "AMBIENT_BLINK": proto.SoundId.HAPPY_CHIRP,
    "AMBIENT_BREATHE": proto.SoundId.CONTENT_PURR,
    "AMBIENT_CURIOUS_GLANCE": proto.SoundId.CURIOUS_UP,
    "AMBIENT_CONTENT_SIGH": proto.SoundId.RELIEVED,
}

TIRED_BASES = {
    "SLEEPY", "ASLEEP", "YAWN", "WAKING", "SAD", "DISAPPOINTED", "WORRIED",
    "BORED", "OFFLINE", "LOW_BATTERY", "LISTENING", "CRYING",
}
BASHFUL_BASES = {"SHY", "EMBARRASSED", "LOVE", "WINK", "CONFUSED"}
BOUNCY_BASES = {
    "HAPPY", "JOY", "LAUGHING", "EXCITED", "MISCHIEVOUS", "PROUD", "SMUG",
    "CHARGING", "CURIOUS", "ALERT", "SURPRISED", "SHOCKED", "NEUTRAL",
}


def base_names() -> list[str]:
    pairs = []
    for attr in dir(proto.ExprBase):
        if attr.isupper() and attr != "COUNT":
            value = getattr(proto.ExprBase, attr)
            if isinstance(value, int):
                pairs.append((value, attr))
    pairs.sort()
    if [v for v, _ in pairs] != list(range(proto.ExprBase.COUNT)):
        raise RuntimeError("ExprBase enum is not contiguous from 0")
    return [name for _, name in pairs]


def kf(t: int, base: int, intensity: int, modifier: int,
       gaze_x: int = 0, gaze_y: int = 0, blink: int = 0) -> dict:
    item = {
        "t": t,
        "base": base,
        "intensity": intensity,
        "modifier": modifier,
        "gaze_x": gaze_x,
        "gaze_y": gaze_y,
    }
    if blink:
        item["blink"] = 1
    return item


def base_modifier(name: str) -> int:
    if name in BASHFUL_BASES:
        return MOD["BASHFUL"]
    if name in TIRED_BASES:
        return MOD["TIRED"]
    if name in BOUNCY_BASES:
        return MOD["BOUNCY"]
    return MOD["NONE"]


def build_catalog() -> dict:
    names = base_names()
    if set(names) != set(SOUND_FOR_BASE):
        raise RuntimeError("every expression base must have exactly one sound mapping")
    clips: list[dict] = []
    for idx, name in enumerate(names):
        base = idx
        mod = base_modifier(name)
        direction = 1 if idx % 2 == 0 else -1
        gx = ((idx % 5) - 2)
        gy = ((idx % 3) - 1)
        first_place = 1 + idx * 4

        # 1) IDLE: looping calm breathing/gaze timeline.
        idle_kf = [
            kf(0, base, 2, mod, 0, 0),
            kf(900, base, 2, mod, gx, gy),
            kf(1800, base, 2, MOD["NONE"], -gx // 2, 0),
            kf(2700, base, 2, mod, direction, gy),
            kf(3600, base, 2, mod, 0, 0),
        ]
        if idx % 7 == 0:
            # Optional blink keyframe pair on a subset of idle clips.
            idle_kf = [
                kf(0, base, 2, mod, 0, 0),
                kf(1200, base, 2, mod, gx, 0),
                kf(2520, base, 2, mod, gx, 0, 1),
                kf(2660, base, 2, MOD["NONE"], gx, 0),
                kf(3600, base, 2, mod, 0, 0),
            ]
        clips.append({
            "id": first_place,
            "name": f"{name}_IDLE",
            "sound_id": int(SOUND_FOR_BASE[name]),
            "duration_ms": 3600,
            "loop": 1,
            "intensity": 2,
            "keyframes": idle_kf,
        })

        # 2) REACT: short one-shot reaction.
        clips.append({
            "id": first_place + 1,
            "name": f"{name}_REACT",
            "sound_id": int(SOUND_FOR_BASE[name]),
            "duration_ms": 900,
            "loop": 0,
            "intensity": 3,
            "keyframes": [
                kf(0, base, 3, mod, 0, 0),
                kf(160, base, 3, MOD["BOUNCY"], direction * 3, -1),
                kf(480, base, 2, mod, direction * 4, 1),
                kf(900, base, 2, MOD["NONE"], 0, 0),
            ],
        })

        # 3) EMPHASIS: expressive one-shot with guided gaze.
        clips.append({
            "id": first_place + 2,
            "name": f"{name}_EMPHASIS",
            "sound_id": int(SOUND_FOR_BASE[name]),
            "duration_ms": 1400,
            "loop": 0,
            "intensity": 3,
            "keyframes": [
                kf(0, base, 3, MOD["NONE"], 0, 0),
                kf(240, base, 3, mod, direction * 5, -2),
                kf(840, base, 3, MOD["BOUNCY"], -direction * 3, 1),
                kf(1400, base, 2, MOD["NONE"], 0, 0),
            ],
        })

        # 4) SETTLE: wind-down one-shot ending tired/calm.
        clips.append({
            "id": first_place + 3,
            "name": f"{name}_SETTLE",
            "sound_id": int(SOUND_FOR_BASE[name]),
            "duration_ms": 2400,
            "loop": 0,
            "intensity": 2,
            "keyframes": [
                kf(0, base, 3, mod, direction * 2, 0),
                kf(700, base, 2, MOD["TIRED"], 0, 1),
                kf(1500, base, 1, MOD["BASHFUL"] if idx % 4 == 0 else MOD["TIRED"], 0, 0),
                kf(2400, base, 1, MOD["NONE"], 0, 0),
            ],
        })

    ambient = [
        {
            "id": 145,
            "name": "AMBIENT_GLANCE_LEFT",
            "duration_ms": 4200,
            "loop": 1,
            "intensity": 2,
            "keyframes": [
                kf(0, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
                kf(900, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], -5, -1),
                kf(2100, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], -5, -1),
                kf(3000, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
                kf(4200, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
            ],
        },
        {
            "id": 146,
            "name": "AMBIENT_GLANCE_RIGHT",
            "duration_ms": 4200,
            "loop": 1,
            "intensity": 2,
            "keyframes": [
                kf(0, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
                kf(1000, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 5, 1),
                kf(2200, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 5, 1),
                kf(3100, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
                kf(4200, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
            ],
        },
        {
            "id": 147,
            "name": "AMBIENT_BLINK",
            "duration_ms": 3600,
            "loop": 1,
            "intensity": 2,
            "keyframes": [
                kf(0, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
                kf(1780, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0, 1),
                kf(1920, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
                kf(3600, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
            ],
        },
        {
            "id": 148,
            "name": "AMBIENT_BREATHE",
            "duration_ms": 4800,
            "loop": 1,
            "intensity": 2,
            "keyframes": [
                kf(0, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
                kf(1200, proto.ExprBase.NEUTRAL, 2, MOD["BOUNCY"], 0, -1),
                kf(2400, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
                kf(3600, proto.ExprBase.NEUTRAL, 2, MOD["TIRED"], 0, 1),
                kf(4800, proto.ExprBase.NEUTRAL, 2, MOD["NONE"], 0, 0),
            ],
        },
        {
            "id": 149,
            "name": "AMBIENT_CURIOUS_GLANCE",
            "duration_ms": 3200,
            "loop": 1,
            "intensity": 2,
            "keyframes": [
                kf(0, proto.ExprBase.CURIOUS, 2, MOD["NONE"], 0, 0),
                kf(650, proto.ExprBase.CURIOUS, 2, MOD["BOUNCY"], 6, -2),
                kf(1600, proto.ExprBase.CURIOUS, 2, MOD["BOUNCY"], -6, -1),
                kf(2400, proto.ExprBase.CURIOUS, 2, MOD["NONE"], 0, 0),
                kf(3200, proto.ExprBase.CURIOUS, 2, MOD["NONE"], 0, 0),
            ],
        },
        {
            "id": 150,
            "name": "AMBIENT_CONTENT_SIGH",
            "duration_ms": 3000,
            "loop": 1,
            "intensity": 2,
            "keyframes": [
                kf(0, proto.ExprBase.HAPPY, 2, MOD["NONE"], 0, 0),
                kf(800, proto.ExprBase.HAPPY, 2, MOD["BOUNCY"], 2, -1),
                kf(1700, proto.ExprBase.HAPPY, 2, MOD["BASHFUL"], 0, 0),
                kf(2400, proto.ExprBase.HAPPY, 1, MOD["NONE"], 0, 1),
                kf(3000, proto.ExprBase.HAPPY, 2, MOD["NONE"], 0, 0),
            ],
        },
    ]
    clips.extend(ambient)
    for clip in clips[144:]:
        clip["sound_id"] = int(AMBIENT_SOUNDS[clip["name"]])

    if len(clips) != 150:
        raise RuntimeError(f"expected 150 clips, got {len(clips)}")
    ids = [c["id"] for c in clips]
    if ids != list(range(1, 151)):
        raise RuntimeError("clip IDs must be contiguous 1..150")
    return {"schema": "buno-clips-v1", "version": 1, "count": len(clips), "clips": clips}


def render_header() -> str:
    return """/* AUTO-GENERATED by tools/gen_buno_clips.py - DO NOT EDIT DIRECTLY. */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const char buno_clips_json[];
extern const unsigned int buno_clips_json_len;

#ifdef __cplusplus
}
#endif
"""


def render_c(json_text: str) -> str:
    chunks = [json_text[i:i + 100] for i in range(0, len(json_text), 100)]
    body = "\n".join("    " + json.dumps(chunk) for chunk in chunks)
    return (
        "/* AUTO-GENERATED by tools/gen_buno_clips.py - DO NOT EDIT DIRECTLY.\n"
        " * Source: firmware_body/main/buno_clips.json\n"
        " */\n"
        "#include \"buno_clips_data.h\"\n\n"
        "const char buno_clips_json[] =\n"
        f"{body};\n"
        "const unsigned int buno_clips_json_len = sizeof(buno_clips_json) - 1u;\n"
    )


def expected_outputs() -> dict[pathlib.Path, str]:
    doc = build_catalog()
    json_text = json.dumps(doc, separators=(",", ":"), ensure_ascii=True) + "\n"
    return {
        JSON_OUT: json_text,
        HEADER_OUT: render_header(),
        C_OUT: render_c(json_text),
    }


def write_file(path: pathlib.Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify generated outputs are up to date")
    args = parser.parse_args()
    outputs = expected_outputs()
    stale = []
    for path, text in outputs.items():
        if args.check:
            actual = path.read_text(encoding="utf-8") if path.exists() else ""
            if actual != text:
                stale.append(path)
        else:
            write_file(path, text)
            print(f"Generated {path.relative_to(ROOT)}")
    if args.check:
        if stale:
            for path in stale:
                print(f"Stale: {path.relative_to(ROOT)}", file=sys.stderr)
            print("Run: python tools/gen_buno_clips.py", file=sys.stderr)
            return 1
        print("All generated Buno clip files are up to date.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
