# STATUS: Company Man random-event response

Date: 2026-11-20
Branch: `port-fixes`

## Fixed

The `company_man_toothpick` random event now has a Lua response handler. ROM
entry `0x210B4` selects prompt `0x1214F4` and portrait/resource profile
`0x121E2C`. Attack, Insult, and Walk away resolve through typed gameplay
services, including the source Quickness/Charisma checks, alarm/Karma effects,
and the selected resource clue. The shared Insult success node `0x11CD92` is
treated as a terminal page because its first option is the `0xFFFFFFFF`
sentinel consumed by the no-options path at `0x1F592`.

## Changed files

- `decompilation/gameplay/scripts/field_random_events.lua`
- `decompilation/gameplay/scripts/dialogue_framework.lua`
- `decompilation/gameplay/dialogue/speakers.json`
- `decompilation/gameplay/tests_lua/field_random_events_tests.lua`
- `decompilation/ghidra_conversion/qt_runtime/src/field/field_scene_runtime_internal.hpp`
- `decompilation/ghidra_conversion/qt_runtime/src/field/field_scene_runtime.cpp`
- `decompilation/ghidra_conversion/qt_runtime/tests/qa/ghidra_conversion_qt_qa_main.cpp`
- `decompilation/ghidra_conversion/qt_runtime/tests/qa/ghidra_conversion_qt_qa_support.inc`
- `decompilation/ghidra_conversion/qt_runtime/CMakeLists.txt`
- `decompilation/docs/ghidra/field-random-event-selector.md`
- `decompilation/docs/ghidra/HILLS.md`
- `decompilation/docs/ghidra/decompiled-function-status.tsv`

## Validation

The old-tip Lua regression failed because the handler was missing. After the
fix, Debug and Release pass both `shadowrun_gameplay_field_random_events_qa`
and `shadowrun_ghidra_conversion_qt_field_company_man_toothpick_qa` headlessly.
The Qt QA follows the Scene-26 weighted selector into the prompt, sends B for
Insult, checks dialogue and rendered pixels, saves `opening.bmp` and
`actual.bmp`, and checks scene/camera/music restoration. Debug and Release
images match byte-for-byte. `git diff --check` passes. The full CTest suite was
not run.

Captures are internal Qt output, not independent Genesis evidence. The
Company Man transition cadence reuses the 83-frame random-event presentation
contract and remains a hypothesis [H]. Other random-event dialogue handlers
remain open. No push was made.

DONE


---

# STATUS: Cave exits and destination camera

Date: 2026-11-20
Branch: `port-fixes`

## Fixed

The cave mode-exit route continues through the typed transition when the ROM
gate is set, event is 8..11, no Lua script route claims it, and Lua resolves a
complete destination. `0x2CE0` publishes scene, room, and spawn while keeping
the current field mode.

QA now follows the source 64-by-64 collision map with ordinary direction input
from the production Scene-9 -> Scene-6 entry. It reaches Scene 45 / room 7,
Scene 7 / room 1, and Scene 45 / room 11 through room-0 south, room-7 south,
and room-1 east. The latter exact destination is `(0x5E00, 0x2280)`.

The route also exposed a camera regression: after destination scene prep
consumed the mode-transition spawn, the wrapper rewrote its old camera snapshot
over the newly centered camera. It now keeps the destination camera when the
spawn is consumed. Scene-45 playfields render in the internal capture.

Source evidence: `0x0A12`, `0x2CE0`, exit rows `0x14C0FE`, `0x1D4E5E`, and
`0x1B45A6`; Scene-45 profile pointer `0x3232[0x2D] -> 0x1D4BD0`, bounds words
+4/+5 `0x5300,0x2E00`; spawn recenter `0x030CC..0x030FE`.

## Changed files

- `decompilation/ghidra_conversion/qt_runtime/src/field/field_scene_runtime.cpp`
- `decompilation/ghidra_conversion/qt_runtime/src/field/field_scene_runtime_transitions.cpp`
- `decompilation/ghidra_conversion/qt_runtime/tests/qa/map_coverage_qa.hpp`
- `decompilation/ghidra_conversion/qt_runtime/CMakeLists.txt`
- `decompilation/docs/ghidra/HILLS.md`
- `decompilation/docs/ghidra/decompiled-function-status.tsv`
- `tools/map_coverage.py`
- `out/DIAG.md`
- `out/STATUS.md`

## Validation

Debug and Release pass the dedicated room-7 south, room-0 south, and room-1
east CTests (3/3 in each configuration). Each requires PASS, writes
`actual.bmp`, and rejects a fully black Scene-45 playfield using a 1,000
lit-pixel minimum. The three focused Debug/Release dumps match byte-for-byte.
The broader cave seed CTest also passes as a non-require-pass audit with 11
PASS and 2 MISSING rows in both configurations: the chained room-1 east case
stalls on the preceding room-0 south route at collision cell `(46,34)`, and
the room-2 south case stalls after room-5 south at `(26,21)`. Those chained
routes remain open. Captures are internal Qt output, not independent Genesis
visual evidence. No push was made.

DONE

## STATUS: Lone Star patrol Run choice

Date: 2026-11-21
Branch: `port-fixes`

## Fixed

Run now follows the shared ROM chase handler at `0x23782`: heat increases by
one before the roll and caps at eight; active runners' Quickness values are
averaged; target 4 increases by one for the lead runner's Lined Duster and by
two for Light Combat Armor. The 0-1, 2-3, and 4+ success bands return the exact
caught, partially caught, and escape text and select the ROM detective / Lone
12 actor lists as appropriate.

The field story-sequence publisher previously rejected screen-edge placement.
Run clears D0 at `0x237F8`, so `0x1E216` selects the existing `0x1E302`
screen-edge candidate path. The publisher now accepts that typed policy and
publishes the detective after the result dialogue returns.

Physical Run QA now covers the 2-3 success branch (Lone 12 plus detective)
and the 4+ escape branch (no actors) as well as the previously tested caught
branch. Escape uses a source seed with four successes and ten random face
calls. The valid Lua service chain exceeded the dialogue host's former
eight-resume cap, so its finite guard is now 64.

## Changed files

- `decompilation/gameplay/scripts/enums.lua`
- `decompilation/gameplay/scripts/field_encounters.lua`
- `decompilation/gameplay/scripts/field_random_events.lua`
- `decompilation/gameplay/tests_lua/field_random_events_tests.lua`
- `decompilation/ghidra_conversion/qt_runtime/src/field/field_scene_runtime.cpp`
- `decompilation/ghidra_conversion/qt_runtime/src/dialogue/field_dialogue_runtime.cpp`
- `decompilation/ghidra_conversion/qt_runtime/CMakeLists.txt`
- `decompilation/ghidra_conversion/qt_runtime/tests/qa/ghidra_conversion_qt_qa_main.cpp`
- `decompilation/docs/ghidra/HILLS.md`
- `decompilation/docs/ghidra/field-random-event-selector.md`
- `decompilation/docs/ghidra/decompiled-function-status.tsv`
- `decompilation/assets/field/world-activity-terminal-outcomes.tsv`
- `out/DIAG.md`

## Validation

Headless Debug and Release each pass `shadowrun_gameplay_script_runtime_qa`,
`shadowrun_gameplay_field_random_events_qa`, and the caught, partial, and
escape Run physical QA tests (5/5). They drive controller input, check the
result text and heat 7 to 8, return to the field, and verify the source actor
delta for each branch. The escape path uses ten random face calls, proving the
dialogue service chain can exceed eight resumes. The Run result/field BMPs
match byte-for-byte across configurations. These are internal Qt captures,
not an independent Genesis comparison. The current terminal outcome reference
is `decompilation/assets/field/world-activity-terminal-outcomes.tsv`; its three
Run rows now record the physical Debug/Release coverage. Nested caller physical
QA, arrest settlement, combat completion, and independent Genesis comparison
remain open.

DONE

## STATUS: "Slot off, frag-face" random-event report

Date: 2026-11-21
Branch: `port-fixes`

## Diagnosed

The Scene-3 sum-8 selector points to the Phantasmal Watcher response at ROM
`0x20F2A` (`0x1D7107 -> 0x1D7200`). Prompt record `0x120F00` links B to
`0x120F18`; text at `0x11D893` rebukes the player and says the watcher
vanishes. That response record performs no additional roll, state write, or
actor-list dispatch. The same label appears in the Company Man Insult route at
`0x210B4`.

Headless physical QA now drives the watcher prompt through Scene-3 sum 8,
selects B, checks the terminal text and return snapshot (scene, camera, active
music, actor count), and writes prompt/result/field BMPs. No error dialog
appeared in the watcher, Company Man Insult, or tested Scene-2 gang-contract
routes. The handoff does not identify which event produced the reported
dialog; the issue remains unreproduced and no gameplay change is supported.

## Changed files

- `decompilation/ghidra_conversion/qt_runtime/tests/qa/ghidra_conversion_qt_qa_main.cpp`
- `decompilation/ghidra_conversion/qt_runtime/CMakeLists.txt`
- `decompilation/docs/ghidra/field-random-event-selector.md`
- `decompilation/docs/ghidra/decompiled-function-status.tsv`
- `decompilation/assets/field/world-activity-terminal-outcomes.tsv`
- `out/DIAG.md`
- `out/STATUS.md`

## Validation

Headless Debug and Release CTests cover the watcher refusal, Company Man
Insult, Scene-2 gang-contract entry, and gang-contract target entry (4/4 per
configuration). Watcher prompt/result/field captures match byte-for-byte
between builds. The images are internal Qt output, not independent Genesis
visual evidence. `git diff --check` passes; the full CTest suite was not run.
The exact reported event and its original repro remain unknown. No push was
made.

DONE

## STATUS: abandoned-building encounters

Date: 2026-11-21
Branch: `port-fixes`

## Diagnosed

