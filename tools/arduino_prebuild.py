#!/usr/bin/env python3
"""Arduino pre-build hook: embed logo for sketches that include this tools folder."""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
EMBED_SCRIPT = TOOLS_DIR / "embed_logo.py"
LOGO_SOURCE = TOOLS_DIR.parent / "sd_card" / "CONFIG" / "logo.png"
PROJECT_ROOT = TOOLS_DIR.parent


def main() -> int:
    if not EMBED_SCRIPT.is_file() or not LOGO_SOURCE.is_file():
        return 0

    print(f"[NookeelBox] Embedding logo from {LOGO_SOURCE}...")
    subprocess.check_call([sys.executable, str(EMBED_SCRIPT)], cwd=PROJECT_ROOT)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
