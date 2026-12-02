# SRX shrink plan

Measured read-only on `port-fixes` at `9407ad183`, in a separate worktree at `/workspace/srx_audit`. Nothing was changed, committed or deleted. Raw data is in `/workspace/review/audit/`, listed in `README.md` there. The target code structure is in `ARCHITECTURE_v2.md` (it replaces v1 `ARCHITECTURE.md`; see `ARCHITECTURE_OPTIONS.md` for why). Each phase below is a migration step toward it. Phases 5, 6, 7 and 8 were revised for v2 on 2026-12-02.

## 1. Headline numbers

The tracked tree is 11,942 files and 600 MB. 558 MB of that is binary: 8,866 files, mostly extracted BMP and FLAC, plus the ROM twice. The remaining 3,076 text files are 41.8 MB and 725k lines.

| Bucket | Files | Lines | Bytes |
|---|---:|---:|---:|
| **SHIPPING C++, first-party, actually linked into the game exe** | 355 | **134,158** | 5.73 MB |
| SHIPPING Lua logic (`gameplay/scripts`, minus data tables) | 160 | **34,059** | 1.38 MB |
| SHIPPING Lua data tables (`scripts/data/*`, `enums.lua`) | 36 | 18,808 | 1.10 MB |
| SHIPPING data tsv/json (`gameplay/world`, `dialogue`) | 686 | 17,606 | 1.11 MB |
| Third-party in exe (Lua 5.4.9, dr_flac) | 53 | 38,632 | 1.30 MB |
| **Shipping first-party code** (C++ + Lua logic) | | **168,217** | **7.1 MB** |
| TESTS: C++/Python (`qt_runtime/tests`, `tests/`) | 193 | 169,831 | 8.34 MB |
| TESTS: Lua (`tests_lua`, fixtures included) | 237 | 70,741 | 6.51 MB |
| RESEARCH: Ghidra export (911 decompiled .cpp, asm, tsv) | 916 | 72,095 | 2.54 MB |
| RESEARCH: tools (`rom_research`, py/ps1/java) | 60 | 39,341 | 1.86 MB |
| C++ not in the exe: `asset_import` (Genesis bus emulation and extractor) | 41 | 35,581 | 1.56 MB |
| C++ not in the exe: other (conversion-only, orphans) | 32 | 4,253 | 0.18 MB |
| Docs and notes | 264 | 60,442 | 6.09 MB |
| Generated asset catalogs (`assets/*.tsv`, `*.json`) | 25 | 22,931 | 3.81 MB |
| CMake | 10 | 5,857 | 0.32 MB |

- **Total vs shipping.** Shipping first-party code is 168k of 725k lines, which is 23%. Tests, QA and fixtures are 241k lines, 1.4 times the shipping code. Research and export are 111k. Docs are 60k.
- **The owner's "10x" holds only for the whole tree.** The whole text tree is about 20 times the 2 MB ROM. Shipping source alone is about 3.4 times the ROM's size in bytes.
- **The ROM is mostly art, audio and text.** Ghidra found 911 functions in it, 111 KB of 68000 code. Their decompiled C output is 36.7k lines.
- **We ship 168k lines to port roughly 37k lines' worth of identified logic.** This needs a caveat. Ghidra's function coverage may be incomplete, and `rom_coverage` tracks that.
- **The linked exe only contains part of what the CMake graph suggests.** I linked it with `--gc-sections` and read the map.
  - `asset_import` (35.6k lines) and `graphics_extract.cpp` are not in the shipping exe. They are used by the extractor and by tests.
  - Of the 133 conversion modules in the static library, 116 are pulled into the exe.
  - Within the shipping exe's own first-party code, 583 non-template functions are unreachable. Together they are about 116 KB of machine code, roughly 8% of the compiled logic. Many whole `*_conversion.cpp` objects keep under 1.5 KB live.
- **qt_runtime/CMakeLists.txt is 4,416 lines.** The workbench configuration (Qt off) builds about 280 per-contract test executables.

### Where the shipping C++ bytes go now (134,158 lines)

| Area | Lines |
|---|---:|
| `qt_runtime/src/field/*`: `FieldSceneRuntime` plus 13 partial .cpp files | 47.7k |
| "Conversion" modules: 121 `src/**/*_conversion.cpp` plus `include/shadowrun_ghidra/**` headers | ~45.5k |
| Lua bindings: `game_script_runtime.cpp` 18.0k, TSV loader 2.8k, cyberdeck bindings 0.9k, hpp 4.1k | 25.9k |
| Dialogue, menus, audio, render, persistence, refactor stubs | ~10.5k |
| App window and frame debug server | 4.7k |

