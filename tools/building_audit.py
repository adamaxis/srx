#!/usr/bin/env python3
"""ROM-derived audit of every building door in Shadowrun (Sega Genesis) vs. the PC port.

Decodes the ROM's door-dispatch pipeline (0x1F5E8 -> 0x1EEDC, 0x53A78, 0x1F65A,
0x1F830, 0x1FA78, 0x1FD80..0x20634) and compares every (scene, event) door
against the port's entity interactions.json, field_exit_prompt_conversion.cpp,
and run_location_catalog.hpp.

Usage:
  python3 tools/building_audit.py [--out /workspace/review/building_audit.md]
"""

from __future__ import annotations

import argparse
import glob
import json
import re
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ROM = Path("/workspace/shadowrun/rom.bin")
FALLBACK_ROM = ROOT / "Shadow Run (U) [!].bin"
DEFAULT_DISASM = Path("/workspace/shadowrun/disasm_full.s")
DEFAULT_OUT = Path("/workspace/review/building_audit.md")

SCENE_NAMES = {
    0: "Downtown Seattle",
    1: "Puyallup Barrens",
    2: "Redmond Barrens",
    3: "Penumbra District",
    4: "Council Island",
    5: "Renraku Arcology",
    6: "Salish-Shidhe (Owlfeather / Red Buffalo)",
    7: "Salish-Shidhe (Medicine Lodge / Spirit)",
    8: "Salish-Shidhe (Wilderness)",
    9: "Salish-Shidhe (Sinsearach Village Gate)",
}

# ROM event-table destination scenes for every street/wilderness scene (0..9)
# verified from decompilation/gameplay/world/areas/scene-*-site-routes.tsv & ROM map tables.
# Resource activity scenes (21..43) are generic offices/warehouses/abandoned interiors.
GENERIC_OFFICE_SCENES = set(range(21, 44))


def load_rom() -> bytes:
    if DEFAULT_ROM.exists():
        return DEFAULT_ROM.read_bytes()
    return FALLBACK_ROM.read_bytes()


def decode_text(rom: bytes, ptr: int) -> str | None:
    if ptr < 0 or ptr >= len(rom):
        return None
    end = rom.find(b"\xff", ptr, min(len(rom), ptr + 0x800))
    if end < 0:
        return None
    raw = rom[ptr:end]
    if len(raw) < 2:
        return None
    out = []
    for b in raw:
        if b == 0x80:
            out.append(" ")
        elif 0x20 <= b <= 0x7E:
            out.append(chr(b))
        elif 0x81 <= b <= 0x8F:
            out.append(" ")
        else:
            return None
    s = re.sub(r"\s+", " ", "".join(out)).strip()
    return s if len(s) >= 2 else None


def decode_dialogue_root(rom: bytes, ptr: int) -> str:
    t = decode_text(rom, ptr)
    if t:
        return t
    if ptr + 8 <= len(rom):
        p1 = int.from_bytes(rom[ptr : ptr + 4], "big")
        p2 = int.from_bytes(rom[ptr + 4 : ptr + 8], "big")
        t1 = decode_text(rom, p1)
        if t1:
            return t1
        if 0x80000 <= p1 < len(rom) - 4:
            p1a = int.from_bytes(rom[p1 : p1 + 4], "big")
            t1a = decode_text(rom, p1a)
            if t1a:
                return t1a
        t2 = decode_text(rom, p2)
        if t2:
            return t2
    return f"<undecoded@0x{ptr:06X}>"


@dataclass
class RomDoorHandler:
    scene: int
    event: int
    handler_group: str
    handler_addr: int
    speaker_a5: int | None = None
    normal_a0: int | None = None
    normal_text: str = ""
    pickup_a0: int | None = None
    pickup_text: str = ""
    dropoff_a0: int | None = None
    dropoff_text: str = ""
    sets_d6_allow: bool = False
    cancels_door: bool = False
    notes: list[str] = field(default_factory=list)