The report does not identify the building. ROM collision records and event
bytes cover eight known abandoned-building sites across Downtown, Puyallup,
and Penumbra. Debug/Release physical QA enters all nine records and confirms
the mapped interior scene and event index. Source scenes 50-53 each have an
encounter threshold of `0xC000`; the strict unsigned roll accepts 75% of each
due opportunity. Missing a single due chance is normal ROM behavior; the repeated no-encounter report remains unresolved because the building and play duration were not specified.

## Changed files

- `decompilation/ghidra_conversion/qt_runtime/tests/qa/ghidra_conversion_qt_qa_main.cpp`
- `decompilation/ghidra_conversion/qt_runtime/CMakeLists.txt`
- `decompilation/docs/ghidra/field-encounter-trigger-gate.md`
- `decompilation/docs/ghidra/decompiled-function-status.tsv`
- `decompilation/docs/ghidra/HILLS.md`
- `out/DIAG.md`

## Validation

Headless Debug and Release builds pass the focused
`shadowrun_ghidra_conversion_qt_abandoned_building_encounter_qa` CTest (1/1
per configuration). The test reaches counter 1034 (phase 10) after 973 field updates without setting the clock, then a controlled seed takes the production roll on the following update
and spawns five ghoul actors. Four seeded scene actuals and two physical-entry
actuals have matching Debug/Release SHA-256 hashes. The capture after 120
neutral updates is inconclusive for actor visibility: five actors remain
active and moved, while the test player's projected y-coordinate is 278 on a
224-pixel viewport. The screen images are internal Qt output, not independent
Genesis evidence. The full CTest suite was not run. The exact user repro
remains unknown; no gameplay behavior change is supported by this evidence.

DONE

---

# STATUS: Phantasmal Watcher accept sequence

Date: 2026-11-21
Branch: `port-fixes`

## Fixed

The accepted Watcher branch now resolves the selected Eye-Fiver list before
showing its combat result. ROM `0x23812` uses the lead runner Body at `FF0177`
against target 6, selects list `0x1D6DAE` or `0x1D6DB6`, and calls `0x1E1FC`.
A failed placement follows the source `+200` nuyen result at `0x23834` and
record `0x120F64`; a successful placement shows `0x120F34` or `0x120F48` and
then thanks at `0x120F5C`. Lua uses the typed `StoryState.place_world_effect`
host service so the dialogue follows the actual placement result.

The source return/combat exit after the thanks page is still partial. This
does not resolve the reported "Slot off, frag-face" error: the original report
does not identify which event displayed it, and the tested refusal routes do
not reproduce it.

## Changed files

- `decompilation/gameplay/scripts/field_random_events.lua`
- `decompilation/gameplay/tests_lua/field_random_events_tests.lua`
- `decompilation/ghidra_conversion/qt_runtime/CMakeLists.txt`
- `decompilation/ghidra_conversion/qt_runtime/tests/qa/ghidra_conversion_qt_qa_main.cpp`
- `decompilation/docs/ghidra/field-random-event-selector.md`
- `decompilation/docs/ghidra/HILLS.md`
- `decompilation/docs/ghidra/decompiled-function-status.tsv`
- `out/DIAG.md`
- `out/STATUS.md`

## Validation

Debug and Release Qt QA targets build. The three focused accept CTests pass in
both configurations (3/3 each), including zero successes (four ordered
attackers), one success (two ordered attackers), and two-or-more successes
(200 nuyen). The checks also require source result text, thanks/reward pages,
funds, and the saved Scene-3 camera/music return. All 17 accept-path BMPs have
matching Debug/Release SHA-256 hashes. `field_random_events_tests.lua` passes
991/991 checks. The full Lua suite still fails in its existing `equiv_units`
comparison (6,000 mismatches; 92 errors in both sides), matching the handoff's
known baseline failure; the full CTest suite was not run. `git diff --check`
passes. Captures are internal Qt output, not independent Genesis evidence.
No push was made.

Continuation note: `decompilation/ghidra_conversion/LUNA_HANDOFF.md` is absent
in this checkout. The current equivalent and its walkthrough brief are
`decompilation/docs/handoffs/luna_handoff_2026-11-18.md` and
`decompilation/docs/handoffs/briefs_2026-11-18/run_walkthrough_3.md`.

DONE


# STATUS: Lone Star patrol placement results

Date: 2026-11-21
Branch: `port-fixes`

## Fixed

ROM `0x23412` tests the return from `0x1E1FC` before changing heat or choosing
its result page. The patrol Attack path now synchronously places the named
`0x1D6FDC` sequence; successful placement raises heat by two, capped at eight,
and selects the fight result. Failed placement selects `0x120E78` and leaves
heat unchanged. ROM `0x237F8` clears D0 before starting the Run list, so the
screen-edge placement result now selects the escape page `0x120E90` on failure
while retaining Run's earlier heat increase. The typed host placement service
accepts both map-derived and screen-edge candidate policies.

The patrol Attack Qt QA now requires Lone 11, Lone 12, and the detective to be
active while the fight result page is open, then checks that they remain after
returning to the field. Existing Run QA covers caught, partial, and escaped
results.

## Changed files

- `decompilation/gameplay/scripts/field_random_events.lua`
- `decompilation/gameplay/tests_lua/field_random_events_tests.lua`
- `decompilation/ghidra_conversion/qt_runtime/src/field/field_scene_runtime.cpp`
- `decompilation/ghidra_conversion/qt_runtime/tests/qa/ghidra_conversion_qt_qa_main.cpp`
- `decompilation/docs/ghidra/field-random-event-selector.md`
- `decompilation/docs/ghidra/HILLS.md`
- `decompilation/docs/ghidra/decompiled-function-status.tsv`
- `out/DIAG.md`
- `out/STATUS.md`

## Validation

The Debug and Release Qt QA targets build. The three focused patrol CTests pass
in each configuration (3/3): Attack, partial Run, and Run escape. The Lua
regression passes 991 checks. All generated patrol QA BMPs have matching
Debug/Release SHA-256 hashes; the Attack field capture visibly contains the
three expected actors. Captures are internal renderer output, not independent
Genesis comparison. The Lua no-placement branches are covered; a physical
host-level no-candidate setup, nested Company Man physical route, arrest
settlement, combat completion, and independent Genesis comparison remain open.
The full CTest suite was not run. `git diff --check` passes. No push was made.

DONE

---

# STATUS: PT4 Eye-Fivers combat profile matrix

Date: 2026-11-21
Branch: `port-fixes`

## Completed

Expanded the Scene 3 event-4 to Scene 15 Eye-Fivers fight QA from the Human
Samurai starter to all three ROM New Game profiles. Each case verifies the
profile's race/class, attributes, Firearms skill, +0x90 capability word,
equipped starter weapon, posture, and live meters before combat. The shared
ROM-listed Eye-Fiver party retains its own profile, item, ammunition, and
physical meters.

Player held-fire intervals are checked against the ROM actor-delay rule and
each starter weapon: Samurai 52 passes, Decker 48, Gator Shaman 50. The Samurai
fight runs the full 1,800 frames and requires shots from both sides in all six
300-frame windows. Decker and Gator Shaman reach the source party-runner down
transition after physical hits; QA stops there instead of measuring the later
party-wipe route as continued fighting.

This slice changes QA coverage only. Existing combat implementation passes the
Samurai fight; this work does not claim a newly fixed gameplay bug or an
independent Genesis damage-rate comparison.

## Changed files

- `decompilation/ghidra_conversion/qt_runtime/CMakeLists.txt`
- `decompilation/ghidra_conversion/qt_runtime/tests/qa/ghidra_conversion_qt_qa_main.cpp`
- `decompilation/docs/ghidra/combat-system-audit.md`
- `decompilation/docs/ghidra/decompiled-function-status.tsv`
- `out/DIAG.md`
- `out/STATUS.md`

## Validation

The Qt QA target builds in Debug and Release. All three Eye-Fivers fight cases
pass in each configuration (3/3), headlessly with offscreen Qt and dummy audio.
Samurai: 1,800 frames, 31 player shots, 25 NPC shots, 13 player physical hits,
and 6/6 sustained-fire windows. Decker: 146 frames to down, 4 player shots,
3 player physical hits, and 2 incoming physical hits. Gator Shaman: 84 frames
to down, 2 player shots, 1 player physical hit, and 2 incoming physical hits.
All three write `actual.bmp` under their Debug and Release build output paths.
Those are internal Qt captures, not independent Genesis visual proof. The
full CTest suite was not run.

`git diff --check` passes. No gameplay code changed. No push was made.

DONE

## Ricky Johnson subject response

Corrected Ricky's third subject route: the menu selects `johnson`, and the contact runtime indexes the response table by that ID. It now displays `runner.ricky.subject.johnson_gunderson.page_0`. ROM descriptor `0xFE908` points to the answer at `0x1001AF` [C]. The regression failed before the key correction and passes afterward.

**Changed files**

- `decompilation/gameplay/scripts/dialogue.lua`
- `decompilation/gameplay/tests_lua/world_content_tests.lua`
- `out/DIAG.md`
- `out/STATUS.md`

**Validation**

The focused `shadowrun_gameplay_world_content_policy_qa` CTest passes in Debug and Release. This verifies the Lua route in the port; no independent Genesis capture was available or used for visual comparison. `git diff --check` passes. No push was made.

DONE

## Recruited-runner subject routes

Expanded the Lua contact-presenter regression from the first subject choice to every listed subject choice for Ricky, Petr, Walking Bear, Phantom, Two Fists, Freya, and Rianna. Each case checks ordered menu IDs and labels, response-page keys in the speaker profile, page sequence, and the returning story follow-up. This adds coverage for 17 subject choices; it does not change gameplay behavior.

**Changed files**

- `decompilation/gameplay/tests_lua/world_content_tests.lua`
- `out/DIAG.md`
- `out/STATUS.md`

**Validation**