## 2. Top 30 files by lines

Full 200-file list: `top_files_by_lines.tsv`.

| # | Lines | File | What it is |
|--:|---:|---|---|
| 1 | 84,963 | `qt_runtime/tests/qa/ghidra_conversion_qt_qa_main.cpp` | One QA program. `main()` alone is 33,607 lines and dispatches 255 `--flags`; 129 functions. |
| 2 | 29,141 | `export/disassembly.s` | Raw disassembly. |
| 3 | 22,015 | `qt_runtime/src/field/field_scene_runtime.cpp` | Shipping. The field "god class". |
| 4 | 19,079 | `qt_runtime/tests/scripting/game_script_runtime_test.cpp` | Test. |
| 5 | 17,964 | `src/scripting/game_script_runtime.cpp` | Shipping. About 88 hand-written C++ to Lua marshalling methods. |
| 6 | 14,825 | `tools/rom_research/graphics_extract.cpp` | Extractor tool. |
| 7 | 12,760 | `third_party/dr_libs/dr_flac.h` | Third-party. |
| 8 | 10,937 | `gameplay/scripts/data/field_contact_dialogue_rows.lua` | Generated data committed as Lua. The header carries ROM addresses. |
| 9 | 10,053 | `tests_lua/fixtures/gpgx_stoker_exit_pedestrians/gpgx_route_frames.tsv` | Test fixture. |
| 10 | 9,560 | `asset_import/src/rendering/graphics_import.cpp` | Genesis graphics emulation; not in the exe. |
| 11 | 9,176 | `assets/resources.tsv` | Generated catalog. |
| 12 | 8,677 | `assets/catalog.tsv` | Generated catalog. |
| 13 | 7,496 | `asset_import/src/session/session.cpp` | Genesis RAM-bus game logic; not in the exe. |
| 14 | 7,382 | `tools/map_entity_viewer/map_entity_viewer.py` | Tool. |
| 15 | 6,268 | `tests/qa/ghidra_conversion_qt_qa_window_methods.inc` | QA, included into the main file. |
| 16 | 5,904 | `asset_import/src/field/native_port.cpp` | Genesis structures; not in the exe. |
| 17 | 5,247 | `tests/gameplay_script_menu_route_conversion_test.cpp` | Test. |
| 18 | 4,416 | `qt_runtime/CMakeLists.txt` | Build file. |
| 19 | 3,479 | `qt_runtime/src/field/field_scene_runtime.hpp` | Shipping. About 250 data members. |
| 20 | 3,264 | `include/.../scripting/game_script_runtime.hpp` | Shipping. |
| 21 | 3,205 | `qt_runtime/src/app/ghidra_conversion_qt_window.hpp` | Shipping. |
| 22 | 3,051 | `tests_lua/fixtures/map_coverage/rows.tsv` | Test fixture. |
| 23 | 3,048 | `tests_lua/fixtures/map_coverage/baseline_results.tsv` | Test fixture. |
| 24 | 3,004 | `export/call-sites.tsv` | Research. |
| 25 | 2,855 | `tests_lua/reference/actor_ai_bfa3908.lua` | Frozen old implementation, kept for equivalence tests. |
| 26 | 2,850 | `qt_runtime/tests/qa/map_coverage_qa.hpp` | QA. |
| 27 | 2,843 | `src/scripting/world_content_tsv_loader.cpp` | Shipping. |
| 28 | 2,818 | `export/SCRATCHPAD.md` | Notes. |
| 29 | 2,789 | `qt_runtime/tests/dialogue/field_dialogue_runtime_test.cpp` | Test. |
| 30 | 2,730 | `tests_lua/field_random_events_tests.lua` | Test. |

(`dgc/` is `decompilation/ghidra_conversion/`; `qt_runtime/...` paths are relative to it.)

## 3. What compiles into the shipping exe

Target `shadowrun_ghidra_conversion_qt` is 38 objects from `qt_runtime/src`, plus these archive members: `libshadowrun_ghidra_conversion_modules` (116 of 133), `..._conversion_runtime` (5 of 6), `..._gameplay_script_runtime` (3), and Lua 5.4.9 (26). `dr_flac.h` is also in the exe.

