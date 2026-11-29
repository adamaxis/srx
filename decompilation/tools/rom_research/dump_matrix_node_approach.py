#!/usr/bin/env python3
"""Extract the ROM's Matrix IC-combo selectors and sprite-frame tables."""

from __future__ import annotations

import argparse
import struct
from pathlib import Path


ROM_DEFAULT = Path("Shadow Run (U) [!].bin")
IC_SELECTOR_TABLE = 0x0E31A7
EFFECT_MODE_POINTERS = 0x01A9CE
DEFAULT_DESCRIPTOR = 0x01AA10
COMPACT_ENTRY_STREAM = 0x14C186
COMPACT_ENTRY_DELAYS = 0x14C1EB
EFFECT_MODE_COUNT = 9
IC_COMBO_COUNT = 27
DESCRIPTOR_SIZE = 6
FRAME_HEADER_SIZE = 8
SPRITE_RECORD_SIZE = 8


def u16(data: bytes, offset: int) -> int:
    return struct.unpack_from(">H", data, offset)[0]


def u32(data: bytes, offset: int) -> int:
    return struct.unpack_from(">I", data, offset)[0]


def s16(value: int) -> int:
    return value - 0x10000 if value & 0x8000 else value


def checked_slice(data: bytes, offset: int, size: int) -> bytes:
    result = data[offset : offset + size]
    if len(result) != size:
        raise ValueError(f"ROM range 0x{offset:X}..0x{offset + size:X} is truncated")
    return result


def enum_mode(value: int) -> str:
    if value == 0xFF:
        return "E.MatrixWorldEffectMode.NO_MODE"
    if 0 <= value < EFFECT_MODE_COUNT:
        return f"E.MatrixWorldEffectMode.MODE_{value:02X}"
    raise ValueError(f"unsupported ROM effect-mode selector 0x{value:02X}")


def read_sprite_frame(data: bytes, pointer_address: int, pointer_entry_address: int) -> dict:
    header = checked_slice(data, pointer_address, FRAME_HEADER_SIZE)
    cursor = pointer_address + FRAME_HEADER_SIZE
    records = []
    while True:
        first_word = u16(data, cursor)
        if first_word == 0x8000:  # 0x13BE returns on this word.
            terminator = checked_slice(data, cursor, 2)
            break
        raw = checked_slice(data, cursor, SPRITE_RECORD_SIZE)
        words = struct.unpack(">4H", raw)
        records.append(
            {
                "address": cursor,
                "bytes": raw,
                "x_offset": s16(words[0]),
                "y_offset": s16(words[1]),
                "sprite_byte": words[2] & 0xFF,
                "pattern_offset": words[3],
            }
        )
        cursor += SPRITE_RECORD_SIZE
    return {
        "pointer_entry_address": pointer_entry_address,
        "pointer_entry_bytes": checked_slice(data, pointer_entry_address, 4),
        "address": pointer_address,
        "header_bytes": header,
        "sprite_list_address": pointer_address + FRAME_HEADER_SIZE,
        "sprite_records": records,
        "terminator_address": cursor,
        "terminator_bytes": terminator,
    }


def read_effect_mode(data: bytes, mode: int) -> dict:
    pointer_entry_address = EFFECT_MODE_POINTERS + mode * 4
    descriptor_address = u32(data, pointer_entry_address)
    descriptor = checked_slice(data, descriptor_address, DESCRIPTOR_SIZE)
    cadence, frame_count = descriptor[0], descriptor[1]
    frame_pointer_table_address = u32(descriptor, 2)
    pointer_bytes = checked_slice(data, frame_pointer_table_address, frame_count * 4)
    frames = []
    for index in range(frame_count):
        entry_address = frame_pointer_table_address + index * 4
        frame_address = u32(data, entry_address)
        frames.append(read_sprite_frame(data, frame_address, entry_address))
    return {
        "id": mode,
        "pointer_entry_address": pointer_entry_address,
        "pointer_entry_bytes": checked_slice(data, pointer_entry_address, 4),
        "descriptor_address": descriptor_address,
        "descriptor_bytes": descriptor,
        "cadence": cadence,
        "frame_count": frame_count,
        "frame_pointer_table_address": frame_pointer_table_address,
        "frame_pointer_bytes": pointer_bytes,
        "frames": frames,
    }


