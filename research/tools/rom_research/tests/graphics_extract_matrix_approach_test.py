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


def rgba_png_rows(image: bytes) -> tuple[int, int, list[bytes]]:
    chunks = png_chunks(image)
    header = chunks[b"IHDR"][0]
    width, height = struct.unpack(">II", header[:8])
    assert header[8:10] == bytes((8, 6))
    assert header[12] == 0
    decoded = zlib.decompress(b"".join(chunks[b"IDAT"]))
    stride = width * 4 + 1
    assert len(decoded) == stride * height
    rows = [decoded[y * stride:(y + 1) * stride] for y in range(height)]
    assert all(row[0] == 0 for row in rows)
    return width, height, rows


def main() -> int:
    extractor, rom, fixtures = map(Path, sys.argv[1:4])
    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory)
        subprocess.run(
            [str(extractor), str(rom), str(fixtures), str(output),
             "--matrix-approach-render-assets"],
            check=True,
        )
        model_output = output / "rom-models"
        subprocess.run(
            [str(extractor), str(rom), str(model_output),
             "--matrix-world-models"],
            check=True,
        )
        rom_model = model_output / "matrix-world-model-1.png"
        model_width, model_height, model_rows = rgba_png_rows(
            rom_model.read_bytes())
        assert (model_width, model_height) == (96, 80)
        final_capture = png_chunks(
            (fixtures / "approach_render_75.png").read_bytes())
        final_indices = zlib.decompress(b"".join(final_capture[b"IDAT"]))
        expected_rom_palette: dict[int, bytes] = {}
        for y in range(model_height):
            source_row = final_indices[y * 97:(y + 1) * 97]
            model_row = model_rows[y]
            assert source_row[0] == 0, y
            for x, palette_index in enumerate(source_row[1:]):
                rom_pixel = model_row[1 + x * 4:5 + x * 4]
                prior = expected_rom_palette.setdefault(palette_index, rom_pixel)
                assert prior == rom_pixel, (palette_index, x, y)
        assert set(expected_rom_palette) == set(range(9))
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
                    source_color = palette[palette_index * 3:palette_index * 3 + 3]
                    alpha = 0 if palette_index == 0 else 255
                    actual = asset_row[1 + x * 4:5 + x * 4]
                    assert len(source_color) == 3 and actual[3] == alpha, (frame, x, y)
                    assert actual[:3] == expected_rom_palette[palette_index][:3], (frame, x, y)
                    if frame == 1 and (x, y) == (0, 1):
                        assert palette_index == 1
                        assert actual == bytes((0, 0, 0, 255))
        capture_final = output / "cyberspace/matrix/approach-frame-75.png"
        _, _, capture_rows = rgba_png_rows(capture_final.read_bytes())
        assert capture_rows == model_rows
    print("graphics_extract_matrix_approach_test: 76 RGBA frames generated")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