**Not in the exe**, but built by the same CMake tree:
- `libshadowrun_ghidra_asset_import` and `libshadowrun_ghidra_asset_import_support` (0 members pulled).
- 65 executables in the Qt configuration, including `shadowrun_ghidra_conversion_qt_qa`. It is 232 sources and 252k lines, and it is the biggest binary.
- `shadowrun_graphics_extract`.
- Roughly 280 per-contract test executables in the Qt-off workbench configuration.
- Orphans in no target at all (about 2.0k lines):
  - `gameplay/parked/*` (3 files)
  - `rom_research/{rom_analyzer,visual_dump,audio_extract_main}.cpp`
  - `asset_import/include/.../audio_extract.hpp`
  - `qt_runtime/src/srx_refactor/{records,weapons}.hpp`, both generated and unreferenced

## 4. ROM mirroring in shipping code

- **Raw RAM structure.**
  - The Genesis-bus layer lives in `asset_import/`. It is not in the shipping exe, but tests and the extractor use it.
  - It has a 64 KB RAM array, and `asset_import/include/shadowrun/session/session.hpp:13-25` holds `kBootstrapMagic = 0xFFF9E8`, `kRandomState = 0xFFF9F8`, `kModeBlock = 0xFFFBFE` and so on.
  - It has 666 functions named `*_0xADDR` and 385 `GenesisBus&` parameters.
  - Example: `asset_import/src/session/session.cpp:146` is `run_entity_frame_0x60FA`, `:446` is `run_post_object_update_0x5D29C`, and `:1368` is `run_entity_reaction_0xB7B8`.
  - Example: `asset_import/src/entities/object_update.cpp:12-35` does `bus.read16(record_address + 0x0E) - 1`.
  - The clean equivalent is a `TimedEntity{ timer, state }` Lua table with `timer = timer - 1`.
- **Shipping code mostly cites addresses rather than using them.**
  - It has 2,609 five- or six-digit hex numbers, of which 2,484 are in comments. Only 125 are live code.
  - It has 1,601 "ROM 0x… / [C]" citation comments and 8 mentions of a raw `0xFFxxxx` RAM address.
  - What mirrors the Genesis is the structure: scratch state fields named after RAM bytes, and one code module per 68k routine.
- **Representative shipping examples:**
  - `qt_runtime/src/field/field_scene_runtime.hpp:122-124`: `FieldEffectMarkerContext { bool force_index_five_marker_zero; // FFE184`. Also `:2781` `scene_music_latch_ // FFE172`, and `:3418-3419` `field_controller_nibble_` / `field_controller_port_byte_`, which emulate the pad port. The clean equivalent is `input.pressed("A")` and `audio.current_scene_track`.
  - `src/menus/first_aid_conversion.cpp:42-44`: "0x37EC passes a non-positive resulting mental byte to 0x3674… Keep that source call relationship explicit instead of folding the two meter routines into a generic clamp." This is a routine-shaped function that copies the 68k call tree. The clean equivalent is `meter = clamp(meter + delta, 0, 10)` with the formula as one tested Lua function.
  - `qt_runtime/src/field/field_scene_runtime.cpp:138-146`: `kHollywoodLone12ProfileId`, `…TemplateOffset = 0x1D640A`, `…EntityKind`, `…ActionCode`, `…Ammunition`, and so on. That is per-NPC constants in C++ (30 `kHollywood/Stoker/Tarislar/Lone…` constants in this file). The clean equivalent is one row in `npcs.tsv` keyed by name.
  - `qt_runtime/src/field/field_scene_runtime_services.cpp:942-996`: `if (run_id == "bodyguard_escort") … else if (run_id == "package_delivery") …`. The same per-run branches also appear in `game_script_runtime.cpp:389`. The clean equivalent is a `runs.tsv` row.
  - `gameplay/scripts/startup.lua:5-30`: the Lua copies VBlank cadence and CRAM rotation ("0x5B08E rotates airport CRAM entries 17..19 every eight source VBlanks"). The clean equivalent is a tween table with a duration in seconds.
  - 330 distinct `*_for_dump` accessors and 31 `seed_*`/`install_test_*` helpers inside the shipping `FieldSceneRuntime`. The clean equivalent is one `debug.snapshot()` returning a table.