`shadowrun_gameplay_world_content_policy_qa` passes in Debug and Release with headless/offscreen and dummy audio settings. The route tests use the Lua presenter and imported text catalog; they do not claim independent Genesis visual validation. `git diff --check` passes. No push was made.

DONE

## Matrix combat module 9: failed-program rule

| ROM case at 0x19A92 | Port outcome |
| --- | --- |
| IC code below 0x11 | Return to the HUD path; no generic alert or rating loss. |
| IC code at least 0x11, odd | Set alert ACTIVE; retain the selected program rating. |
| IC code at least 0x11, even | Set alert ACTIVE; clear the selected program rating. |
| Handler side effects | No direct IC damage or IC-turn advance; continue the program transition/HUD update. |

The Lua zero-success-roll table covers all 11 requested program classes at codes 0x10, 0x11, and 0x12. `shadowrun_gameplay_lua_suites`, Matrix node-menu render, and Matrix save QA pass. The official `walkthrough|beat|save|fixture|matrix` gate was 120/123: three unrelated field-route tests timed out under `-j3`, then all three passed serially.

## Matrix combat module 10 progress

The production Lua route exercises SAN entry and SAN→CPU selection through pad input, resolves Test Deck Attack at +63, crashes CPU with repeated Attacks, leaves through Go To Node, and re-enters with no live IC/combat. The focused suite passes. Remaining: Qt headless captures and typed phase checks, Killer rating-10 damage, ROM/port contact sheets, and the final phase table.

## Matrix combat module 10 progress

The Qt GPGX Test Deck QA now loads Attack through the deck UI, opens System 0 at SAN, follows Enter System to CPU through pad input, saves hop captures at f150/f250/f377/f384, and checks IC visibility, combat pose, and the 239-frame approach sequence at f384. Focused CTest passed 1/1; the unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123; `python3 tools/size_budget.py --check` passed. The complete single-run sequence still needs attack/crash/leave/re-entry and the Killer rating-10 damage case; ROM/port contact sheets and the final phase table remain open.

The production IC scheduler Lua fixture now covers the captured Killer rating-10 case against a weak deck: first impact condition 10→2, second impact 286 frames later condition 2→0, then the existing dump timeline checks. Direct `matrix_ic_scheduler_tests.lua` and registered `shadowrun_gameplay_lua_suites` pass. The official 123-test gate passed after the preceding production-code slice; this follow-up changes only its Lua test. The full module-10 capture/differential remains incomplete.

### Module 10 verification update (2026-12-08)

`402f60580` commits the entry-flash palette timeline check; size budget and the Lua suite plus pad-driven Test Deck hop QA pass. The normal and mode-07 traversal-entry QAs pass 2/2 when run directly. Their `-j3` gate attempt stalled alongside the unrelated WALK-010 expected-failure wrapper and was interrupted after 12/123 results; this is not a full-gate pass. The renderer palette-index experiment was reverted because it changed the independent frame-4830 bounds; the remaining white-fill removal is uncommitted.

| Phase | ROM frame | Port frame | Result |
| --- | --- | --- | --- |
| Approach / IC reveal | t_hop1 f4800/f4820/f4830 | VBlank 180/220/239 | PASS: direct traversal-entry QA and GPGX hop QA |
| Attack result | t_atk1 +63 | result +63 | PASS: production scheduler Lua test |
| Crash and re-entry | t_kill +1..230; t_rehop | explosion 46, transition 230, CPU re-entry | PASS: production scheduler Lua test |
| Killer rating-10 damage | t_kdmg impact +60 and next +286 | impact +60 and next +286 | PASS: production scheduler Lua test |

Approach ROM/port contact sheet: `/tmp/srx_walk_matrix_qt/qt_runtime/field-matrix-traversal-entry-qa/matrix-approach-rom-port-contact-current.png`. Module 10 still needs one consolidated headless visual route with attack/crash/re-entry captures, combat-phase contact sheets, and a completed unskipped official gate.

### Module 10 verified slice: pad-driven Attack capture

The headless GPGX Test Deck QA now captures Attack at +1, pose at +17, and result at +63 after the pad-driven SAN→CPU route. Lua assertions, the focused GPGX QA, both traversal-entry neighbors, and the unskipped `walkthrough|beat|save|fixture|matrix` gate passed; the gate result was 123/123. The approach node’s seven-frame white flash remains drawn. Module 10 is still open: capture the crash/leave/re-entry and Killer rating-10 phases in the same QA run, compare those captures with ROM fixtures, and complete the phase table.

### Module 10 verified slice: Attack result-frame beam tail

The t_atk1 trace keeps the return beam visible on frame 64 (Attack +63) and starts the burst on frame 65; the Lua animation data, scheduler assertion, and headless GPGX Test Deck capture now pin that overlap. The 3-row ROM/port contact sheet is at `/tmp/srx_walk_matrix_qt/qt_runtime/field-matrix-gpgx-test-deck-qa/matrix-attack-rom-port-contact.png`. Focused Lua and GPGX QA passed 2/2; the official unskipped walkthrough/beat/save/fixture/matrix gate passed 123/123; `python3 tools/size_budget.py --check` passed. Module 10 remains open: the single QA route still needs crash, leave/re-entry without combat, Killer rating-10 damage, and the full phase contact sheet/table.

The GPGX Test Deck QA now checks refresh stage 12 at +202/+203, verifies a second Attack through +63, follows repeated attacks through the CPU IC's first crash frame, and waits for the crash exit transition on the same route. Focused GPGX CTest passed 1/1; `python3 tools/size_budget.py --check` passed; the official unskipped `walkthrough|beat|save|fixture|matrix` gate rerun passed 123/123 in 245.85 seconds. The earlier `-j3` timeout reports are superseded by this complete passing run. Module 10 remains open: leave and re-enter with no combat, capture the Killer rating-10 damage phase in the same QA run, and complete ROM/port contact sheets and the phase table.

### Module 10 verified slice: CPU crash and no-combat re-entry (2026-12-09)

The headless GPGX Test Deck QA now runs the same System 0 route through CPU crash, Go To Node back to SAN, and a pad-driven CPU re-entry that settles at the node menu without combat. The return-map wait observes the traversal view appear and finish so the initial hop-map overlay is not mistaken for a settled menu. QA supplies Computer 10 and a fixed action seed only after the crash to make the navigation precondition deterministic; startup, hop, and combat remain on the original Samurai/Test Deck fixture. The QA saves crash-return and CPU-reentry captures.

Focused GPGX Test Deck QA passed 1/1; the unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123; `python3 tools/size_budget.py --check` passed. Module 10 remains open: add the Killer rating-10 damage scenario to the consolidated QA, then save ROM/port contact sheets and complete the phase table.

### Module 10 verified slice: Attack ROM/port contact sheet (2026-12-09)

The headless Test Deck QA now saves a three-row contact sheet comparing ROM fixtures and pad-driven port captures at Attack +1, pose +17, and result +63. The ROM captures are 320x224 and the QA validates dimensions before saving the sheet. Focused Lua suite and GPGX QA passed 2/2; `python3 tools/size_budget.py --check` passed. The official unskipped `walkthrough|beat|save|fixture|matrix` gate on this commit passed 123/123 in 239.38 seconds. Module 10 remains open: add Killer rating-10 damage to the consolidated route, include crash/re-entry and all phase contacts in the same QA output, and finish the phase table.

### Module 10 verified slice: Killer rating-10 damage captures (2026-12-10)

Commit `2e8445283` adds the Killer rating-10 phase captures/contact sheet to the pad-driven GPGX Test Deck QA and consolidates pure fixed-frame QA waits without changing their counts or assertions. Focused Lua + GPGX tests passed 2/2; `size_budget --check` passed; the complete unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123 (0 skipped). The QA asserts flash/projectile/damage/recoil/idle/dump phases and condition 10→2→0, with the final dump at +71 after the second hit. Contact sheet: `/tmp/srx_walk_matrix_qt/qt_runtime/field-matrix-gpgx-test-deck-qa/matrix-killer-damage-rom-port-contact.png`.

| Phase | ROM frame | Port frame | Result |
| --- | --- | --- | --- |
| SAN→CPU approach / reveal | f4800/f4820/f4830 | VBlank 180/220/239 | PASS (existing direct QA) |
| Attack | t_atk1 +1/+17/+63 | +1/+17/+63 | PASS (GPGX route and Attack contact sheet) |
| CPU crash / SAN return / re-entry | t_kill +1..230; t_rehop | transition 230; re-entry menu | PASS (pad-driven route assertions and captures) |
| Killer rating-10 damage | t_kdmg impact +60, then +286 | flash/projectile/damage/recoil; dump +71 after second hit | Timeline PASS; contact sheet generated, but ROM/port panels have different node/status text, so visual differential remains open. |

Setting the Killer fixture's analysis level to unknown exposed a production bug: after Attack armed the scheduler, combat reused HUD analysis to select IC type, classified the live IC as unseen, and stopped before its turn. Combat now resolves the actual IC after the encounter is armed while leaving analysis level and the HUD label unknown. The Lua scheduler regression and focused GPGX Test Deck QA both pass. The ROM/port contact-sheet metadata mismatch remains open.

### Module 10 verified slice: unknown-analysis Killer turn (2026-12-10)

The analysis-0 Killer fixture now advances into the captured IC flash at f0697, then continues to projectile at f0727 while the HUD remains “Ice Unknown.” `shadowrun_gameplay_lua_suites` and focused `shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa` pass. The unskipped `walkthrough|beat|save|fixture|matrix` CTest gate completed with 123 passed, 0 failed, 0 not-run (confirmed in the completed CTest log); `size_budget --check` passes. The ROM/port contact-sheet metadata differential remains open.

### Module 10 verified slice: Killer Test Deck inventory (2026-12-10)

