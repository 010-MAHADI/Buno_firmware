#!/usr/bin/env python3
"""Install Buno's Gemini ASR provider modules into a local XiaoZhi checkout.

Only two clean-room files are copied:
  server/asr_providers/buno_gemini.py
  server/asr_providers/gemini_asr_core.py
into <server-dir>/core/providers/asr/. Upstream files are never modified.

Usage:
    python server/install_asr_provider.py [--server-dir PATH]
"""

from __future__ import annotations

import argparse
import os
import pathlib
import shutil
import sys

SERVER_DIR = pathlib.Path(__file__).resolve().parent
PROVIDER_DIR = SERVER_DIR / "asr_providers"
PROVIDER_FILES = ("buno_gemini.py", "gemini_asr_core.py")
DEFAULT_SERVER_DIR = pathlib.Path(
    r"F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server"
)


def resolve_server_dir(raw: str | None) -> pathlib.Path:
    if raw:
        return pathlib.Path(raw).expanduser().resolve()
    env_dir = os.environ.get("BUNO_XIAOZHI_SERVER_DIR", "").strip()
    return pathlib.Path(env_dir).expanduser().resolve() if env_dir else DEFAULT_SERVER_DIR


def install_provider(server_dir: pathlib.Path) -> list[pathlib.Path]:
    target = server_dir / "core" / "providers" / "asr"
    if not target.is_dir():
        raise ValueError(
            f"upstream provider directory not found: {target} "
            "(pass --server-dir pointing at the xiaozhi-server checkout)"
        )
    copied: list[pathlib.Path] = []
    for name in PROVIDER_FILES:
        source = PROVIDER_DIR / name
        if not source.is_file():
            raise ValueError(f"missing provider source file: {source}")
        destination = target / name
        shutil.copyfile(source, destination)
        copied.append(destination)
    return copied


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--server-dir",
        default="",
        help="path to the upstream xiaozhi-server directory "
        "(default: BUNO_XIAOZHI_SERVER_DIR or F:\\Buno-Tools\\...)",
    )
    args = parser.parse_args(argv)
    try:
        copied = install_provider(resolve_server_dir(args.server_dir))
    except (OSError, ValueError) as exc:
        print(f"install_asr_provider: {exc}", file=sys.stderr)
        return 1
    for path in copied:
        print(f"Installed {path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