- **Routine-shaped modules.** There are 121 `src/**/*_conversion.cpp` files, 26.8k cpp lines, plus 142 matching `*_conversion_test.cpp` files, 37k lines. Of these modules' compiled code, 51% is dead in the exe, and about 60 modules keep under 1.5 KB live.

## 5. Duplication

- **C++ and Lua doing the same job.** Pairs by lines (C++ vs Lua):

  | Job | C++ | Lua |
  |---|---:|---:|
  | magic menu | 688 | 209 |
  | pocket secretary | 435 | 234 |
  | attributes and skills | 469 | 53 |
  | clips | 197 | 58 |
  | hotel | 159 | 212 |
  | cyberware | 41 | 33 |
  | entity and movement | ~5.3k (`src/entities`, 25 files, only 33% live) | ~6.5k (`scripts/actor/*`) |

  `actor_ai.lua` was already split into modules (`grok_bot/refactor/MIGRATION.md`), but the C++ versions were never retired.
- **Per-case code.**
  - Per-scene or per-NPC logic in C++ (Tarislar tomb ending, hotel, elevator, taxi, Stoker, the `run_id ==` branches).
  - The 9 `run_*.lua` modules share 55–72% of their normalized lines. The 13 `tarislar_*`, `council_*` and `salish_*` scene Lua files total 2.1k lines.
  - 88 hand-written typed methods in `game_script_runtime.cpp`, each marshalling its own struct.
- **QA.**
  - 12,343 lines (14.5%) of `ghidra_conversion_qt_qa_main.cpp` repeat, after normalization, four or more times. Examples: `set_controller_port_byte(N)` 280 times, `argv[++index]` 225 times, `tap_qa_controller_button` 181 times.
  - `main()` is 33.6k lines of `if (arg == "--flag")` blocks.
  - 334 CTest entries run through that one 89 MB binary.
- **Binary duplicates.** 6,450 files and 54.6 MB are exact duplicates of another tracked file, mostly `field/maps/mode-NN.bmp`. The ROM at the repo root is byte-identical to `decompilation/input/shadowrun_genesis_us.bin`.

## 6. Dead code

- **583 shipping first-party functions** (non-template) are unreferenced after linking. They are 116 KB of the exe's roughly 1.4 MB of logic. The list is in `dead_functions_linker.json`.
  - By file: `game_script_runtime.cpp` 76, `field_scene_runtime_services.cpp` 39, `entity_animation_dispatch_conversion.cpp` 10, `title_intro_transfer_conversion.cpp` 14, `menu_service_sequence_conversion.cpp` 22, and a long tail.
  - Whole objects with zero live code: `word_transfer_conversion.cpp` and `action_detail_conversion.cpp`.
  - The linker removed these, so deleting them cannot change the exe.
- **Orphan files** in no CMake target: about 2.0k lines (§3).
- **Lua modules with no static reference.** Candidates only, since modules can be loaded dynamically by name:
  - `effect_spawn.lua` (169 lines)
  - `run_matrix_objective.lua` (125 lines)
  - `run_ghoul_bounty.lua` (95 lines)
  - `run_package_delivery.lua` (86 lines)
  - `run_bodyguard_escort.lua` (58 lines)
  - 3 generator scripts under `scripts/tools/`
  - `data/field_actor_contacts.lua` (3 lines)
  - `data/field_contact_dialogue_text.lua` (13 lines)
  
  Confirm each with a runtime `require` trace before deleting.
- **Parked and abandoned:** `gameplay/parked/*`, plus the frozen `tests_lua/reference/actor_ai_bfa3908.lua` (2.9k lines).

## 7. Target

| | Now | After |
|---|---:|---:|
| Shipping C++ (first-party) | 134k | **≤ 26k** (v2 budget 19k) |
| Shipping Lua logic | 34k | **≤ 25k** |
| Shipping Lua data tables | 18.8k | ≤ 5k (the rest becomes tsv/json) |
| **Shipping first-party code** | **168k lines / 7.1 MB** | **≤ 50k lines / ≈ 2 MB** (stretch 40k) |
| Tests and QA | 241k | ≤ 45k |
| Research, export, docs, extractor in the main tree | ~212k | 0 (moved) |

Stretch 40k is about the size of Ghidra's C for the whole ROM (36.7k lines). Where the bytes go:

| Area | Now (lines) | After |
|---|---:|---:|
| Field runtime ("god class") | 47.7k | 9k, split across the world, actors, combat and story systems |
| Conversion layer | 45.5k | 3k (collision helpers and RNG only) |
| Lua bindings | 25.9k | 5k |
| App, UI, dialogue, audio, render, persistence | 15.2k | 9k |

