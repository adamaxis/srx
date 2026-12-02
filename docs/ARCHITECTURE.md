# SRX target architecture (v2: the hybrid)

Approved by the owner on 2026-12-02. It replaces the v1 design; five candidate shapes were compared and scored before this one was chosen. The migration toward it is phased (`docs/SHRINK_PLAN.md`, phases referenced in §6). `tools/size_budget.py` (CTest `shadowrun_size_budget`) enforces the line budgets on the way there.

The goal is a game engine that plays Shadowrun and is easy to change. The ROM is a spec for behavior only. Four rules:

1. **One world table** holds all mutable state.
2. **Content is named entries in Lua packs.**
3. **Stories are coroutine scripts.**
4. **Mechanics are named rules and behaviors.**

C++ is the clock, input, map and collision queries, drawing, sound and file I/O.

## 1. Layers and data layout

```
engine/            C++ skeleton (§4). Knows nothing about Shadowrun.
game/core/         Lua runtime: registry.lua, pack_loader.lua, world.lua, events.lua,
                   script.lua (coroutines), save.lua (+migrations), rng.lua, debug.lua
game/systems/<s>/  one folder per system: update(world, input) + public API
game/rules/        named pure-ish functions over world facts (formulas, eligibility)
packs/base/        the game's content, as declarative Lua tables:
   items/  npcs/  ai/  scenes/  shops/  runs/  dialogue/  matrix/  screens/  cutscenes/
   tuning.lua   text/<lang>.lua   rom_facts/<topic>.lua
packs/<mod>/       same layout. Adds, extends or overrides entries by id.
packs/base/bulk/   generated TSV/JSON grids only (trigger rects, waypoints, tile tags)
```

**Entry constructors.** Each `Thing "id" { ... }` call registers into a named registry:
- `Item`, `Effect`, `Npc`, `Template`, `Behavior`
- `Scene`, `Trigger`, `Shop`, `Run`, `Dialogue`, `Contact`
- `System` (Matrix), `Node`, `IC`, `ICBehavior`, `Program`
- `Screen`, `Cutscene`, `Rule`, `Verb`, `On`, `Migration`

**Merging across packs.**
- `define` is the default, and defining an id twice is an error.
- `extend(id, partial)` deep-merges into an existing entry.
- `override(id, entry_or_fn)` replaces it. For rules, the override receives the original: `fn(base, ...)`.

**Keys are names.**
- Raw ROM numbers appear only in `rom_facts/*.lua` tables, as `source = "ROM 0xD4540"`.
- Enum values are named. A raw value goes in a comment only where saves persist it.

## 2. Systems

Each system has one owner folder. Budgets are lines of Lua unless marked C++.

| System | State in `world` | Content it reads | Public API | C++ underneath | Budget |
|---|---|---|---|---|---:|
| **core** | `world.tick`, `world.rng`, `world.mode` (`field`, `matrix`, `menu`, `cutscene`) | packs | `tick(input) -> draw_list, audio` | fixed 60 Hz stepper, Lua VM | Lua 1.5k, C++ 3k |
| **state/save** | the whole `world` | `Migration` | `save(slot)`, `load(slot)` | file read/write of JSON | 0.6k |
| **world** (scenes, travel, triggers) | `world.scene`, `world.location`, `world.triggers_fired` | `Scene`, `Trigger`, `bulk/*` | `enter(scene, entry)`, `travel(link)`, `check_triggers()` | map load, tile query, camera | 2.5k, C++ 2.5k |
| **actors** | `world.actors[id] = {pos, sprite, ai?, combat?, inventory?, talk?}` | `Npc`, `Template`, `Behavior` | `spawn`, `despawn`, `update_all`; the `AI.*` helper kit | `collision.probe`, `line_of_sight` | 4.5k |
| **combat** | `actor.combat`, `world.projectiles` | `rules/combat.lua`, weapon `Item`s | `attack`, `cast`, `apply_damage` | none | 2k |
| **story** (flags, runs, scripts) | `world.flags`, `world.runs`, `world.script` (active script id and step label) | `Run`, `Contact`, `On` | `flag`, `set_flag`, `start_run`, `run_script(name)`, `emit` | none | 2k |
| **dialogue** | `world.dialogue` (speaker, page) | `Dialogue`, text | the script verbs `say`, `choice`, `ask_topics` | text box draw | 1k |
| **items** (inventory, equipment, shops) | `actor.inventory`, `world.money` | `Item`, `Effect`, `Shop` | `give`, `take`, `equip`, `use`, `buy`, `sell` | none | 2k |
| **character** (skills, karma, magic, healing, lodging) | `actor.stats`, `world.karma` | `rules/character.lua`, lodging entries | `raise`, `heal`, `rest`, `learn_spell` | none | 1.5k |
| **matrix** | `world.matrix` (system, node, deck, IC state) | `System`, `Node`, `IC`, `ICBehavior`, `Program` | `jack_in`, `move`, `run_program`, `leave` | 3D node and flight view draw | 3k |
| **ui** | `world.ui_stack` | `Screen`, widget kit | `push`, `pop`, `modal` | text, box and sprite draw; font | 2.5k |
| **cutscene** | `world.cutscene` | `Cutscene` (coroutine scripts) | `play(id)` | layers, palette fade | 0.8k |
| **audio** (C++) | `world.music` (name) | `music`/`sfx` name tables | Lua returns audio commands | mixer, FLAC | C++ 2k |
| **render** (C++) | none | none | consumes the draw list | Qt surface, compositor, atlases | C++ 4k |
| **debug/test** | none | none | `snapshot()`, `event_log`, `replay(input_log, seed)`, `reload()` | headless runner, frame dump | Lua 0.8k, C++ 1.5k |