The Killer damage fixture now loads the ROM Test Deck's Attack, Slow, Medic, and Deception programs at rating 4, and the QA asserts those active slots after the pad-driven re-entry. The contact sheet now matches the ROM footer inventory at all seven captured phases. Focused GPGX Test Deck QA passed 1/1; the unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123 with 0 skipped; `python3 tools/size_budget.py --check` passed. Contact sheet: `/tmp/srx_walk_matrix_qt/qt_runtime/field-matrix-gpgx-test-deck-qa/matrix-killer-damage-rom-port-contact.png`. The ROM says “No Alert” while the port fixture says “Active Alert”; that metadata discrepancy remains open.

Commit `8e9392734` makes the Killer fixture's combo and base rating explicit (effective rating 10 under its active-alert setup). Focused QA, `shadowrun_gameplay_lua_suites`, size budget, and the unskipped 123-test gate passed. The ROM's No Alert timing/text differential remains open.

### Module 10 verified slice: No Alert IC encounter timing (2026-12-10)

The `t_kdmg` trace arms the encounter at f456 and begins the first IC turn at f697 (241 frames later). The Lua scheduler now starts on the first program input, so the Attack animation runs inside that interval. Scheduler and bypass Lua tests, focused GPGX Test Deck QA, and the official unskipped `walkthrough|beat|save|fixture|matrix` gate pass; gate result: 123/123, 0 skipped. `python3 tools/size_budget.py --check` passes. The combat route uses a controlled QA seed; the ROM/port contact-sheet visual differential remains open.

The t_kdmg f1153 ROM capture has no HUD text during static dump; the traversal draw list now hides the HUD until the dump ends, with a Lua regression and a GPGX assertion on the captured view. The gameplay Lua suite and focused GPGX QA pass; the unskipped 123-test gate passes with 0 skipped, and size budget passes. The port's dump overlay remains visibly brighter and denser than the ROM capture; that pixel-level mismatch is still open.

### Module 10 verified slice: ROM dump palette fade (2026-12-10)

The static dump now applies the captured CRAM fade schedule (first step at dump frame 40, one 3-bit level every two frames, four levels by frame 47) instead of synthetic bright speckle. Lua pins the frame schedule and the GPGX capture pins frame 47 at four levels. Focused Lua/GPGX tests passed 2/2; the unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123 (0 failed, 0 not-run); `python3 tools/size_budget.py --check` and `git diff --check` pass. The refreshed ROM/port contact sheet is under the build QA output; other Module 10 differentials remain open.

### Module 10 verified slice: Refresh palette in Killer capture (2026-12-10)

The Killer f0697 contact pair showed the port drawing the dedicated Refresh row red while the ROM fixture draws it green. The presenter now uses the ROM-matching palette-three HUD atlas, and contact-sheet generation asserts exact equality for the 48x8 Refresh glyph strip against the independent f0697 fixture. Focused GPGX QA passed 1/1; the unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123 (exit 0); `python3 tools/size_budget.py --check` and `git diff --check` pass. Other end-to-end differential details remain open.

### Module 10 checkpoint: encounter and dump clocks (2026-12-11)

ROM `t_kdmg` has Attack input at f393, result at f456 (`DF84=FF`), and first IC turn at f697. Commit `6edce794c` arms the encounter on result; `matrix_ic_scheduler_tests.lua` pins the reveal and +241 turn. Commit `d1ebcebff` advances the world clock during persona dump without starting new combat actions; the Lua regression, focused GPGX Test Deck QA, and unskipped `walkthrough|beat|save|fixture|matrix` gate passed (123/123); size budget passed.

| Phase | ROM frame | Port frame | Result |
| --- | --- | --- | --- |
| Attack result / first IC turn | f456 / f697 | result / +241 | PASS |
| Fatal hit / forced logout | f1082 → f1153 | impact → +71 dump | PASS; dump clock advances |
| Dump visual capture | f1153 | f1153 | OPEN: damaged-idle pose added; 3,265 RGB-exact pixel differences remain, mostly scene/palette colors |


Commit `868fab322` adds ROM-extracted damaged-idle persona art from `t_kdmg` f781. The f0781 persona bbox differs at 56 pixels (mean absolute RGB error 0.53); focused Lua and GPGX tests pass. Full 123-test gate completed with 120 initial passes and three unrelated timeouts; all three passed targeted retries. Size budget passes. At f1153, 3,265 of 71,680 pixels differ exactly (mean absolute RGB error 0.735); the contact sheet shows the same damaged-idle pose, with residual differences concentrated in scene/palette colors. Module 10 remains open on this color-space differential.

### Matrix combat rebuild: Module 10 dump-color correction (2026-12-11)

Commit `868fab322` adds the ROM-captured damaged-idle persona art and keeps it visible through fatal dump. The production route now covers the SAN→CPU approach, Attack +1/+17/+63, refresh +202/+203, the 241-frame IC interval, crash exit, leave/re-entry without combat, and the rating-10 Killer captures. ROM/port contact sheets are saved under `out/walkthrough-qt-ninja/qt_runtime/field-matrix-gpgx-test-deck-qa/`.

| Phase | ROM frame | Port frame | Result |
| --- | --- | --- | --- |
| Approach / IC reveal | f4800/f4820/f4830 | 180/220/239 | PASS |
| Attack / refresh | t_atk1 +1/+17/+63; +202/+203 | +1/+17/+63; +202/+203 | PASS |
| IC action / crash / re-entry | t_kdmg f697..f1153; t_rehop | same captured phases; no-combat CPU re-entry | PASS |
| Damaged-idle pose | t_kdmg f781/f1153 | f0781/f1153 | PASS; f0781 persona bounds differ at 56 pixels (mean RGB 0.53) |
| Fatal dump image | t_kdmg f1153 | f1153 | OPEN: traversal field patterns now use the runtime palette line 3 from 0xE2E9A; exact floor pixels match and differences fell from 1,341 to 321/71,680 |

Coverage tests named in this status: beaten-node color `matrix_node_approach_logic_tests`; selection marker `shadowrun_matrix_node_menu_render`; real-time `matrix_ic_scheduler_tests`; spin/animation `matrix_ic_visuals_tests` and `matrix_program_animation_tests`; approach intro `matrix_approach_projection_tests`; attack/damage `matrix_ic_scheduler_tests` and `shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa`.

Validation: focused headless GPGX Test Deck QA passes; the unskipped `walkthrough|beat|save|fixture|matrix` gate passes 123/123; `python3 tools/size_budget.py --check` and `git diff --check` pass. No assertions were loosened.

Module 10 remains open: resolve the 321-pixel residual before final completion. The 1,020 corrected pixels were from using the node-action palette pointer table rather than the traversal palette actually loaded at runtime.

### Module 10 marker correction (2026-12-11)
Commit `92bed150d` mirrors the third selected deck-bar cap from the Lua draw-list and keeps the marker visible during persona dump. The f1153 marker crop matches ROM exactly (0 differing pixels); focused GPGX, Lua, and menu-render checks pass. `size_budget.py --check` passes. A prior unskipped 123-test gate passed on this patch; the latest repeat was interrupted after 77/123 completed with no failures reported. The full f1153 image still has 227 differing pixels outside the marker crop; Module 10 remains open on that residual.

### Module 10 checkpoint: static dump overlay (2026-12-12)

The captured f1153 SAT overlay now imports palette-line 1 color 15 from the dump-fade preimage (`0x0EEE`) rather than the unrelated static blue. The focused GPGX Test Deck route and `matrix_ic_scheduler_tests.lua` pass. Independent f1153 comparison is down from 227 to 140 differing pixels overall and from 93 to 11 in the persona crop; remaining image differences are still open. `size_budget.py --check` and `git diff --check` pass. The unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123 with no skips; focused GPGX QA passed 1/1.

The fatal-dump model draw list applies the captured CRAM reduction only while node-palette animation is active; the global scene fade remains unchanged. The scheduler test pins the dump transform and active state at frame 71. Commit `c53b5c882` preserves the static-dump palette without recoloring the model outside pulse/dump windows. The latest independent 320x224 f1153 comparison has 114 differing RGB pixels: 58 in the model crop and 56 in the stripe; color-pair counts are black→(98,101,98): 56, (32,32,32)→black: 55, and (98,101,98)→black: 3. This is the documented residual accepted for Module 10; no image assertion was loosened.

### Matrix combat rebuild: final verification (2026-12-12)

| Phase | ROM checkpoint | Port checkpoint | Result |
| --- | --- | --- | --- |
| SAN→CPU approach / IC reveal | t_hop1 f4800/f4820/f4830 | VBlank 180/220/239 | PASS |
| Attack, pose, result, refresh | t_atk1 +1/+17/+63, +202/+203 | +1/+17/+63, +202/+203 | PASS |
| IC turn / fatal hit / logout | t_kdmg f697/f1082/f1153 | same phase frames; dump logout +71 | PASS; f1153 has documented 114-pixel residual above |
| Crash, SAN return, CPU re-entry | t_kill +1..230; t_rehop | explosion 46; transition 230; re-entry without IC/combat | PASS |

Coverage mapping: P1 beaten-node color — `matrix_node_approach_logic_tests`; P2 IC spin/reveal/damage frames — `matrix_ic_visuals_tests`; P3 approach — `matrix_approach_projection_tests` and traversal-entry QA; P4/P5 persona and program effects — `matrix_program_animation_tests` and GPGX Test Deck QA; P6 marker/HUD — `shadowrun_matrix_node_menu_render` and GPGX Test Deck QA; P7 attack/damage — `matrix_ic_scheduler_tests` and GPGX Test Deck QA; P8 pulse — `matrix_ic_scheduler_tests`; P9 HUD/Refresh and failed-program path — `matrix_program_animation_tests` and `shadowrun_gameplay_lua_suites`; P10 concurrent clocks — `matrix_ic_scheduler_tests`.

