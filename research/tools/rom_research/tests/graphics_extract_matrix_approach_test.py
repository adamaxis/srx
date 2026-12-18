#!/usr/bin/env python3
"""Check that GPGX approach captures are available to the asset pipeline."""

from __future__ import annotations

import struct
import subprocess
import sys
import tempfile
from pathlib import Path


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
            assert asset.read_bytes() == source.read_bytes(), frame
            header = asset.read_bytes()[:24]
            assert header[:8] == b"\x89PNG\r\n\x1a\n", frame
            assert struct.unpack(">II", header[16:24]) == (96, 80), frame
    print("graphics_extract_matrix_approach_test: 76 GPGX frames copied")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
