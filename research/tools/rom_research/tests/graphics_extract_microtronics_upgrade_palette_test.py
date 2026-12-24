#!/usr/bin/env python3
"""Check MicroTronics icons use their ROM-selected CRAM line."""

from __future__ import annotations

import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def genesis_color(word: int) -> tuple[int, int, int]:
    expand = lambda value: (value << 5) | (value << 2) | (value >> 1)
    return (
        expand((word >> 1) & 7),
        expand((word >> 5) & 7),
        expand((word >> 9) & 7),
    )


def read_bmp_pixel(image: bytes, x: int, y: int) -> tuple[int, int, int, int]:
    offset = struct.unpack_from("<I", image, 10)[0]
    width = struct.unpack_from("<i", image, 18)[0]
    height = struct.unpack_from("<i", image, 22)[0]
    row = y if height < 0 else abs(height) - 1 - y
    pixel = offset + (row * width + x) * 4
    blue, green, red, alpha = image[pixel:pixel + 4]
    return red, green, blue, alpha


def main() -> int:
    extractor, rom_path = map(Path, sys.argv[1:3])
    rom = rom_path.read_bytes()
    palette = [
        genesis_color(struct.unpack_from(">H", rom, 0xE2E9A + index * 2)[0])
        for index in range(16)
    ]
    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory)
        subprocess.run(
            [str(extractor), str(rom_path), str(output),
             "--microtronics-upgrade-icons"],
            check=True,
        )
        icon = (output / "menu/field/microtronics-upgrade-memory.bmp").read_bytes()
        samples = (
            (0, 0, 11, (0, 0, 73)),
            (10, 9, 4, (109, 109, 109)),
            (17, 0, 7, (255, 255, 255)),
        )
        for x, y, color_index, expected in samples:
            assert palette[color_index] == expected
            assert read_bmp_pixel(icon, x, y) == (*expected, 255)
    print("MicroTronics memory icon matches live ROM palette line 1")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