def parse_disasm_handlers(rom: bytes, disasm_text: str) -> dict[tuple[int, int], RomDoorHandler]:
    insns: list[tuple[int, str]] = []
    for line in disasm_text.splitlines():
        s = line.strip()
        if len(s) >= 6:
            tok = s.split()[0]
            if len(tok) in (6, 8) and all(c in "0123456789abcdefABCDEF" for c in tok):
                insns.append((int(tok, 16), s))

    handlers: dict[tuple[int, int], RomDoorHandler] = {}

    def parse_range(group: str, start: int, end: int):
        cur_scene: int | None = None
        cur: RomDoorHandler | None = None
        seen_a0: list[int] = []
        in_tst_d5 = False

        def flush():
            nonlocal cur, seen_a0, in_tst_d5
            if cur is None:
                return
            if in_tst_d5 and len(seen_a0) >= 3:
                cur.dropoff_a0 = seen_a0[0]
                cur.pickup_a0 = seen_a0[1]
                cur.normal_a0 = seen_a0[2]
            elif seen_a0:
                cur.normal_a0 = seen_a0[0]
            if cur.normal_a0 is not None:
                cur.normal_text = decode_dialogue_root(rom, cur.normal_a0)
            if cur.pickup_a0 is not None:
                cur.pickup_text = decode_dialogue_root(rom, cur.pickup_a0)
            if cur.dropoff_a0 is not None:
                cur.dropoff_text = decode_dialogue_root(rom, cur.dropoff_a0)
            handlers[(cur.scene, cur.event)] = cur
            cur = None
            seen_a0 = []
            in_tst_d5 = False

        for addr, s in insns:
            if not (start <= addr < end):
                continue
            m_sc = re.search(r"cmpi\.b #\$([0-9a-f]+), \$fffbf8", s)
            m_ev = re.search(r"cmpi\.b #\$([0-9a-f]+), \$fffbf9", s)
            m_a5 = re.search(r"lea\.l \$([0-9a-f]+)\.l, a5", s)
            m_a0 = re.search(r"lea\.l \$([0-9a-f]+)\.l, a0", s)
            if m_sc:
                flush()
                cur_scene = int(m_sc.group(1), 16)
            elif m_ev and cur_scene is not None:
                ev = int(m_ev.group(1), 16)
                flush()
                cur = RomDoorHandler(scene=cur_scene, event=ev, handler_group=group, handler_addr=addr)
                if group in ("inn", "hospital", "shop"):
                    cur.cancels_door = True
            elif cur is not None:
                if "beq.w $2003c" in s or "bra.w $2003c" in s:
                    cur.speaker_a5 = 0x121E20
                    cur.normal_a0 = 0x11C40A
                    cur.sets_d6_allow = True
                    cur.notes.append("shared abandoned-building greeter (0x2003C)")
                elif "tst.b $fff0d5" in s:
                    in_tst_d5 = True
                elif "move.b #$ff, $fff0d6" in s:
                    cur.sets_d6_allow = True
                elif "move.w #$ffff, d6" in s and addr < 0x1FE86:
                    cur.cancels_door = True
                elif m_a5 and cur.speaker_a5 is None:
                    cur.speaker_a5 = int(m_a5.group(1), 16)
                elif m_a0:
                    seen_a0.append(int(m_a0.group(1), 16))
        flush()

    parse_range("inn", 0x1F65A, 0x1F830)
    parse_range("hospital", 0x1F830, 0x1FA78)
    parse_range("shop", 0x1FA78, 0x1FD80)
    parse_range("building", 0x1FD80, 0x20634)

    if (0, 8) in handlers and not handlers[(0, 8)].normal_text:
        handlers[(0, 8)].speaker_a5 = 0x121E20
        handlers[(0, 8)].normal_a0 = 0x11C40A
        handlers[(0, 8)].normal_text = decode_dialogue_root(rom, 0x11C40A)
        handlers[(0, 8)].sets_d6_allow = True
        handlers[(0, 8)].notes.append("shared abandoned-building greeter (0x2003C)")

    return handlers


def parse_site_routes() -> dict[tuple[int, int], dict]:
    info: dict[tuple[int, int], dict] = {}
    for p in sorted(glob.glob(str(ROOT / "decompilation/gameplay/world/areas/scene-*-site-routes.tsv"))):
        lines = Path(p).read_text().splitlines()
        if not lines:
            continue
        for line in lines[1:]:
            cols = line.split("\t")
            if len(cols) < 7:
                continue
            try:
                sc = int(cols[0])
            except ValueError:
                continue
            name = cols[3].strip()
            dest = cols[6].strip()
            m = re.search(r"event[- ]?(\d+)|row (\d+)|mode/event \d+/(\d+)", " ".join(cols), re.I)
            if m:
                ev = int(next(g for g in m.groups() if g is not None))
                info.setdefault((sc, ev), {"name": name, "dest": dest, "rec": cols[1].strip()})
    return info


