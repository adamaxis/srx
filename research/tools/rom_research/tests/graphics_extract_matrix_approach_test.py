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
            source_header = source_chunks[b"IHDR"][0]
            header = asset_chunks[b"IHDR"][0]
            assert struct.unpack(">II", source_header[:8]) == (96, 80), frame
            assert source_header[8:10] == bytes((8, 3)), frame
            assert struct.unpack(">II", header[:8]) == (96, 80), frame
            assert header[8:10] == bytes((8, 6)), frame
            palette = source_chunks[b"PLTE"][0]
            assert palette[:6] == bytes(6), frame
            source_rows = zlib.decompress(b"".join(source_chunks[b"IDAT"]))
            asset_rows = zlib.decompress(b"".join(asset_chunks[b"IDAT"]))
            source_stride = 96 + 1
            asset_stride = 96 * 4 + 1
            for y in range(80):
                source_row = source_rows[y * source_stride:(y + 1) * source_stride]
                asset_row = asset_rows[y * asset_stride:(y + 1) * asset_stride]
                assert source_row[0] == 0 and asset_row[0] == 0, (frame, y)
                for x, palette_index in enumerate(source_row[1:]):
                    color = palette[palette_index * 3:palette_index * 3 + 3]
                    alpha = 0 if palette_index == 0 else 255
                    actual = asset_row[1 + x * 4:5 + x * 4]
                    assert actual == color + bytes((alpha,)), (frame, x, y)
                    if frame == 1 and (x, y) == (0, 1):
                        assert palette_index == 1 and actual == bytes((0, 0, 0, 255))
    print("graphics_extract_matrix_approach_test: 76 RGBA frames generated")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