def read_compact_entry(data: bytes) -> dict:
    address = COMPACT_ENTRY_STREAM
    header = data[address]
    expected_frames = header + 1  # 0x268EC loads this byte; DBF publishes N+1.
    cursor = address + 1
    delay_cursor = COMPACT_ENTRY_DELAYS
    rendered_frames = 0
    camera_commands = 0
    delay_values = []
    elapsed_vblanks = 0
    camera_x = 0x11E
    camera_y = 0xE4
    horizontal_samples = 0
    vertical_samples = 0
    previous_horizontal_samples = 0
    previous_vertical_samples = 0
    frames = []

    while rendered_frames < expected_frames:
        first = data[cursor]
        if first & 0x80:
            camera_commands += 1
            camera_x -= (first >> 4) & 0x07
            camera_y -= first & 0x07
            cursor += 1
            # The camera branch sets D5=0 before returning to 0x267F0.
            elapsed_vblanks += 1
            continue
        second = data[cursor + 1]
        horizontal_samples += first >> 4
        cursor += 2
        if second == 0:
            delay = data[delay_cursor]
            delay_values.append(delay)
            delay_cursor += 1
            # D5=delay: DBF performs delay+1 additional wait calls.
            elapsed_vblanks += delay + 1
        else:
            # 0x2685E renders a frame after the three waits at 0x267F0.
            elapsed_vblanks += 3
            rendered_frames += 1
            vertical_samples += second & 0x0F
            frames.append(
                {
                    "index": rendered_frames,
                    "vblank": elapsed_vblanks,
                    "camera_x": camera_x,
                    "camera_y": camera_y,
                    # 0x268E6 adds the camera to the first packet's local (0,0);
                    # Genesis SAT coordinates then subtract the 128-pixel bias.
                    "screen_x": camera_x - 0x80,
                    "screen_y": camera_y - 0x80,
                    "horizontal_samples": horizontal_samples,
                    "vertical_samples": vertical_samples,
                    # These are the per-frame additions to the resampler's
                    # requested sample counts, not Qt image dimensions.
                    "scale_step_x": horizontal_samples - previous_horizontal_samples,
                    "scale_step_y": vertical_samples - previous_vertical_samples,
                }
            )
            previous_horizontal_samples = horizontal_samples
            previous_vertical_samples = vertical_samples

    command_bytes = checked_slice(data, address, cursor - address)
    raw_delays = checked_slice(data, COMPACT_ENTRY_DELAYS, len(delay_values))
    duration = expected_frames * 3 + camera_commands + sum(
        delay + 1 for delay in delay_values
    )
    return {
        "system_id": 2,
        "node_index": 2,
        "world_model_id": 2,
        "stream_address": address,
        "stream_bytes": command_bytes,
        "stream_end_address": cursor,
        "delay_address": COMPACT_ENTRY_DELAYS,
        "delay_bytes": raw_delays,
        "rendered_frame_count": rendered_frames,
        "camera_command_count": camera_commands,
        "delay_values": delay_values,
        "duration_vblanks": duration,
        "frames": frames,
    }


def extract(data: bytes) -> dict:
    selectors = []
    for combo in range(IC_COMBO_COUNT):
        address = IC_SELECTOR_TABLE + combo * 2
        raw = checked_slice(data, address, 2)
        selectors.append(
            {
                "id": combo,
                "address": address,
                "bytes": raw,
                "normal_mode": raw[0],
                "alternate_mode": raw[1],
            }
        )
    modes = [read_effect_mode(data, mode) for mode in range(EFFECT_MODE_COUNT)]
    default = checked_slice(data, DEFAULT_DESCRIPTOR, DESCRIPTOR_SIZE)
    return {
        "selectors": selectors,
        "selector_bytes": checked_slice(data, IC_SELECTOR_TABLE, IC_COMBO_COUNT * 2),
        "mode_pointer_bytes": checked_slice(data, EFFECT_MODE_POINTERS, EFFECT_MODE_COUNT * 4),
        "modes": modes,
        "default": {
            "address": DEFAULT_DESCRIPTOR,
            "bytes": default,
            "cadence": default[0],
            "frame_count": default[1],
            "frame_pointer_table_address": u32(default, 2),
        },
        "compact_entry": read_compact_entry(data),
    }