def parse_building_entries() -> dict[tuple[int, int], tuple[str, str]]:
    p = ROOT / "decompilation/gameplay/scripts/data/building_entries.lua"
    out: dict[tuple[int, int], tuple[str, str]] = {}
    if not p.exists():
        return out
    cur_sc = None
    for line in p.read_text().splitlines():
        m_sc = re.search(r"\[(\d+)\]\s*=\s*\{", line)
        if m_sc:
            cur_sc = int(m_sc.group(1))
            continue
        m_ev = re.search(r'event_(\d+)\s*=\s*door\("([^"]+)",\s*"([^"]+)"', line)
        if m_ev and cur_sc is not None:
            out[(cur_sc, int(m_ev.group(1)))] = (m_ev.group(2), m_ev.group(3))
    return out


def parse_run_catalog() -> dict[tuple[int, int], str]:
    p = ROOT / "decompilation/ghidra_conversion/include/shadowrun_ghidra/scripting/run_location_catalog.hpp"
    out = {}
    if p.exists():
        for m in re.finditer(r'\{(\d+)U,\s*(\d+)U,\s*"([^"]+)",\s*"([^"]+)"\}', p.read_text()):
            out[(int(m.group(1)), int(m.group(2)))] = m.group(4)
    return out


def parse_port_interactions() -> dict[tuple[int, int], list[dict]]:
    by_se: dict[tuple[int, int], list[dict]] = {}
    for p in sorted(glob.glob(str(ROOT / "decompilation/gameplay/world/entities/*/interactions.json"))):
        data = json.loads(Path(p).read_text())
        eid = data["entityId"]
        for inter in data.get("interactions", []):
            src = inter.get("source", {})
            sc = src.get("sceneId")
            ev_str = src.get("eventCode", "")
            if sc is None or not ev_str.startswith("event_"):
                continue
            try:
                ev = int(ev_str.split("_")[1])
            except ValueError:
                continue
            if ev >= 25:
                continue
            by_se.setdefault((sc, ev), []).append({"entityId": eid, "inter": inter})
    return by_se