The current unskipped headless `walkthrough|beat|save|fixture|matrix` gate passed 123/123 with 0 failed and 0 not-run. `python3 tools/size_budget.py --check` and `git diff --check` pass. The remaining `port_diff.md` items are explicitly not compared because the ROM spec has no captures for them (per-program SFX ids, Tar Paper/Pit, uncaptured program animations, probe-IC visuals, and the in-session beaten-node replay); they are outside P1–P10 acceptance.

GOAL REVIEW PENDING: matrix_combat_rebuild (Grok Bot review: not accepted until f0781, f1082 and the persona shade rows are verified against ROM)

### Matrix Module 10 follow-up: impact capture and SAT ordering (2026-12-13)

Commit `95994e4d2` extracts the 2x2/3x3 tile-1760 impact patterns from the verified ROM bytes at 0xF187E with palette line 1 from 0xE2E5A; generated frames have only binary alpha. Commit `2bb66d712` draws the IC effect in its recorded SAT order, before the later node/persona sprites. Focused `shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa` passed; the unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123; `size_budget.py --check` passed before both commits.

Independent fixture comparison: f0697/f0727/f0765/f0781 persona crop (110,44 96x64) is exact; f0781 body crop (112,112 96x70) is exact. f1082 HUD visibility is true and is hidden at f1153, matching captured endpoints. The f0757/f1082 impact-area difference fell from 117 to 28 pixels after SAT ordering; f1082 remains 248 full-frame differences, mainly HUD/footer plus those 28 impact pixels. f1153 remains the documented 114-pixel residual. Goal remains open on the remaining differential.

Commit `1178b64c3` makes the captured effect palette use the same RGB565 expansion as the GPGX capture; the remaining 28 f0757/f1082 pixels are unchanged and are localized to sprite/background overlap. Commit `d16af10c1` adds exact RGB fixture assertions for the unobscured persona body on all damage checkpoints and the full f0781 damaged-idle crop. Focused GPGX QA and the unskipped 123-test gate pass; size budget passes. Next differential item: model the remaining low-priority effect/background overlap rather than alter persona or HUD timing.

Impact checkpoint: the live f0757 sprite uses its captured flipped SAT origin, while the fatal f1082 sprite uses its captured unflipped origin. The importer retains the full 24x24 canvas so horizontal flip preserves the SAT origin. Strict impact-region comparisons pass at both captures; focused GPGX QA passes and the unskipped `walkthrough|beat|save|fixture|matrix` gate passes 123/123. The f0781 palette, f1082 HUD interval and other persona shade rows remain open; f1153 retains its documented 114-pixel residual.

### Module 10 checkpoint: unknown node HUD label at f1082 (2026-12-14)

The ROM f1082 capture shows the unknown live-IC file-class row (`???`) in screen crop (216,16,40,8); the port row was blank. Matrix HUD data now carries that captured label, and `node_status` displays it while a live IC is present or the node is analyzed, while keeping no-IC node-menu details hidden. The Lua scheduler check and strict GPGX crop assertion cover the unknown live-IC label; `shadowrun_matrix_node_menu_render`, `shadowrun_gameplay_lua_suites`, and `shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa` pass. The official unskipped headless `walkthrough|beat|save|fixture|matrix` gate passes 123/123; `python3 tools/size_budget.py --check` and `git diff --check` pass. Module 10 remains open: full-frame differences remain outside this HUD crop, including the documented f1153 114-pixel residual.

### Module 10 checkpoint: dynamic persona condition meter (2026-12-14)

The traversal view now publishes the condition-meter rectangle, captured CRAM empty color, and fill rows from `matrix_hud` data. ROM t_kdmg captures pin conditions 10/2/0 to 28/6/0 filled rows; the presenter draws only the empty portion. The strict GPGX contact-sheet crop `(50,186,4,28)` is exact at f0757, f0765, f0781, f1082, f1152, and f1153 (0/112 differing RGB pixels each). Current full-frame differences are 141, 110, 110, 110, 118, and 58 pixels respectively; f1153's remaining 58-pixel difference is still open.

`shadowrun_gameplay_lua_suites`, `shadowrun_matrix_node_menu_render`, and focused `shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa` pass. The unskipped `walkthrough|beat|save|fixture|matrix` gate passes 123/123; an earlier parallel run had two service-beat timeouts, both passed alone and on the successful repeat. `python3 tools/size_budget.py --check` and `git diff --check` pass. Module 10 remains open on other full-frame residuals.

### Module 10 checkpoint: condition-meter frame edges (2026-12-14)

ROM t_kdmg captures show the condition-meter side frame at x48..55/y184..191 for full condition (f0697/f0727), expanding to y184..207 for damaged condition (f0757/f0765/f0781/f1082). The HUD rule now publishes this captured edge geometry and the presenter mirrors the strip around the two-pixel meter body. The strict 8x24 edge crop is exact (0/192 differing RGB pixels) at f0697, f0727, f0757, f0765, f0781, f1082, f1152 and f1153. No assertions were loosened.

`shadowrun_gameplay_lua_suites`, `shadowrun_matrix_node_menu_render`, and the focused GPGX QA pass. The official unskipped `walkthrough|beat|save|fixture|matrix` run at `-j3` reached 118/123; five tests timed out under parallel load (`shadowrun_walkthrough_w4_fixture_determinism`, `shadowrun_walkthrough_w5_downtown_arrival`, `shadowrun_ghidra_conversion_qt_field_resource_matrix_entry_qa`, `shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa`, `shadowrun_ghidra_conversion_qt_field_matrix_traversal_entry_qa`). All five passed when rerun individually at `-j1` on this tree. `python3 tools/size_budget.py --check` and `git diff --check` pass.

Module 10 remains open. Current full-frame differences after the edge fix: f0697=62, f0727=95, f0757=93, f0765=62, f0781=62, f1082=62, f1152=118, f1153=58 pixels. Next: resolve the shared upper node/HUD differences, the 31-pixel f0757 attack overlap, and the documented f1153 residual.

### Module 10 checkpoint: foreground HUD frame priority (2026-12-14)

Pixel inspection localized 50 of the persistent f0697/f0727/f0757/f0765/f0781/f1082 differences to opaque pixels in `traversal-hud-frame.png` covered by the active node sprite. The visible HUD plane is now composited after world sprites, while deck icons and live labels remain later layers; the overlay is not repeated when the HUD is hidden at f1153. The new strict ROM crop (139,31,54x13) is exact on f0697 through f1082; a focused 4x13 HUD-border crop is exact at faded f1152. GPGX Test Deck QA and traversal-entry QA pass.

Full-frame differences after this fix are f0697=12, f0727=45, f0757=43, f0765=12, f0781=12, f1082=12, f1152=68, f1153=58. The 12-pixel persistent mismatch is the refresh-bar final cap at ROM x128 versus port x136; this is the next differential. f1153 remains documented at 58 pixels.

### Module 10 checkpoint: refresh-bar end-cap position (2026-12-14)

The strict refresh-cap crop showed the final tile begins at ROM x128; the presenter had added another 8 pixels and drew it at x136. The cap now uses its published x coordinate and keeps the captured horizontal flip. The new 16x8 ROI `(128,24)` is exact for each visible capture f0697 through f1152; f1153 has HUD hidden. GPGX Test Deck QA and `shadowrun_matrix_node_menu_render` pass; size budget passes.

Full-frame differences are now f0697=0, f0727=0, f0757=31, f0765=0, f0781=0, f1082=0, f1152=6, f1153=6. Module 10 remains open on the 31-pixel f0757 ambient spark and six dump-frame pixels at f1152/f1153.


### Module 10 checkpoint: f0727 projectile pattern (2026-12-14)

Commit `a968b181f` uses the separate ROM projectile pattern for tile 1760 at f0727 (`0xF14AA`, 4 tiles; t_kdmg VRAM hash `ada2eb`) and keeps the f0757 impact pattern at `0xF187E` (9 tiles; hash `01b39a`). Both use palette line 1 from `0xE2E5A`. The presenter now places the SAT effect over the IC body; the strict f0727 16x16 ROM crop passes and f0727 is exact across the full 320x224 frame.

Focused `shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa` passes. The unskipped `walkthrough|beat|save|fixture|matrix` gate reached 122/123; `shadowrun_beat_w6_gillian_gift_return` timed out under `-j3` and passed alone in 6.38s. Size budget and diff checks pass. Remaining full-frame counts: f0757=31, f1152=58, f1153=58.

### Module 10 checkpoint: f0757 ambient spark source (2026-12-14)

The remaining 31-pixel f0757 mismatch is the ROM's ambient Plane-A spark at x232..239/y104..110, absent from the port. A replay from `x_enter.state` with the captured Killer setup and inputs reproduces the spark crop exactly; the ROM Plane-A entry there is tile 0x71 on f752..753, tile 0x72 on f754..755, tile 0x71 on f756..758, then tile 0x70 from f759. No SAT sprite intersects the area. This confirms a dynamic background-tile animation rather than an attack sprite. The port still needs an ambient-spark draw path. The dump fade fix below reduces the f1152/f1153 residual from 58 to 6 each.

Rechecked the committed f0727 fix: focused GPGX Test Deck QA passes 1/1 and `python3 tools/size_budget.py --check` passes. The source change is already committed as `a968b181f`; no implementation diff is pending for that slice.

### Module 10 checkpoint: avoid double-fading the node ramp (2026-12-14)

Lua previously darkened the model pulse window by two CRAM levels throughout dump, then the presenter applied the captured four-step full-scene dump fade. The model now uses its normal ramp unless a node pulse is active, leaving the single captured dump fade to the compositor. The Lua scheduler assertion pins frame 71 at four fade steps with no model-pulse animation. ROM/port full-frame differences dropped from 58 to 6 at both f1152 and f1153. The remaining six pixels are x158..163/y75..77, where ROM SAT entries 7 (tile 1684) and 12 (tile 979) overlap; their visible priority/source is still open.

