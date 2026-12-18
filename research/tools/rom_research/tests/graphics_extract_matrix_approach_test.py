#!/usr/bin/env python3
"""Check that GPGX approach captures are available to the asset pipeline."""

from __future__ import annotations

import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path


def png_chunks(image: bytes) -> dict[bytes, list[bytes]]:
    chunks: dict[bytes, list[bytes]] = {}
    offset = 8
    while offset < len(image):
        size = struct.unpack_from(">I", image, offset)[0]
        kind = image[offset + 4:offset + 8]
        chunks.setdefault(kind, []).append(image[offset + 8:offset + 8 + size])
        offset += size + 12
        if kind == b"IEND":
            break
    return chunks


def main() -> int:
    extractor, fixtures = Path(sys.argv[1]), Path(sys.argv[2])
    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory)
        subprocess.run(
            [str(extractor), str(fixtures), str(output),
             "--matrix-approach-render-assets"],
            check=True,
        )
        for frame in range(76):
            source = fixtures / f"approach_render_{frame:02}.png"
            asset = output / "cyberspace/matrix" / f"approach-frame-{frame}.png"
            source_chunks = png_chunks(source.read_bytes())
            asset_chunks = png_chunks(asset.read_bytes())
            header = asset_chunks[b"IHDR"][0]
            assert struct.unpack(">II", header[:8]) == (96, 80), frame
            assert header[8:10] == bytes((8, 6)), frame
            assert source_chunks[b"PLTE"][0][:6] == bytes(6), frame
            rows = zlib.decompress(b"".join(asset_chunks[b"IDAT"]))
            stride = 96 * 4 + 1
            transparent = rows[1:5]
            black_content = rows[stride + 1:stride + 5]
            assert transparent == bytes((0, 0, 0, 0)), frame
            if frame == 1:
                assert black_content == bytes((0, 0, 0, 255)), frame
    print("graphics_extract_matrix_approach_test: 76 RGBA frames generated")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