## 8. Phases

Each phase is one or more small PRs onto `port-fixes`.

**Estimate caveats:**
- Line figures are ±25%.
- Phases 2, 4 and 5 overlap; I did not double-count.
- "Verified by" always includes the gate `ctest -R "walkthrough|beat|save|fixture|matrix"` (123 tests), plus the full `ctest` where it runs here.
- A behavior never loses its test. When code moves, its test is rewritten as a smaller one first, then the old one goes.

| # | Phase | Lines removed | Risk | Verified by |
|---|---|---:|---|---|
| 0 | **Guardrail.** Add `tools/size_budget.py`, run by CTest, that counts shipping lines per area and fails if any area grows. Ratchet the limit down after each phase. Also enforce the rule that every file in `assets_required` exists in git. | +150 | none | New test fails on a deliberate +1 line |
| 1 | **Relocate research.** `git mv` to top-level `research/`: `decompilation/export` (72k), `tools/rom_research` and tools (39k), `docs` (60k), `asset_import` (36k); `graphics_extract.cpp` is already inside the tools figure, visual-audit trees. Default CMake no longer builds them; the extractor builds with `-DSRX_RESEARCH=ON`. Keep `rom_coverage` and anything CTest needs in place until Phase 9. | 0 shipping; ~210k leave the main tree | low | A clean checkout configures and builds. The gate passes. The exe's symbol list is unchanged. |
| 2 | **Delete dead code.** The 583 linker-dead functions, the orphan files and `parked/`. Delete tests of dead code with it. | ~8k shipping, ~2k orphans, ~4k tests | low | `nm` symbol diff of the exe before and after shows only the dead symbols gone. Gate passes. |
| 3 | **Split and collapse QA.** 3a: split the 85k main file by area (mechanical). 3b: extract the repeated boilerplate into helpers (controller taps, option parsing, route setup). 3c: replace `main()` flag dispatch with a scenario table. 3d: retire each flag once an equivalent Lua beat or walkthrough test exists. | 3a 0; 3b ~12k; 3c ~15k; 3d ~40k (total ~70k) | medium: assertions can be lost | Before retiring a flag, run old and new against a deliberately broken build. Both must fail. CTest names and counts are preserved or explained in the PR. |
| 4 | **Retire the conversion layer, module by module.** Live function: move into the owning system's small C++ skeleton function, or into Lua if it is gameplay. Dead function: delete with its test. Start with `entities/`, `menus/` and `title_intro/` (one-liner modules first). | ~33k shipping, ~25k tests | medium | Differential test: old and new C++ or Lua implementation on the same seeds and states, outputs compared. Walkthrough gate. |
| 5 | **Decompose `FieldSceneRuntime`.** 5a: replace the 330 `*_for_dump` accessors and 31 seed helpers with one `debug.snapshot()`. 5b: move per-scene and per-NPC code into pack entries and scripts (Tarislar tomb, hotel, elevator, taxi, Stoker, `run_id` branches, Hollywood constants). 5c: split the rest into the actors, combat and world systems. **5d (v2):** move all mutable state (about 250 members, `RunnerRecordFields`, `ScriptMatrixFieldState`) into the Lua `world` table. Save becomes `{version, packs, world}` JSON with ordered `Migration`s, replacing the exact-version reject at `game_save_store.cpp:157`. | 5a ~4k; 5b ~12k; 5c ~17k; 5d ~3k (total ~36k) | high: central file, save compatibility | Save and load round-trip tests. A fixture save from today loads through a migration. Walkthrough and beat tests. Screenshot comparison for the field scenes already covered by tests. |
| 6 | **Engine boundary (v2).** Replace the 88 typed methods with the v2 §4 surface: `tick(input) -> draw_list, audio_cmds` plus about 30 `host.*` queries. 6b: add the Lua core (`registry`, `pack_loader`, `events` with `On`, coroutine `script`, `world.rng`). This retires `world_content_tsv_loader.cpp` (2.8k C++) for a small Lua bulk-TSV reader. | ~25k C++ removed, ~1.5k Lua added | medium | `gameplay_script_menu_route` and `matrix_lua_rules` tests. Draw-list equality against today's frames for covered scenes. Replay of recorded input logs stays identical. Gate. |
| 7 | **Content into packs (v2).** Convert `scripts/data/*` (items, weapons, shops, matrix systems, Johnson offers) to `packs/base/*` entries keyed by name, and move ROM numbers to `rom_facts/*` with sources. `field_contact_dialogue_rows.lua` (10.9k generated) becomes `Npc` entries plus `bulk/spawns.tsv`. Scene TSVs become `Scene` entries; trigger rectangles stay bulk. Add `define`/`extend`/`override` and a sample mod pack used only by tests. | ~10k Lua code lines become content entries | low | Registry tests assert the same records. Mod-override test. Gate. |
| 8 | **Scripts, behaviors and rules (v2).** Convert the 17 dialogue JSON graphs and `conditions.json` to coroutine scripts, with a one-off converter and evidence kept as comments. Per-scene Lua (13 files) and the 9 `run_*` modules become `Scene` and `Run` entries with scripts. `actor/*` becomes the `actors` system plus `Behavior` entries. `combat.lua` and `magic.lua` become `rules/*`. Menus become `Screen` entries plus a widget kit. `startup.lua` and the Tarislar ending become `Cutscene` scripts. | ~12k | medium | Scripted-input replay test per converted conversation or run. Existing Lua suites. Walkthrough gate. |
| 9 | **Test consolidation.** The 70k Lua test lines become table-driven tests of at most 150 lines per behavior. Retire `tests_lua/reference/actor_ai_bfa3908.lua` once the equivalence suite has passed on recorded states. | ~45k | medium | Mutation check per retired file, same as 3d. |
| 10 | **Build file.** `qt_runtime/CMakeLists.txt` 4,416 lines becomes about 300, using one `srx_add_test()` function and per-directory globs. Drop the workbench configuration's 280 per-contract targets with their tests. | ~4k | low | `ctest -N` name list diff. Both configurations configure. |
| 11 | **Asset policy (owner decision).** See §10 item 7. | 558 MB | policy | Fresh checkout plus extract-from-ROM produces identical assets (hash list). |