def lua_bytes(raw: bytes) -> str:
    return "{ " + ", ".join(f"0x{value:02X}" for value in raw) + " }"


def mode_enum(value: int) -> str:
    return enum_mode(value)


def render_lua(result: dict) -> str:
    lines = [
        "-- Extracted by decompilation/tools/rom_research/dump_matrix_node_approach.py.",
        "-- ROM byte addresses are file offsets in the 2 MiB US ROM.",
        "local E = require(\"enums\")",
        "",
        "return {",
        "    selector_table_address = 0x0E31A7, -- 0x19B40 indexes by node IC combo [C]",
        "    selector_table_bytes = " + lua_bytes(result["selector_bytes"]) + ",",
        "    ic_combos = {",
    ]
    for selector in result["selectors"]:
        combo = selector["id"]
        lines.extend(
            [
                f"        [E.MatrixIcComboId.COMBO_{combo:02X}] = {{",
                f"            rom_address = 0x{selector['address']:06X},",
                f"            bytes = {lua_bytes(selector['bytes'])},",
                f"            normal_mode = {mode_enum(selector['normal_mode'])},",
                f"            alternate_mode = {mode_enum(selector['alternate_mode'])},",
                "        },",
            ]
        )
    lines.extend(
        [
            "    },",
            "    mode_pointer_table_address = 0x01A9CE, -- 0x1A908 selects one longword [C]",
            "    mode_pointer_table_bytes = " + lua_bytes(result["mode_pointer_bytes"]) + ",",
            "    effect_modes = {",
        ]
    )
    for mode in result["modes"]:
        mode_id = mode["id"]
        lines.extend(
            [
                f"        [E.MatrixWorldEffectMode.MODE_{mode_id:02X}] = {{",
                f"            pointer_entry_address = 0x{mode['pointer_entry_address']:06X},",
                f"            pointer_entry_bytes = {lua_bytes(mode['pointer_entry_bytes'])},",
                f"            descriptor_address = 0x{mode['descriptor_address']:06X},",
                f"            descriptor_bytes = {lua_bytes(mode['descriptor_bytes'])},",
                f"            cadence = {mode['cadence']},",
                f"            frame_count = {mode['frame_count']},",
                f"            frame_pointer_table_address = 0x{mode['frame_pointer_table_address']:06X},",
                f"            frame_pointer_bytes = {lua_bytes(mode['frame_pointer_bytes'])},",
                "            frames = {",
            ]
        )
        for frame in mode["frames"]:
            lines.extend(
                [
                    "                {",
                    f"                    pointer_entry_address = 0x{frame['pointer_entry_address']:06X},",
                    f"                    pointer_entry_bytes = {lua_bytes(frame['pointer_entry_bytes'])},",
                    f"                    address = 0x{frame['address']:06X},",
                    f"                    header_bytes = {lua_bytes(frame['header_bytes'])},",
                    f"                    sprite_list_address = 0x{frame['sprite_list_address']:06X},",
                    "                    sprite_records = {",
                ]
            )
            for record in frame["sprite_records"]:
                lines.extend(
                    [
                        "                        {",
                        f"                            address = 0x{record['address']:06X},",
                        f"                            bytes = {lua_bytes(record['bytes'])},",
                        f"                            x_offset = {record['x_offset']},",
                        f"                            y_offset = {record['y_offset']},",
                        f"                            sprite_byte = 0x{record['sprite_byte']:02X},",
                        f"                            pattern_offset = 0x{record['pattern_offset']:04X},",
                        "                        },",
                    ]
                )
            lines.extend(
                [
                    "                    },",
                    f"                    terminator_address = 0x{frame['terminator_address']:06X},",
                    f"                    terminator_bytes = {lua_bytes(frame['terminator_bytes'])},",
                    "                },",
                ]
            )
        lines.extend(["            },", "        },"])
    default = result["default"]
    lines.extend(
        [
            "    },",
            "    default_selector = {",
            f"        rom_address = 0x{default['address']:06X}, -- negative mode path at 0x1A936 [C]",
            f"        bytes = {lua_bytes(default['bytes'])},",
            f"        cadence = {default['cadence']},",
            f"        frame_count = {default['frame_count']},",
            f"        frame_pointer_table_address = 0x{default['frame_pointer_table_address']:06X},",
            "    },",
        ]
    )
    entry = result["compact_entry"]
    lines.extend(
        [
            "    qa_compact_entry = {",
            f"        system_id = {entry['system_id']},",
            f"        node_index = {entry['node_index']},",
            f"        world_model_id = E.MatrixWorldModelId.MODEL_{entry['world_model_id']:02X},",
            f"        stream_address = 0x{entry['stream_address']:06X}, -- selected by nonzero function id at 0x267C8 [C]",
            f"        stream_bytes = {lua_bytes(entry['stream_bytes'])},",
            f"        stream_end_address = 0x{entry['stream_end_address']:06X},",
            f"        delay_address = 0x{entry['delay_address']:06X}, -- 0x267E4 [C]",
            f"        delay_bytes = {lua_bytes(entry['delay_bytes'])},",
            f"        rendered_frame_count = {entry['rendered_frame_count']},",
            f"        camera_command_count = {entry['camera_command_count']},",
            "        delay_values = { " + ", ".join(str(x) for x in entry["delay_values"]) + " },",
            f"        duration_vblanks = {entry['duration_vblanks']},",
            "        frames = {",
        ]
    )
    for frame in entry["frames"]:
        lines.append(
            "            { "
            f"index = {frame['index']}, vblank = {frame['vblank']}, "
            f"camera_x = 0x{frame['camera_x']:03X}, "
            f"camera_y = 0x{frame['camera_y']:03X}, "
            f"screen_x = {frame['screen_x']}, screen_y = {frame['screen_y']}, "
            f"horizontal_samples = {frame['horizontal_samples']}, "
            f"vertical_samples = {frame['vertical_samples']}, "
            f"scale_step_x = {frame['scale_step_x']}, "
            f"scale_step_y = {frame['scale_step_y']} "
            "},"
        )
    lines.extend(
        [
            "        },",
            "    },",
            "}",
            "",
        ]
    )
    return "\n".join(lines)