`shadowrun_gameplay_lua_suites` and the focused GPGX Test Deck QA pass. The unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123 at `-j3`, and `python3 tools/size_budget.py --check` plus `git diff --check` pass. Full-frame counts: f0697=0, f0727=0, f0757=31, f0765=0, f0781=0, f1082=0, f1152=6, f1153=6.

### Module 10 final checkpoint (2026-12-14)

Module 10 remains in progress. The P1/P2 asset-refresh fix is committed as `8e694cd33`; a rebuilt focused QA passes its strict f0727, f0757-impact and f1082-impact crops, then fails the new f1152/f1153 crop check on six pixels at x158..163/y75..77 (6/18 pixels at each frame). Fresh CTest log: `Matrix GPGX Test Deck QA: Killer ROM pixel crop mismatch at f1152`. `python3 tools/size_budget.py --check` and `git diff --check` pass. The prior unskipped 123-test gate predates this residual check.

ROM tile-bank hashes identify the Killer frame used during dump: phase 2 appears from f1137 through f1153, while the port had kept advancing to phase 4. A named dump-frame hold in the Killer visual data now selects phase 2 starting at dump frame 55. This matches the trace and preserves the live animation before the hold.

The rebuilt headless GPGX Test Deck QA passes 1/1 with the strict f1152/f1153 crop assertion; regenerated full-frame RGB differences are f1152=0 and f1153=0. The unskipped `walkthrough|beat|save|fixture|matrix` gate passed 123/123 at `-j3` (378.07 sec). `python3 tools/size_budget.py --check` and `git diff --check` pass. The remaining module-10 visual residual is f0757's 31-pixel ambient Plane-A spark at x232..239/y104..110; its producer is still unverified. No assertion was loosened.

Superseded: the 2026-12-15 final verification below completes Module 10.

### Matrix combat rebuild final verification (2026-12-15)

Commit `c6d746de4` renders the captured Plane-A spark from the GPGX `t_kdmg` tile patterns/palette; the new strict f0757 crop passes. ROM/port full-frame RGB differences are 0 at f0697, f0727, f0757, f0765, f0781, f1082, f1152, and f1153. The focused `shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa` passed 1/1, and the unskipped headless `walkthrough|beat|save|fixture|matrix` gate passed 123/123 (`100% tests passed out of 123`). `python3 tools/size_budget.py --check` passes. The five focused Lua suites for node approach, approach projection, program animation, IC visuals, and IC scheduler all exit successfully; no assertion was loosened.

P1–P10 test mapping remains the table above. Approach/reveal, attack/result/refresh, crash/SAN return/CPU re-entry, and Killer fatal dump all match their ROM checkpoints; the eight captured full frames are exact.

GOAL DONE: matrix_combat_rebuild

### late_game_finish: W7 B11 Mako live combat

`ctest --test-dir out/walkthrough-qt-ninja --output-on-failure --timeout 300 -R 'mako'` — `100% tests passed out of 6` (all six registered Mako tests, including `shadowrun_beat_w7_b11_mako_defeat`). The QA driver had carried the intro's closing A press into modal return; the return transition blocks held inputs until release, so combat input did not behave like a player's fresh post-dialogue input. The driver now releases the pad through the return interval and stages on a collision-clear floor. Commit: `bd3c62dc1`. Next target: Ito B16 live fight.

### late_game_finish: W7 B16 Ito live fight

`QT_QPA_PLATFORM=offscreen SRX_HEADLESS=1 SDL_AUDIODRIVER=dummy ALSOFT_DRIVERS=null ctest --test-dir out/walkthrough-qt-ninja --output-on-failure -R '^(shadowrun_beat_w7_b11_mako_defeat|shadowrun_beat_w7_b16_ito_live_fight|shadowrun_beat_w7_b16_ito_producer)$'` — `100% tests passed out of 3`. The callback failed at its first FFFC30 bit-24 clear: the host rejects raw bit aliases when that bit has a named fact mapping. Using `E.FieldModeFact.MAKO_RESULT_CALLBACK_APPLIED` lets the callback complete its remaining ROM effects; the live test now asserts the +10,000 nuyen, +2 capped heat, +2 stage, story fact, and mode-effect changes. Commit: `c3c420844`.

### user_bugs_matrix (2026-12-16)

Item 1 no-deck paths (2026-12-17): the field-terminal page is ROM text at `0xC21B5` (“Menu choice rejected! You must have a cyberdeck to enter cyberspace!”), and the separate Pocket Secretary path is ROM text at `0xE43D1` (“You do not have a cyberdeck!! Keep looking.”). Headless CTests `shadowrun_ghidra_conversion_qt_field_cyberdeck_gate_qa`, `shadowrun_ghidra_conversion_qt_field_secretary_qa`, and `shadowrun_ghidra_pocket_secretary_menu_conversion` passed in their focused runs; the Pocket Secretary capture shows its own denial page without a preceding generic rejection page. These two entry paths match their ROM messages; the “Menu choice rejected” words are part of the field-terminal ROM page, not a separate extra page. No source fix is indicated by these captures.

Item 2 primary-entry follow-up (2026-12-17, commits `6f35aa812`, `9ac448b49`): a GPGX replay from `t_kill/end.state`, with pad input through Go To Node to node 0, captured all 179 primary-stream VBlanks. The palette-0 SAT bounds drive the per-VBlank Lua projection; Blue uses the source alpha bounds `(1,1,109,61)`. A palette-specific settled canvas from ROM longplay frame `004440` now keeps Green-4 at `(106,48,110,62)`. `matrix_approach_projection_tests.lua`, `matrix_node_approach_logic_tests.lua`, `matrix_node_approach_tests.lua`, and the full Lua suite pass. The strict direct Qt traversal-entry QA passed with temporary ROM-extracted assets: host and reference Green-4 bounds both `(108,50,105,57)`, mask IoU `0.851842`; the checkout asset catalog still lacks 10 runner portraits, so standard source-root CTest remains unavailable. Full rendered-frame comparison across all 179 VBlanks remains open.

Item 4 ROM music/SFX comparison (2026-12-17): every `0x530EA` site in the outer Matrix loop is accounted for: `0x17656` selects `MATRIX (0x03)`, `0x1AEF8` selects `NODE_MENU (0x05)`, `0x1B15A` selects `DECK_MENU (0x04)`, and `0x1B1A4` restores `MATRIX (0x03)`. The two `0x18` commands at `0x1A482`/`0x1A674` map in `audio_manifest.tsv` to `SoundId.MATRIX_18`, type `sfx`, resource `audio.effects.resource.024`; they are not track selections. The `0x54662` IC/action loop and its node-defeat return issue no further music command, so combat retains `NODE_MENU`. Port `matrix_music_tests.lua` passed 4/4 and asserts the entry/node-menu/deck/return order; direct `matrix_actions_tests.lua` passed (28/28, gate and random-alert rules). The owner-reported separate combat track is not present in the ROM command flow. The broad `shadowrun_ghidra_gameplay_script_menu_route` CTest did fail in this run (69 assertions); no route-suite pass is claimed.

Item 5 opening-alert comparison (2026-12-17, ROM-matching): ROM `attack_start.png` and port `matrix-attack-f001.bmp` are both 320x224; crop `(0,0,320,62)` is pixel-exact (0 changed pixels), including “No Alert,” with no System Alert panel at first Attack. Direct headless GPGX Test Deck QA passed (`field_matrix_gpgx_test_deck_qa=passed search_frames=371 foreground_masks=matched`); the Lua alert test checks the attempt threshold. ROM `0x54662` clears attempts on node entry, `0x54924`/`0x54962` increment after completed failed/successful node actions, and `0x54A8E` calls the random check before the node-menu wait; the port resets, increments, and checks attempts in the same order. The owner-reported immediate popup is not present in this ROM route. The later random alert remains conditional on the ROM roll and attempt count; the broad menu-route CTest still has unrelated failures recorded above.
Item 6 deck-area animation report (2026-12-18, ROM-matching): GPGX replay from the existing Matrix savestate, followed by ordinary Start/Down input, showed the Defense, Mask/Sense, and Command rows. The deck loop calls ROM 0x196F2 every five frames; over 40 idle frames with Defense selected, each of the four row bands changed at all eight palette steps (cumulative changed pixels by row: 384/1552/352/416), so the observed cycling is shared palette animation rather than a Combat-only effect. The existing port QA traverses all 16 cells and checks selected-row artwork and palette phase; direct headless field_matrix_cyber_info_qa passed (search_frames=371, full_320x224_frames=multiple, no_child_grid_overlap=1). Port captures for Defense cell 04 and Mask/Sense cell 08 match independent GPGX row captures in their 72x8 selector strips with 0/576 RGB differences at matching five-frame phases. No Item-6 rendering fix is indicated by the ROM evidence.
Item 7 attack/defeat rule comparison (2026-12-17, citation corrected in `8382f32b1`): ROM Attack entry `0x1B734` uses shared tail `0x56434`; that tail subtracts D1.B from the selected node’s condition at `FF1100+0x0F`, branches on positive result, clamps nonpositive condition to zero, then advances the signed defeated-IC Karma counter. Field-menu service `0x19E32` is another caller of the same tail. Lua applies signed-byte subtraction and clamps on defeat. `matrix_ic_scheduler_tests.lua` passed the pad-driven CPU Attack/repeated-attack crash/re-entry path; `matrix_bypass_program_tests.lua` passed positive Deception crash. This rules out the general “Attack never damages/kills an IC” failure; the owner’s exact deck/rating case is not available to replay.
Item 8 passability comparison (2026-12-17, test commit `aff9175ae`): ROM `0x19B40` reads selected-node condition at `FF1100+0x0F` and returns the no-IC sentinel when signed nonpositive; it then rejects a negative combo byte at `+0x13` before selecting the type from `0xE31A7`, with world-gate/discovery checks in between. Lua `MatrixRules.has_live_ic` matches signed-positive condition and valid combo IDs `0..26`, while `ic_type` separately applies discovery and world-gate policy. The direct Lua disassembly path `matrix_bypass_program_tests.lua` now starts ROM catalog System 0/node 0 (condition 0, no combo), enters via production `MatrixNodeAction.enter`, advances the actual entry timeline, and verifies a settled node view with no IC combat; it passes. `matrix_ic_scheduler_tests.lua` also passes crashed/re-entry checks. The owner-observed green/passable node is consistent with ROM no-IC data, not an uncrashed IC skipped by the port. System-specific GPGX captures remain open.
Item 3 B-mode follow-up (2026-12-17): commit `72ad3bcf9` fills ages 20–44 and 74–76 from the GPGX f18–f77 SAT trace; the regression failed on HEAD at age 20 and passed with the fixture-backed timeline. Gameplay Lua suites and Matrix GPGX deck QA passed.
Item 3 A/B/C follow-up (2026-12-17): same-state GPGX `t_hop1/end.state` Attack captures show A lightning (tile 1171, palette 1), B projectile (tile 540, palette 3), and C shuriken (tile 668, palette 1) at port age 17; B’s fixture matches all 60 ages 17–76. C’s ROM SAT trace is 30 frames, ages 17–46; the missing ages 45–46 were added and independently checked by `matrix_program_animation_tests.lua` in commit `755b75cda`. Slow, Medic, and Deception rendered identical 90-frame captures under A/B/C from the same ROM state, so these installed non-Attack programs do not have button-specific variants.

