#!/usr/bin/env python3
"""Embed sd_card/CONFIG/logo.png into logo_png.h / logo_png.cpp for PROGMEM serving."""

from pathlib import Path

try:
    from PIL import Image
except ImportError:
    Image = None

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "sd_card" / "CONFIG" / "logo.png"
HEADER = ROOT / "logo_png.h"
SOURCE = ROOT / "logo_png.cpp"
OUTPUT_SIZE = 64
CHUNK = 16


def load_logo_bytes() -> bytes:
    if Image is None:
        return SRC.read_bytes()

    image = Image.open(SRC).convert("RGBA")
    if image.size != (OUTPUT_SIZE, OUTPUT_SIZE):
        image = image.resize((OUTPUT_SIZE, OUTPUT_SIZE), Image.Resampling.LANCZOS)

    temp_path = ROOT / "sd_card" / "CONFIG" / ".logo_embed_tmp.png"
    image.save(temp_path, format="PNG", optimize=True)
    data = temp_path.read_bytes()
    SRC.write_bytes(data)
    temp_path.unlink(missing_ok=True)
    return data


def main() -> None:
    if not SRC.is_file():
        raise FileNotFoundError(f"Logo not found: {SRC}")

    data = load_logo_bytes()
    HEADER.write_text(
        "\n".join(
            [
                "#pragma once",
                "",
                "#include <Arduino.h>",
                "",
                f"constexpr size_t LogoPngSize = {len(data)};",
                "extern const uint8_t LogoPng[] PROGMEM;",
                "",
            ]
        ),
        encoding="utf-8",
    )

    lines = ['#include "logo_png.h"', "", "const uint8_t LogoPng[] PROGMEM = {"]
    for index in range(0, len(data), CHUNK):
        part = data[index : index + CHUNK]
        hex_values = ", ".join(f"0x{byte:02X}" for byte in part)
        lines.append(f"    {hex_values},")
    lines.append("};")
    lines.append("")
    SOURCE.write_text("\n".join(lines), encoding="utf-8")
    print(f"Embedded {len(data)} bytes from {SRC}")


if __name__ == "__main__":
    main()