**Totals:** Lua engine and systems about 27k. Content packs are about 20–30k lines, counted as content, not code. C++ about 19k. Code total about 46k. Stretch 40k.

**Actors use plain tables with optional parts.** An actor or IC is a table with optional sub-tables: `ai`, `combat`, `inventory`, `talk`. Systems iterate `world.actors` and skip actors that lack the part they need. There is no entity-component framework.

## 3. Frame and event flow

C++ steps a fixed 60 Hz integer tick (today's `consume_host_frames` deadline stepper). Once per tick it calls the single entry point:

```lua
function tick(input)                 -- input = {pressed={...}, held={...}} snapshot
  world.tick = world.tick + 1
  events.begin()
  if     ui.modal(world)        then ui.update(world, input)
  elseif world.mode=="cutscene" then cutscene.update(world, input)
  elseif world.mode=="matrix"   then matrix.update(world, input)
  else
    actors.update_all(world)          -- Behavior.think -> intents -> move (host.collision)
    combat.update(world)              -- projectiles, hits via rules.combat.*
    world_sys.check_triggers(world)   -- enter/interact -> story.run_script(name)
  end
  script.resume_all(world, input)     -- coroutine scripts waiting on say/choice/wait
  events.dispatch(world)              -- On(...) handlers, by priority; logged
  return render.build(world), audio.drain(world)   -- plain tables
end
```

- **Events.** `emit("actor_died", {id=…, killer=…})` queues an event. Handlers are Lua functions registered with `On(name, fn, {priority, pack})`. They run after the systems, in a fixed order, and every dispatch goes into `debug.event_log`. Systems never call another system to react.
- **Scripts.** A script is a coroutine started by a trigger, a contact, a run or an event. Verbs that wait (`say`, `choice`, `wait(ticks)`, `walk_to`) yield. `script.resume_all` resumes them. A modal script sets `world.mode`/`ui`, so the world freezes as in the ROM.
- **Save points.** Saving is allowed only when no script is suspended. That is the ROM's own rule: it saves from the pocket secretary, not mid-dialogue. Coroutines never need serializing; `world.script` holds only resumable labels for the few long-running runs.
- **Determinism.** RNG is `world.rng`. Input is the per-tick snapshot. That makes replay exactly `(seed, input_log)`, and the existing input-log replay can drive it unchanged.

## 4. C++ surface

C++ exposes about 30 functions.

**Lua to C++ (queries):**
- `host.map.load(scene_map)`, `host.map.tile(x,y)`, `host.collision.probe(x,y,w,h,mask)`, `host.collision.line_of_sight(a,b)`
- `host.fs.read(path)` and `host.fs.write_save(slot, text)` (save directory only)
- `host.log`
- `host.time_ms` (debug only)

**C++ to Lua:**
- `tick(input) -> draw_list, audio_cmds`
- `load(slot)`
- `reload()` (debug)

**What the C++ consumes:**
- **Draw list entries:** `{sprite=…, x, y, layer, palette, flip}`, `{tiles=map_layer, scroll}`, `{text=…, font, x, y}`, `{rect=…}`, `{fade=0..1}`, `{view3d=matrix_view_state}`.
- **Audio commands:** `{music=name}`, `{sfx=name}`, `{fade_ms=n}`.

Anything else requires the owner's say-so in the PR.

## 5. Rules for new code

1. **Placement.** A fact goes in a pack entry. A mechanic is a `Rule` or `Behavior`. A sequence (dialogue, run, cutscene, scene event) is a script. Shared plumbing goes in a system. C++ is only §4.
2. **Budgets.** §2 budgets are hard. A code file is at most 400 lines and a function at most 60. The CTest size check fails on growth.
3. **Banned:**
   - addresses or offsets as identifiers or fields
   - `_0xADDR` names
   - scratch, latch or one-byte ROM state
   - routine-shaped functions
   - per-scene, NPC, item or run code outside that entity's own pack entry
   - `if id == "..."` anywhere in systems
   - copy-paste: the second copy becomes a parameterized entry or helper
   - C++/Lua duplicates of the same logic
   - test-only accessors: use `debug.snapshot()`
   - module-local mutable state: all state lives in `world`, or hot reload and saves break
4. **ROM facts.** Each lives in a `rom_facts/<topic>.lua` row with `source` and confidence. Content entries reference facts by name, or copy the value with a one-time citation. Code never cites addresses.
5. **Mods.** Base content uses the same constructors as mods. No system may reach a pack's internals. Mods are sandboxed: no `io`, no `os`, and `require` only inside their own pack.
6. **Time.** Integer ticks at 60 Hz. Data may write `seconds = 0.2`; the loader converts it.
7. **Save.** Every change to `world`'s shape bumps `world.version` and adds a `Migration(n, fn)` with a test that loads a saved fixture.
8. **Tests.** One behavior per test, in Lua, at most about 150 lines. Shape: build a tiny `world`, call the API or rule, assert on `world`, events or the draw list. Use table-driven tests for rules. Every script and run gets a scripted-input test (`replay{inputs}`). A handful of walkthroughs serve as integration tests. Golden screenshots are for C++ render only. No QA mains.
9. **Dead code.** Delete it in the same PR. The link-map and Lua-require checks run in CI.

## 6. Mapping: today to v2

| Today | v2 owner | SHRINK_PLAN phase |
|---|---|---|
| `FieldSceneRuntime` members (~250) and `RunnerRecordFields` | `world.*` tables, `save.lua` | 5d (new) |
| `field_scene_runtime*.cpp` logic | `actors`, `combat`, `world` systems; scene and NPC specifics become pack entries and scripts | 5b, 5c |
| `*_conversion.cpp` (121) | live logic becomes `rules/*` and `AI.*` helpers; collision helpers become `host.collision` | 4 |
| `game_script_runtime.cpp` (88 typed methods) | `tick` plus `host.*` (§4) | 6 |
| `world_content_tsv_loader.cpp` (2.8k C++) | `pack_loader.lua`, plus a small bulk TSV reader in Lua | 6, 7 |
| `scripts/data/*.lua` (items, weapons, shop_catalog, matrix_systems, johnson_run_offers) | `packs/base/{items,shops,matrix,runs}` entries | 7 |
| `data/field_contact_dialogue_rows.lua` (10.9k generated) | `packs/base/npcs/*` entries plus `bulk/spawns.tsv`; generator in `research/` | 7 |
| `dialogue/conversations/*.json` (17 graphs) and `conditions.json` | `packs/base/dialogue/*.lua` coroutine scripts, with a one-off converter and `evidence` kept as comments | 8 |
| `world/areas/scene-NN*.tsv` | `Scene` entries; trigger rectangles stay in `bulk/`; `script_module`/`script_function` becomes `run="script"` | 7, 8 |
| per-scene Lua (`tarislar_*`, `council_*`, `salish_*`, …), `run_*.lua` (9) | `Scene` and `Run` entries with scripts | 8 |
| `actor/*.lua` | `actors` system plus `Behavior` entries | 8 |
| `combat.lua`, `magic.lua` | `rules/combat.lua`, `rules/magic.lua` plus the `combat` system | 8 |
| `menu/{rules,screens}` | `Screen` entries plus the widget kit | 8 |
| `startup.lua`, `tarislar_tomb_*` | `Cutscene` scripts | 8 |
| `persistence/game_save_*` | `save.lua` plus `host.fs` | 5d |
| tests (QA main, `tests_lua`, conversion tests) | small Lua tests and replay tests | 3, 4, 9 |

## 7. Reviewer checklist, per diff

1. Is new content a pack entry? Is it overridable by id without editing base?
2. Is a new mechanic a named `Rule` or `Behavior` with a table test? No `if id ==` in systems?
3. Is new state in `world`, with a `Migration` if its shape changed? No module-local state?
4. Is any sequence a script using verbs, not a hand-built state machine?
5. No addresses, offsets, scratch fields or routine-shaped code? Are ROM facts in `rom_facts` with a source?
6. Is C++ untouched, or limited to §4 with owner approval?
7. Do systems talk only through API, `world` and events? Are handlers registered with `On`?
8. Within budget (§2, §5.2)? Was something deleted if it grew?
9. One small failing-first test (or replay test) per behavior? No new QA flags?
10. Does the gate pass, along with the size check, the save-fixture load and hot reload of the touched pack in a debug build?