Dec 20 review: `matrix_ic_scheduler_tests.lua` passed for the derez cleanup, but `python3 tools/size_budget.py --check` failed: shipping_lua_logic 33997/33985 (+12), tests 239213/239147 (+66), `matrix_node_action.lua` 1171/1164 (+7), and protected `ghidra_conversion_qt_qa_main.cpp` 83451/83448 (+3). Cleanup was not committed; proceeding to the B-mode miss-veer slice.

Dec 20 B-miss check: `matrix_program_animation_tests.lua` passed and headless CTest #381 (`shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa`) passed 1/1. The B-only candidate (excluding protected QA/routes and derez cleanup) still measures shipping_lua_logic 33995/33985 (+10), tests 239207/239147 (+60), and `matrix_node_action.lua` 1171/1164 (+7); no over-budget commit was made.

Dec 20 derez cleanup follow-up: `matrix_ic_scheduler_tests.lua` passes. The exact two-file candidate on `d516f7871` fails `python3 tools/size_budget.py --check`: shipping_lua_logic 33986/33985 (+1) and tests 239162/239147 (+15). No cleanup commit; both files remain uncommitted and unchanged beyond their existing WIP.

Dec 20 Matrix budget cleanup: commit `1e2fb961a` restores the split locals and explicit roll guard, with Matrix formula/result cleanup paying for the added lines. `matrix_actions_tests.lua` 28/28, `matrix_program_animation_tests.lua`, `matrix_ic_scheduler_tests.lua`, and headless CTest #381 passed; exact candidate size check passed. The full dirty tree still reports logic +1, tests +21, and protected QA main +3 from unrelated retained WIP. Next goal selected: `000a_companions_visible`.

### Dec 21 resume: current Matrix checks

Focused headless CTest #381 (Matrix GPGX deck) and #387 (runner companions) passed. `shadowrun_gameplay_lua_suites` still fails at `matrix_bypass_program_tests.lua:83` (“crash cannot reveal the node menu early”); the same failure reproduces at clean parent `d4ff12d26`. The isolated derez-cleanup candidate fails `size_budget --check` by shipping_lua_logic +1 and tests +13; the full retained worktree is +1 logic, +72 tests, and the protected QA main +3. No commit made. Existing GPGX fixture data has B miss trajectories and A/C miss result frames (A age 63, C age 46), but only hit trajectories for A/C; next step is to capture their ROM miss paths.

### Dec 21 companion visibility milestone

Commit `754be9db7` replaces the weak viewport-change assertion with a normal Scene 19 Ricky hire and a field-viewport pixel comparison: the runtime follower position matches all 455 nontransparent pixels from the kind-11 ROM sprite. The saved capture visibly places Ricky at his follow position in the field, separate from the HUD. CTest #387 passed 1/1 (3.11 s); the walkthrough subset passed 37/37 (211.72 s). The exact candidate passes `tools/size_budget.py --check`; the tests-area cap changed from 239147 to 239246 (+99) for this new pixel coverage. The full retained dirty checkout still reports unrelated overages (shipping Lua logic +1, tests +22, protected QA main +3). Next: add pixel checks after scene change and save/load, then return to the derez cleanup.

Dec 21 companion scene-change follow-up: CTest #387 passes 1/1 and walkthrough CTest passes 37/37 with the directional ROM-sprite check repeated after the real Downtown taxi transition. Exact candidate size check passes at tests 239276 after a +12-line allowance for this additional pixel coverage. The attempted save/load pixel check was removed from this candidate because it failed after Ricky overlapped the leader; it remains open for a ROM-supported, non-overlapping save/load reproduction.

Dec 21 save/load pixel follow-up: the strict kind-11 sprite comparison still fails after a real Downtown transition, pad-driven movement, save/restore, and 60 frames. The post-restore follower and leader coincide; the same collapse was observed at Downtown coordinates (4880,2432). ROM formation code at 0x14508 includes a leader-position fallback when both flank positions are blocked, so this is not yet evidence of a save-data defect. No failing assertion was kept. Exact block status at the ROM-selected location remains unmeasured; the save/load pixel check is open.

Dec 21 derez follow-up: the restored scheduler test passes headless, CTest #381 passes 1/1 (95.60 s), and the isolated two-file candidate passes size check with the tests cap at 239289 (+13 from 239276); logic remains within budget. The combined 65-test walkthrough/matrix run was interrupted before its final summary, so no aggregate pass is claimed.

Dec 21 Matrix item 10 discovery: `matrix_b_projectile_gpgx_trace.tsv` and the Lua loader contain B hit plus two B miss trajectories; `matrix_attack_result_gpgx_trace.tsv` records only the A/B/C result ages, while the C shuriken fixture is hit-only. Replayed the existing GPGX `t_hop1/end.state` with A input for 82 frames; it returned HIT at capture 64, so it supplies no A miss track. No unverified A/C veer data was added. Next: capture controlled A and C miss SAT tracks from the ROM state.

Dec 21 item 10: commit `ae4ada0d0` adds the captured A/C miss veers alongside the already-landed B tracks. Fixture rows cover A ages 17–63 and C ages 17–46 for two seeded directions; the Lua comparison suite passed, deck QA #381 passed 1/1 (5.53 s), and the isolated candidate passed `size_budget.py --check`. Next: recheck the owner-reported combat-music entry race against the port transition lifecycle.
Item 4 follow-up: `FieldSceneRuntime::advance_frame()` calls `service_scene_music_latch()` before its command-overview early returns, without checking `field_matrix_route_active_`. A pending field-song latch could overwrite the Matrix request during the route; this is a source-backed hypothesis, not yet a reproduced fix. Next check: exercise the real field-to-Matrix transition with a pending scene-song request and inspect the ordered music callbacks.

Dec 22 companion save/restore fix: the port compared companion world positions in 1/16-pixel units against tile-coordinate terrain bounds, so valid formation flanks were incorrectly treated as outside and Ricky collapsed onto the leader after restore. The boundary check now shifts each coordinate right four bits before comparing; ROM formation fallback at 0x14508 calls terrain collision for both ±0x6000 flanks and falls back only if both are blocked. Repro before fix: leader/follower both `(4880,4232)` after restore, while both flank probes and map bytes were zero. After fix at +60 frames: leader `(4700,4172)` before/after; Ricky `(4802,3566)` to `(4805,3564)`; both flank probes were unblocked `(4858,4014)` and `(4542,4330)`, with terrain bounds `(12,1904,32,956)`. The independent kind-11 ROM sprite comparison finds 389/503 exact visible pixels at the restore checkpoint and a full sprite match after subsequent pad movement. Focused CTest #387 passed 1/1; walkthrough CTests passed 37/37. Exact candidate size check passes with the tests-area cap raised by 53 lines (239289 to 239342) for this coverage. No local GPGX savestate contains this exact Downtown-with-Ricky route; a direct ROM save/load frame comparison remains open.
The companion fix is committed as `606a48a18`. Checked the 31 local GPGX savestates under `emu/doors`; none is an identified post-Ricky-hire Downtown restore checkpoint. `s3.state` is scene 2 and resumes on the “There is a sudden disturbance up ahead” dialogue, so it is not a direct visual comparison for this save/load case.

Dec 22 Matrix music follow-up: `matrix_music_tests.lua` passed 4/4 and `shadowrun_ghidra_audio_mixer` passed 1/1. Lua entry requests MATRIX then NODE_MENU when traversal settles; the host scene-music latch is serviced before route input each frame. This confirms the normal sequence but does not reproduce the intermittent owner report. Next discriminating check: record mixer events across two consecutive real field-to-Matrix entries.

Dec 22 companion restore pixel review: correction to the `606a48a18` partial-match note—Ricky is at `(4805,3564)`, walk direction 4/frame 3; Freya is at `(4655,3576)` and is drawn in front, covering Ricky's left edge. The uncomposited Ricky match is 389/503; matching Freya's full kind-6 ROM sprite and the complete front-to-back composite gives 503/503 Ricky pixels (164 covered by Freya). Headless companion CTest #387 plus 37 walkthrough tests passed (38/38). A clean-HEAD exact candidate passes size check with the test-area cap moved 198 lines, 239342 to 239540, for the added walk-frame and overlap coverage.
Direct GPGX comparison of the same Downtown, hired-Ricky, save/reload checkpoint remains open: the 31 local states checked earlier contain no identified matching restore state. Do not treat this as ROM verification.