After phase 6, shipping C++ should be about 42k lines. After phase 8, about 19k C++ plus about 27k Lua of engine and systems. Content packs (about 20–30k lines of declarative entries) are counted separately from code. Code total is about 46k.

## 9. Order and dependencies

0 → 1 → 2 → (3 in parallel with 4 and 5a–5c) → 6 (6b first) → 5d → 7 → 8 → 9 → 10. Phase 5c depends on 4 and 6. Phase 5d needs 6b's `world` table. Phase 3d and phase 9 are the only phases that touch test coverage; they carry the mutation-check rule.

Luna goals should be sized to one numbered step (for 4 and 5, one module or one scene). Every goal states the line budget and the system it moves code into. Nothing new lands outside the budgets in `ARCHITECTURE_v2.md` §2 and §5.

## 10. Deletions that need the owner's explicit yes

1. Removing `decompilation/export/` (911 decompiled .cpp, disassembly), `tools/rom_research`, `decompilation/docs/ghidra` and the three `*-visual-audit` directories from the main tree. Phase 1 only moves them. Deleting means removing them from the repo after the move, or splitting them into a separate repo.
2. Orphan files: `gameplay/parked/*`, `rom_analyzer.cpp`, `visual_dump.cpp`, `audio_extract_main.cpp`, `audio_extract.hpp`, `srx_refactor/records.hpp` and `weapons.hpp`. The list is in `cpp_not_in_any_target.txt`.
3. The 583 dead functions and the objects with no live code (`word_transfer_conversion.cpp`, `action_detail_conversion.cpp` and similar), with their tests.
4. The 121 `*_conversion.cpp` modules and 142 conversion tests, as each is replaced.
5. QA `--flag` modes, and the QA main file itself, once equivalent tests exist.
6. `tests_lua/reference/actor_ai_bfa3908.lua` (2.9k lines, frozen old implementation).
7. Assets and ROM in git: the root copy `Shadow Run (U) [!].bin` (identical to `decompilation/input/shadowrun_genesis_us.bin`), the 54.6 MB of exact-duplicate maps, and the policy question of committing 558 MB of art and audio extracted from a copyrighted ROM when `SRX_AUTO_EXTRACT_ASSETS` already regenerates them from the user's own ROM. This is a repo-hygiene and licensing decision, not a code one.
8. Any `git rm` of generated files whose generator is not yet in `research/`, such as `field_contact_dialogue_rows.lua`.
