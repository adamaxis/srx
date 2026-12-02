#!/usr/bin/env python3
"""Every asset the game requires must exist on a clean checkout.

A path in decompilation/assets/resources.tsv is loaded at startup; if it is
missing the launcher stops with assets_missing before opening a window. A
clean checkout has only git-tracked files plus what shadowrun_graphics_extract
writes, so each required path must be one of those two.

  assets_required_check.py <extracted-list>

<extracted-list> is written by cmake/srx_extract_assets.cmake next to its
stamp (srx_assets_extracted.stamp.list). CTest: shadowrun_assets_required_tracked.
"""

from __future__ import annotations

import csv
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSETS = "decompilation/assets"


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    listing = Path(sys.argv[1])
    if not listing.is_file():
        print(f"{listing} is missing: build the srx_extract_assets target "
              "(SRX_AUTO_EXTRACT_ASSETS=ON) first", file=sys.stderr)
        return 2
    extracted = {line.strip() for line in listing.read_text(encoding="utf-8").splitlines()
                 if line.strip()}
    out = subprocess.run(["git", "-c", "core.quotepath=off", "ls-files", "-z", ASSETS],
                         cwd=ROOT, check=True, capture_output=True).stdout
    prefix = ASSETS + "/"
    tracked = {p[len(prefix):] for p in out.decode("utf-8").split("\0") if p.startswith(prefix)}
    if not extracted or not tracked:
        print("empty extractor list or no tracked assets", file=sys.stderr)
        return 1
    missing = []
    with open(ROOT / ASSETS / "resources.tsv", encoding="utf-8", newline="") as handle:
        for row in csv.DictReader(handle, delimiter="\t"):
            path = (row.get("path") or "").strip()
            if path and path not in tracked and path not in extracted:
                missing.append(f"{row.get('alias')}\t{path}")
    if missing:
        print(f"{len(missing)} required assets are neither git-tracked nor extractor "
              "output; a clean checkout would stop with assets_missing:", file=sys.stderr)
        for line in missing:
            print("  " + line, file=sys.stderr)
        return 1
    print(f"assets ok: {len(tracked)} tracked, {len(extracted)} extracted")
    return 0


if __name__ == "__main__":
    sys.exit(main())