Dec 22 GPGX checkpoint recheck: loaded all 31 `/workspace/shadowrun/emu/doors/*.state` files through the local headless Genesis Plus GX core and read their scene selectors; only scenes 2, 13, and 26 were present. Downtown is scene 0, so none is a valid hired-Ricky Downtown save/reload checkpoint. The direct visual comparison remains open pending that checkpoint.

### Dec 23 Matrix combat-feel completion
GOAL DONE: matrix_combat_feel (Dec 24 review steps 1–3 fixed in 7bcd97e70, 06191e82d, fc2407f05; `matrix_program_animation_tests`, `matrix_ic_scheduler_tests`, `ctest -R matrix` 28/28, and `size_budget --check` pass).
A fixed: ROM miss pose and timing (54f6009c6, a82d0b961, 2a2065cb8).
B fixed: phase-3 input gate (459badff8); other input cases match ROM (2f23de16d, 8951b0a95, b988f0db2, 8fe83c8d8).

Dec 23 route-test baseline check: a clean detached worktree at parent `1107b12c7` built `shadowrun_gameplay_script_menu_route_test`; `ctest -R '^shadowrun_ghidra_gameplay_script_menu_route$'` failed in 2.30 s with 142 assertion failures, but did not segfault. CTest reported `Failed` (not a signal/segfault). This failure is on the exact parent of the MicroTronics icon commit `c580b88e6`.

Dec 24 deck-store item 3: utility-program purchase details now use the ROM's detail rows and storage/price placement; field shop QA passed 1/1 and `shop_route_tests.lua` passed 119/119. `size_budget.py --check` passed. The broader script-runtime QA's Ricky hire-binding failure was already reproduced on the clean parent and precedes shop-definition coverage.

Dec 24 deck-store item 3 detail follow-up: headless GPGX references are saved under `out/walkthrough-qt-ninja/qt_runtime/field-microtronics-deck-upgrade-qa/rom-reference/` (`persona-mpcp-repair.png`, `attack-utility.png`). Commit `3841731b0` places the persona icon at (88,32), stacks MPCP and Repair on rows y=32 and y=40 at x=136 and x=144, starts the cost heading at y=96, and places Price at y=112 inside the window, preserving the original ROM heading spacing. The Attack program icon crop at (40,24), 24x16, matches the GPGX reference at 0/384 differing RGB pixels; `Attack Utility` footer bounds are (113,144)-(166,159). The GPGX persona reference state was already at MPCP capacity, so it did not show a live rating quote; the focused port QA pins the quote rows and placement and verifies the quote is absent from the tab strip. CTest #306 passed 1/1; `python3 tools/size_budget.py --check` passed.

Dec 24 clip drop: `paint_field_scene_entities` in `field_scene_runtime.cpp` still maps clip pickups to the generated 12x12 gray “C” marker, while the ROM descriptor at 0x5F82 selects tile 0x07F8, offsets (-4,-5), and palette line 2. The bytes at ROM 0x7381A provide the start of that tile data, but I have not verified the complete decoded sprite and live palette against a killed-enemy frame. The available `/tmp/clip-rom-seeded.png` is a GPGX frame after manually seeding the pickup record, not after a production kill, so it cannot close the requested independent kill/drop pixel comparison; that production capture and a verified palette-line-2 decode are the exact blockers to replacing the marker safely.

### user_bugs_ui_visuals completion
1. Skipped per owner order; no change made.
2. MicroTronics upgrade icons and ROM CRAM line 1 colors fixed in `46966664f`; regenerated icon palette test and focused shop QA passed.
3. Utility and persona rating detail layouts fixed in `1cc0dc0af` and `3841731b0`; focused shop QA passed and the Attack Utility crop matched GPGX at 0/384 changed pixels.
4. Dropped clips now use the ROM sprite in `3ed7e9572`, with corrected ROM gray palette/transparency in `40cebc39e`; the sprite-data and field-render checks passed.
5. Dropped medkits use the ROM pickup sprite in `73053ffd4`; focused field QA passed.
6. Joshua's medkit-use portrait position fixed in `32989837c`; focused field QA passed.
7. Runner contact portraits, including Phantom and the Hollywood guard resource, fixed in `46ffd031a` and `0ed72b5d2`; the GPGX portrait comparison passed.
8. Vid-Phone title underline matches the ROM strip in `38719bdca`; its 96x8 crop matched GPGX exactly.
9. Pocket Secretary lower-bezel lights already match ROM animation; the port QA and `submenu_tests.lua` passed, with successive changing-light captures recorded above.
GOAL DONE: user_bugs_ui_visuals

### Dec 27 companions_visible
P1: door return previously synchronized a newly active companion from the saved slot coordinates before Lua could apply the `newly_initialized` formation placement. The return now preserves that initialization signal; existing active companions still receive the saved doorway positions. `party_companions_tests.lua` passed 36/36, and the headless building-exit sweep plus rendered companion QA passed 2/2.
The rebuilt walkthrough/beat/save/fixture/matrix gate on `30f568db6` finished 123/125. #159 (`shadowrun_beat_w8_tomb_antechamber_entry`) and #160 (`shadowrun_beat_w8_tomb_live_outro`) fail at the Scene-55 arrival chain; #160 reports `dialogue text alias is missing`. Both failures reproduced before the P1 source change on this same base, so they are not regressions from P1. P2 and P3 were open at that checkpoint; see the completion record below.

P2 (`7b02d440c`): the Start/status menu now redraws its left portrait from the selected party member; CTest #390 and neighboring command-menu checks passed. P3: dismissing a runner now clears its active bits, equipped item, name, portrait family, and cached companion/refresh state. The stale active bit had made the recruiter treat the primary slot as occupied, sending a rehire to the secondary slot. The roster regression verifies that the dismissed slot is visually inactive and reused on rehire; headless CTests #390, #400 and #461 passed, and `python3 tools/size_budget.py --check` passed.
GOAL DONE: companions_visible

### shops_drops_karma_1227 completion
S4: The Ares production shop QA passed (#442) and verifies an equipped weapon sale clears the loaded rounds and HUD; the inventory conversion test passed (#456). ROM flow at 0x1260E-0x12612 reads and clears the loaded-magazine field, and 0x12798 clears it when the equipped weapon is sold. A replacement gun equipped with zero carried fill therefore displays zero. Reserve clips are separate: when present, the empty-magazine action path reloads one clip into the selected weapon's capacity; without reserve clips, the magazine stays empty. The broader player-action CTest (#185) currently stops earlier at its existing no-other-runner C-input assertion, before its later reload scenario, so that test is not claimed as a pass.
D1: The real clip pickup image is loaded from `field.entities.pickup.clips` and selected for clip-kind world pickups; the Lua death-drop/pickup path adds the returned clip count to the runner. `death_drops_tests.lua` passed 1717/1717, field clips QA (#378) passed, and bitmap alpha loading (#466) passed. Sprite integration is in 3ed7e9572 with palette/transparency correction in 40cebc39e; drop and pickup rules are in ef22dad7c.
D2: party Karma now saturates at 255 (141c15b9b); Ito, W8 and Mako walkthrough checks are exact in f4fbcf29d and 8572376e1. Focused walkthrough tests passed per the Dec 29 11:27 supervisor checkpoint.
GOAL DONE: shops_drops_karma_1227

Dec 29 pickup sprites: `6a85914f2` adds the ROM nuyen sprite and `fd569b057` adds the ROM Gargoyle Horn sprite while omitting the blank pelt drop. `death_drops_tests.lua` passed 1717/1717, covering nuyen wallet addition, clip addition, and successful special horn/pelt collection results; field pickup processing sets the corresponding group-item flags. Headless `shadowrun_ghidra_conversion_qt_field_clips_qa` passed 1/1. `python3 tools/size_budget.py --check` passed.
GOAL DONE: pickup_sprites_1229

### Dec 29 weapon_ammo_s4_1229
ROM evidence: purchase dispatch at 0x5794E reaches the item/companion write at 0x57A2E and does not write loaded rounds; equipped-weapon sale at 0x1275C clears loaded rounds; equip at 0x1219C–0x12292 and 0x125FA converts loaded rounds by magazine-capacity percentage; the 0x36FC HUD displays loaded rounds, while reserve clips remain separate at +0x4F. The focused `weapon_ammo_s4_tests.lua` directly seeds the post-sale/post-purchase state and sends A through the production ItemAction screen into the Lua equip rule: replacement Model 101T with 3 reserve clips is 0/12 rounds (HUD 00), clips 3; with no reserve it is 0/12 (HUD 00), clips 0; switching Streetline 3/6 to Model 101T gives 6/12 (HUD 06), then back to Streetline gives 3/6 (HUD 03), with 2 reserve clips unchanged. Headless field shop QA #442 passed 1/1 and verifies the actual equipped sale clears loaded rounds and HUD. The Lua regression passed 4/4, `menu_tests.lua` 63/63, `submenu_tests.lua` 276/276, `shop_route_tests.lua` 142/142; the tests area budget increased exactly 73 lines for this 73-line regression, and `size_budget.py --check` passed. No gameplay mismatch was found, so no production code changed.
GOAL DONE: weapon_ammo_s4_1229

### Dec 29 audio_building_followup_1229
B1: production-path abandoned-building entry QA #215 passed 1/1 on this head; its existing route checks the empty-building dialogue and encounter spawn cases. Hospital row 0 remains unresolved: CTest #302 reported amount 0 / expected 500, but the selector stayed open at cursor 0 with no confirmation and no pending transaction. Repeating after 48 neutral frames still gave no confirmation (fade reached 0); this does not establish a bad production price. The QA input hunk was restored. A2: CTest #476 passed with the field track and persistent field SFX held at exact zero PCM, a newly started shop SFX audible during the hold, then field PCM audible after unpause; field audio QA #195 also passed 1/1. The mixer has no separate automatic outdoor-ambience loop; the hold applies to all SFX active at shop entry while allowing new menu sounds through.