def print_summary(result: dict) -> None:
    print(f"{IC_COMBO_COUNT} IC combo selectors from ROM 0x{IC_SELECTOR_TABLE:06X}")
    for mode in result["modes"]:
        sprite_counts = [len(frame["sprite_records"]) for frame in mode["frames"]]
        print(
            f"mode 0x{mode['id']:02X}: descriptor=0x{mode['descriptor_address']:06X}, "
            f"list=0x{mode['frame_pointer_table_address']:06X}, "
            f"frames={mode['frame_count']}, sprites/frame={sprite_counts}"
        )
    entry = result["compact_entry"]
    print(
        f"compact QA entry system {entry['system_id']}/node {entry['node_index']}: "
        f"{entry['rendered_frame_count']} frames + {entry['camera_command_count']} camera "
        f"commands + delays {entry['delay_values']} = {entry['duration_vblanks']} VBlanks"
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, default=ROM_DEFAULT)
    parser.add_argument("--lua-output", type=Path)
    args = parser.parse_args()

    rom = args.rom.read_bytes()
    result = extract(rom)
    if args.lua_output:
        args.lua_output.write_text(render_lua(result), encoding="utf-8")
        print(f"Wrote Lua tables from {args.rom} to {args.lua_output}")
    print_summary(result)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