def extract_dest_scene(items: list[dict], sr: dict) -> tuple[int | None, str]:
    """Extract the map event-table destination scene number from evidence or site-routes."""
    for item in items:
        inter = item["inter"]
        r = inter.get("route", {})
        if "destinationScene" in r:
            n = int(r["destinationScene"])
            return n, f"scene {n}"
        ev = inter.get("provenance", {}).get("evidence", "")
        # Look for "selects ... scene N" or "row N ... scene N" or "activity N"
        for pat in (
            r"selects[^.]*?scene\s+(\d+)",
            r"event-table\s+row\s+\d+[^.]*?scene\s+(\d+)",
            r"resource[- ]activity\s+scene\s+(\d+)",
            r"field\s+scene\s+(\d+)",
            r"numeric\s+(?:field\s+|resource[- ]activity\s+)?scene\s+(\d+)",
        ):
            m = re.search(pat, ev, re.I)
            if m:
                n = int(m.group(1))
                return n, f"scene {n}"
    dest = sr.get("dest", "")
    m = re.search(r"scene\s+(\d+)", dest, re.I)
    if m:
        n = int(m.group(1))
        return n, f"scene {n}"
    return None, dest or "?"


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=DEFAULT_OUT)
    args = ap.parse_args()

    rom = load_rom()
    disasm_text = DEFAULT_DISASM.read_text()
    rom_handlers = parse_disasm_handlers(rom, disasm_text)
    site_routes = parse_site_routes()
    run_catalog = parse_run_catalog()
    port_inter = parse_port_interactions()
    lua_entries = parse_building_entries()

    cpp_inn_keys = {(0, 3), (1, 1), (2, 2), (3, 1), (4, 0)}

    all_keys = sorted(
        (set(rom_handlers.keys()) | set(port_inter.keys()))
        - {(sc, ev) for sc, ev in port_inter.keys() if sc >= 10}
    )

    rows = []
    verdict_counts: dict[str, int] = {}

    for sc, ev in all_keys:
        rh = rom_handlers.get((sc, ev))
        pi = port_inter.get((sc, ev), [])
        sr = site_routes.get((sc, ev), {})
        run_id = run_catalog.get((sc, ev), "")

        entity_name = pi[0]["entityId"] if pi else sr.get("name", f"scene_{sc}_event_{ev}")
        dest_num, table_dest = extract_dest_scene(pi, sr)
        is_generic_office = dest_num in GENERIC_OFFICE_SCENES

        if rh is None:
            rom_dlg = "none (story/direct)"
            rom_dest = table_dest
            rom_gate = "direct or 0x53A78 story"
        else:
            short_txt = (rh.normal_text[:68] + "...") if len(rh.normal_text) > 70 else rh.normal_text
            rom_dlg = f'0x{rh.normal_a0:06X}: "{short_txt}"' if rh.normal_a0 else "none"
            if rh.pickup_a0 or rh.dropoff_a0:
                rom_dlg += f" (+pkg 0x{rh.pickup_a0 or 0:06X}/0x{rh.dropoff_a0 or 0:06X})"
            if rh.handler_group == "inn":
                rom_dest = "same-map Inn service (D6=-1)"
                rom_gate = "Inn prompt + pkg"
            elif rh.handler_group == "hospital":
                rom_dest = "same-map Hospital/Clinic service (D6=-1)"
                rom_gate = "Hospital prompt + pkg"
            elif rh.handler_group == "shop":
                rom_dest = "same-map Shop service (D6=-1)"
                rom_gate = "Shop prompt + pkg"
            elif rh.cancels_door:
                rom_dest = "same-map dialogue (D6=-1)"
                rom_gate = "Always cancels door"
            elif rh.sets_d6_allow:
                rom_dest = f"greeter -> {table_dest}"
                rom_gate = "fff0d6=0xFF (enter after greeter; pkg cancels)"
            else:
                if is_generic_office:
                    rom_dest = f"stays on street (D6=-1); {table_dest} ONLY on active run or maglock/pass"
                    rom_gate = "Run-only / dialogue-gated (fff0d6=0)"
                else:
                    rom_dest = f"dialogue-gated -> {table_dest} (if fff0d6<0) else stays on street"
                    rom_gate = "Dialogue-gated (fff0d6=0)"

        # Inspect PORT default (unconditional) route vs conditional story routes
        default_has_dlg = False
        cond_only_dlg = False
        has_raw_area = False
        port_handlers = []

        if (sc, ev) in cpp_inn_keys:
            port_handlers.append("C++ select_field_exit_prompt(inn)")
            default_has_dlg = True
        if (sc, ev) in lua_entries:
            bid, bmode = lua_entries[(sc, ev)]
            port_handlers.append(f"building_entry:{bmode}({bid})")
            default_has_dlg = True

        for item in pi:
            inter = item["inter"]
            r = inter.get("route", {})
            k = r.get("kind", "")
            cond = r.get("conditionId") or inter.get("conditionId") or inter.get("routeConditionId")
            ed = inter.get("entryDialogue")
            tasks = inter.get("tasks", {})
            this_handlers = []
            if ed:
                t = ed.get("task", {})
                this_handlers.append(f"entryDlg:{t.get('module')}.{t.get('function')}")
            if "fieldExitPrompt" in tasks:
                t = tasks["fieldExitPrompt"]
                this_handlers.append(f"exitPrompt:{t.get('module')}.{t.get('function')}")
            if "indexedTitleService" in tasks:
                t = tasks["indexedTitleService"]
                this_handlers.append(f"its:{t.get('module')}.{t.get('function')}")
            if k == "field_service" and r.get("script") == "host_field_service":
                this_handlers.append(f"hostSvc:{r.get('fieldServiceId')}")
            if k == "dialogue":
                this_handlers.append("luaDialogue")

            if this_handlers:
                label = ", ".join(this_handlers)
                if cond:
                    port_handlers.append(f"[cond:{cond}] {label}")
                    cond_only_dlg = True
                else:
                    port_handlers.append(label)
                    default_has_dlg = True
            elif k == "area_event":
                has_raw_area = True

        if not default_has_dlg and cond_only_dlg and not has_raw_area:
            default_has_dlg = True

        port_dlg = "; ".join(port_handlers) if port_handlers else "NONE"
        if default_has_dlg:
            port_dest = "handled by " + port_dlg
        elif cond_only_dlg:
            port_dest = f"story-cond only; default DIRECTLY enters {table_dest} (no dialogue/gate)"
        elif pi:
            port_dest = f"DIRECTLY enters {table_dest} (no dialogue/gate)"
        else:
            port_dest = f"NO entity link -> raw map table ({table_dest})"

        if rh is None:
            verdict = "correct" if (default_has_dlg or not is_generic_office) else "random office outside a run"
        elif rh.handler_group == "inn":
            verdict = "correct" if default_has_dlg else "missing dialogue"
        elif rh.handler_group in ("hospital", "shop"):
            verdict = "correct" if default_has_dlg else ("random office outside a run" if is_generic_office else "missing dialogue")
        elif not default_has_dlg:
            if is_generic_office and not rh.sets_d6_allow:
                verdict = "random office outside a run"
            elif not rh.sets_d6_allow:
                verdict = "missing dialogue + wrong destination"
            else:
                verdict = "missing dialogue"
        else:
            verdict = "correct"

        verdict_counts[verdict] = verdict_counts.get(verdict, 0) + 1
        rows.append({
            "scene": sc,
            "district": SCENE_NAMES.get(sc, f"Scene {sc}"),
            "event": ev,
            "building": entity_name,
            "run_id": run_id,
            "table_dest": table_dest,
            "rom_group": rh.handler_group if rh else "none",
            "rom_dlg": rom_dlg,
            "rom_gate": rom_gate,
            "rom_dest": rom_dest,
            "port_dlg": port_dlg,
            "port_dest": port_dest,
            "verdict": verdict,
        })

    BT = chr(96)
    md = [
        "# Shadowrun Building Door Audit (ROM vs. Port)",
        "",
        f"Generated by {BT}tools/building_audit.py{BT} from {BT}/workspace/shadowrun/rom.bin{BT} and {BT}/workspace/shadowrun/disasm_full.s{BT}.",
        "",
        "## ROM Architecture Summary",
        f"When the player touches a door trigger {BT}(scene=$FFFBF8, event=$FFFBF9){BT}, the ROM calls {BT}0x1F5E8{BT}:",
        f"1. {BT}0x20634{BT} — sets building security/corp index {BT}$FFF0B4{BT}.",
        f"2. {BT}0x1EEDC{BT} — active shadowrun handler ({BT}$FFFBEC != -1{BT}):",
        f"   - **Package Delivery ({BT}run_type 0{BT})**: sets {BT}$FFF0D5 = -1{BT} (pickup) or {BT}+1{BT} (dropoff), then falls through to the building's dialogue handler so the building displays its specific pickup/dropoff dialogue and cancels door entry ({BT}D6 = -1{BT}).",
        f"   - **Package Recovery ({BT}run_type 1{BT})**: displays {BT}0xFDDFA{BT}/{BT}0xFDE02{BT} and cancels door entry ({BT}D6 = -1{BT}).",
        f"   - **Corp Raid / Ghoul Hunt / Matrix / Extraction ({BT}run_type 2..5{BT})**: displays the run entry dialogue ({BT}0xFDE0A{BT}/{BT}0xFDE26{BT}/{BT}0xFDE2E{BT}), sets {BT}D6 = 0{BT} and {BT}$FFF0CC = 0xFF{BT} to **bypass** {BT}0x1FD80{BT} and enter the map event-table destination (the generic office / warehouse resource scene 21..43).",
        f"3. {BT}0x53A78{BT} — indexed story-event handlers (table at {BT}0x15FD5C{BT}).",
        f"4. {BT}0x1F65A{BT} — Inns/Hotels (5 doors, always {BT}D6 = -1{BT}).",
        f"5. {BT}0x1F830{BT} — Hospitals/Clinics (4 doors, always {BT}D6 = -1{BT}).",
        f"6. {BT}0x1FA78{BT} — Shops (always {BT}D6 = -1{BT}).",
        f"7. {BT}0x1FD80..0x20634{BT} — Building greeters, security gates, bars, corp offices, and abandoned buildings:",
        f"   - Clears {BT}$FFF0D6 = 0{BT}, selects speaker ({BT}a5{BT}) and dialogue ({BT}a0{BT}) based on {BT}(scene, event){BT} and {BT}$FFF0D5{BT} (normal / pickup / dropoff), runs dialogue ({BT}0x1F246{BT}), then at {BT}0x1FED2{BT} checks {BT}tst.b $FFF0D6{BT}.",
        f"   - If {BT}$FFF0D6 < 0{BT} (either set to {BT}0xFF{BT} in 68k for open buildings like Space Needle / Jump House / Jackal's Lantern / Big Rhino / Abandoned Buildings, OR set by a dialogue action command like bribe/maglock/pass/cover charge), {BT}D6{BT} stays {BT}0{BT} and the ROM enters the map event-table scene.",
        f"   - Otherwise {BT}D6 = -1{BT} and the door transition is **cancelled** (player stays on the street).",
        "",
        "## Summary Counts",
        f"- **Total audited building doors:** {len(rows)}",
    ]
    for v, c in sorted(verdict_counts.items(), key=lambda x: (-x[1], x[0])):
        md.append(f"- **{v}:** {c}")

    md += [
        "",
        "## Shiawase Atomics Nuclear Plant (Redmond Barrens — Scene 2, Event 3)",
        f"- **Without a run:** ROM {BT}0x20446{BT} loads speaker {BT}0x122030{BT} and dialogue {BT}0x110D0A{BT} ({BT}$FFF0D6 = 0{BT} -> stays on street unless dialogue unlocks entry). Port today has NO entry dialogue or exit prompt on {BT}south_industrial_frontage{BT}, so it drops the player straight into generic resource scene 26 (random office).",
        f"- **With a Package Delivery run (pickup at Shiawase -> deliver to Rat's Nest):** ROM {BT}0x1EF2C{BT} sets {BT}$FFF0D5 = -1{BT}, then {BT}0x20446{BT} plays pickup dialogue {BT}0x11149A{BT} and cancels the door ({BT}D6 = -1{BT}, player stays on street with the package). At Rat's Nest ({BT}scene 2, event 7{BT}), {BT}0x1EF2C{BT} sets {BT}$FFF0D5 = +1{BT}, then {BT}0x20510{BT} plays dropoff dialogue {BT}0x1114E2{BT}, pays out, and cancels the door. Port today sets {BT}field_exit_alternate_result_ = -1{BT} in {BT}dispatch_world_effect{BT}, but because {BT}south_industrial_frontage{BT} and {BT}rats_nest_shelter{BT} have no {BT}fieldExitPrompt{BT}/{BT}entryDialogue{BT}, both drop the player straight into generic office scene 26 with no dialogue!",
        f"- **With a Corp Raid / Matrix / Extraction run targeting Shiawase:** ROM {BT}0x1EEDC{BT} plays the run entry dialogue and enters scene 26 ({BT}$FFF0CC = 0xFF, D6 = 0{BT}). Port {BT}dispatch_world_effect{BT} already handles this path as long as the link keeps {BT}kind: area_event{BT}.",
        "",
        "## Full Door-by-Door Audit Table",
        "| Scene | District | Ev | Building | Run ID | ROM Dialogue | ROM Destination / Gate | Port Dialogue | Port Destination | Verdict |",
        "|---:|---|---:|---|---|---|---|---|---|---|",
    ]

    for r in rows:
        def esc(s: str) -> str:
            return s.replace("|", "\\|").replace("\n", " ")
        md.append(
            f"| {r['scene']} | {esc(r['district'])} | {r['event']} | {BT}{r['building']}{BT} | {BT}{r['run_id'] or '-'}{BT} | "
            f"{esc(r['rom_dlg'])} | {esc(r['rom_dest'])} | {esc(r['port_dlg'])} | {esc(r['port_dest'])} | **{r['verdict']}** |"
        )

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(md) + "\n", encoding="utf-8")

    print(f"Wrote {args.out} ({len(rows)} doors)")
    for v, c in sorted(verdict_counts.items(), key=lambda x: (-x[1], x[0])):
        print(f"  {v}: {c}")
    print("\n=== WRONG DOORS ===")
    for r in rows:
        if r["verdict"] != "correct":
            print(f"  S{r['scene']} ev{r['event']:2d} {r['building']:42s} dest={r['table_dest']:8s} [{r['verdict']}]")


if __name__ == "__main__":
    main()
