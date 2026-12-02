#!/usr/bin/env python3
"""Line-count guardrail for the port (docs/ARCHITECTURE.md, rules 2 and 9).

Counts the lines of git-tracked text files per area and fails when an area
grows past its budget in tools/size_budget.json. Code files over the 400-line
limit are listed there with their current size; they may shrink but not grow,
and no new code file may pass 400 lines.

  python3 tools/size_budget.py --check     # CTest: shadowrun_size_budget
  python3 tools/size_budget.py --report    # print the counts
  python3 tools/size_budget.py --ratchet   # lower budgets to the current counts

--ratchet only ever lowers a budget. Raising one is a hand edit of the JSON
that a reviewer has to approve.
"""

from __future__ import annotations

import argparse
import fnmatch
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUDGET_PATH = ROOT / "tools" / "size_budget.json"
FILE_LIMIT = 400
CODE_SUFFIXES = {".cpp", ".hpp", ".h", ".inc", ".lua", ".py"}
TEXT_SUFFIXES = CODE_SUFFIXES | {".c", ".cmake", ".txt", ".tsv", ".json",
                                 ".md", ".s", ".ps1", ".java", ".sh", ".cmd"}

GC = "decompilation/ghidra_conversion/"
GP = "decompilation/gameplay/"

# Area -> include globs, exclude globs. First matching area wins.
AREAS: list[tuple[str, list[str], list[str]]] = [
    ("shipping_cpp",
     [GC + "src/*", GC + "include/*", GC + "qt_runtime/src/*"],
     []),
    ("shipping_lua_data",
     [GP + "scripts/data/*", GP + "scripts/enums.lua"],
     []),
    ("shipping_lua_logic",
     [GP + "scripts/*.lua"],
     []),
    ("shipping_data",
     [GP + "world/*", GP + "dialogue/*"],
     []),
    ("tests",
     [GC + "tests/*", GC + "qt_runtime/tests/*", GP + "tests_lua/*"],
     []),
    ("build",
     ["*CMakeLists.txt", "*.cmake"],
     []),
    ("research",
     ["research/*"],
     []),
]
# Only these areas get the per-file 400-line rule.
FILE_RULE_AREAS = {"shipping_cpp", "shipping_lua_logic", "tests"}
# Counted and reported, never checked: research is out of the shipping tree.
REPORT_ONLY = {"research"}


def tracked_files(root: Path) -> list[str]:
    try:
        out = subprocess.run(
            ["git", "-c", "core.quotepath=off", "ls-files", "-z"],
            cwd=root, check=True, capture_output=True).stdout
        return [p for p in out.decode("utf-8", "replace").split("\0") if p]
    except (OSError, subprocess.CalledProcessError):
        skip = {".git", "out", "build"}
        return [p.relative_to(root).as_posix() for p in root.rglob("*")
                if p.is_file() and not (set(p.relative_to(root).parts) & skip)]


def area_of(path: str) -> str | None:
    for name, include, exclude in AREAS:
        if any(fnmatch.fnmatchcase(path, g) for g in include) and \
                not any(fnmatch.fnmatchcase(path, g) for g in exclude):
            return name
    return None


def count_lines(path: Path) -> int:
    try:
        data = path.read_bytes()
    except OSError:
        return 0
    if b"\0" in data[:8192]:
        return 0
    return data.count(b"\n") + (1 if data and not data.endswith(b"\n") else 0)


def measure(root: Path) -> tuple[dict[str, int], dict[str, int]]:
    areas = {name: 0 for name, _, _ in AREAS}
    big: dict[str, int] = {}
    for rel in tracked_files(root):
        suffix = Path(rel).suffix.lower()
        if suffix not in TEXT_SUFFIXES and not rel.endswith("CMakeLists.txt"):
            continue
        if "/third_party/" in rel:
            continue
        area = area_of(rel)
        if area is None:
            continue
        lines = count_lines(root / rel)
        areas[area] += lines
        if area in FILE_RULE_AREAS and suffix in CODE_SUFFIXES and lines > FILE_LIMIT:
            big[rel] = lines
    return areas, big


def check(root: Path, budget: dict) -> list[str]:
    areas, big = measure(root)
    errors = []
    for name, lines in areas.items():
        limit = budget["areas"].get(name)
        if name in REPORT_ONLY:
            continue
        if limit is None:
            errors.append(f"area {name}: no budget in {BUDGET_PATH.name}")
        elif lines > limit:
            errors.append(f"area {name}: {lines} lines > budget {limit} (+{lines - limit})")
    allowed = budget.get("oversize_files", {})
    for rel, lines in sorted(big.items()):
        limit = allowed.get(rel)
        if limit is None:
            errors.append(f"{rel}: {lines} lines; new code files are limited to {FILE_LIMIT}")
        elif lines > limit:
            errors.append(f"{rel}: {lines} lines > its cap {limit} (+{lines - limit}); split it or delete code")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--report", action="store_true")
    mode.add_argument("--ratchet", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--budget", type=Path, default=BUDGET_PATH)
    args = parser.parse_args()

    budget = json.loads(args.budget.read_text(encoding="utf-8"))
    if args.report:
        areas, big = measure(args.root)
        for name, lines in areas.items():
            print(f"{name:20} {lines:8}  budget {budget['areas'].get(name)}")
        print(f"code files over {FILE_LIMIT} lines: {len(big)}")
        return 0
    if args.ratchet:
        areas, big = measure(args.root)
        for name, lines in areas.items():
            if name in REPORT_ONLY:
                continue
            old = budget["areas"].get(name)
            budget["areas"][name] = lines if old is None else min(old, lines)
        caps = budget.get("oversize_files", {})
        budget["oversize_files"] = {
            rel: min(caps.get(rel, lines), lines) for rel, lines in sorted(big.items())
            if rel in caps or not caps}
        args.budget.write_text(json.dumps(budget, indent=1, sort_keys=False) + "\n",
                               encoding="utf-8")
        print(f"ratcheted {args.budget}")
        return 0
    errors = check(args.root, budget)
    if errors:
        print("size budget exceeded (docs/ARCHITECTURE.md rules 2 and 9):", file=sys.stderr)
        for error in errors:
            print("  " + error, file=sys.stderr)
        return 1
    print("size budget ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
