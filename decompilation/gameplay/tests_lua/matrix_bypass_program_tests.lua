package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
-- Deception 0x1A030 / Relocate 0x1A0C4; opposition uses Evasion (+9), not Masking.
local E, MatrixRules, MatrixSession = require("enums"), require("menu.rules.matrix"), require("menu.matrix_session")
local MatrixNodeAction, MatrixPrograms = require("menu.screens.matrix_node_action"), require("menu.rules.matrix_programs")
local MatrixCombat, DeckRules, IcScheduler = require("menu.rules.matrix_combat"), require("menu.rules.deck"), require("menu.rules.matrix_ic_scheduler")
-- System 0 CPU node 4: ROM combo 14, Killer at Active alert, reaction 15.
local function fixture(program, rolls, node_id, analysis_level)
    local record = { mpcp = 6, hardening = 2, response = 1, persona_condition = 10, persona = { [0] = 1, [1] = 7, [2] = 2, [3] = 1 }, ratings = { [program] = 5 }, active = { [0] = program } }
    local slots, party = { [0] = { status = DeckRules.READY, phase = 1 } }, { [0] = { attributes = { quickness = 6, intelligence = 6 }, skills = { computer = 6 }, physical = 10, karma = 0 } }
    local world, calls = { karma_counter = 0, passive_ic_counter = 0 }, {}
    local function k(v) return function() return v end end
    local game = setmetatable({
        source_random_bound = k(9), matrix_alert_random_bound = k(9), deck_record = k(record), deck_slots = k(slots), party = k(party), active_slot = k(0), matrix_world_state = k(world),
        commit_matrix_world_state = function(u) for key, value in pairs(u) do world[key] = value end end,
        roll_successes = function(_, target) calls[#calls + 1] = target; return rolls[#calls] or 0 end,
    }, { __index = function() return function() return nil end end })
    local _, state = MatrixSession.begin(0, nil, node_id or 4, nil, false, analysis_level == nil and 4 or analysis_level); state.alert = MatrixRules.ACTIVE
    local screen, ctx = MatrixNodeAction.new({ matrix_state = state }), { game = game, redraw = function() end }; MatrixNodeAction.enter(screen, ctx); screen.traversal_view = true
    return screen, state, ctx, slots, calls
end
-- Decker 4 vs IC 0: both rolls on press; Masking lasts until call 107 crashes Killer (0x1A09C).
local screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 4, 0 })
assert(MatrixSession.current_node_has_live_ic(state), "Killer is live before Deception")
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(#calls == 2 and calls[2] == 7, "Deception opposes the IC with Evasion 7")
for _ = 1, MatrixPrograms.DECEPTION_FRAMES - 1 do MatrixNodeAction.input(screen, 0, ctx) end
assert(slots[0].phase == E.MatrixProgramStatus.MASKING and state.nodes[4].ic_condition > 0 and screen.active_program_status_label == MatrixSession.program_status_label(E.MatrixProgramStatus.MASKING), "Deception holds Masking for 106 frames")
local out = MatrixNodeAction.input(screen, 0, ctx); assert(state.nodes[4].ic_condition == 0 and slots[0].phase == 6 and not MatrixSession.current_node_has_live_ic(state) and not (out and out.transition == E.MenuTransition.EXIT) and not (state.ic_scheduler and state.ic_scheduler.combat_started), "a Deception success crashes the IC, keeps the decker in, and arms nothing (no 0x1B706)")
-- A tie (net 0) is blocked (10) and still unarmed, so Deception may run again.
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 2, 2, 3, 0 })
MatrixNodeAction.input(screen, E.Pad.B, ctx); for _ = 1, MatrixPrograms.DECEPTION_FRAMES do MatrixNodeAction.input(screen, 0, ctx) end
assert(slots[0].phase == 10 and state.nodes[4].ic_condition > 0, "blocked Deception")
MatrixNodeAction.input(screen, E.Pad.C, ctx)
assert(#calls == 4 and slots[0].phase == E.MatrixProgramStatus.MASKING, "Deception retries")
-- Once the encounter is armed Deception is refused (11) without rolling.
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, {})
state.ic_scheduler = IcScheduler.new(); state.ic_scheduler.node_id = state.current_node
IcScheduler.program_result(state.ic_scheduler); MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(#calls == 0 and slots[0].phase == 11, "Deception is refused once the IC is engaged")
-- No decker successes posts Failure (0x19B34), keeps the program and arms the IC.
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 0 })
local record = ctx.game.deck_record(); MatrixNodeAction.input(screen, E.Pad.A, ctx); assert(slots[0].phase == 7 and record.active[0] == MatrixPrograms.P.DECEPTION and state.ic_scheduler.combat_started, "a failed Deception fails, stays loaded, arms")
-- 0x1A396: zero-hit 0x56268 after failed Deception starts no attack.
local phases = {}
for _ = 1, 260 do MatrixNodeAction.input(screen, 0, ctx); phases[state.ic_scheduler.action_phase] = true end
assert(#calls == 2 and not state.ic_scheduler.pending_attack and not phases[E.MatrixIcActionPhase.IC_FLASH], "a zero-hit Killer turn rolls once and plays no attack")
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.RELOCATE, {})
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(#calls == 0 and slots[0].phase == 12 and not state.ic_scheduler.combat_started, "Relocate has no effect on Killer IC and does not arm it")
-- Attack resolves at fire frame 63 with the same Evasion target.
screen, state, ctx, slots, calls = fixture(MatrixCombat.PROGRAM.ATTACK, { 3, 0 })
MatrixNodeAction.input(screen, E.Pad.A, ctx); for _ = 1, 63 do MatrixNodeAction.input(screen, 0, ctx) end
assert(calls[2] == 7, "Attack opposes the IC with Evasion, not Masking")
-- A live IC stays hidden through bypass; the beaten node retains knowledge and re-enters in colour.
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 4, 0 }, 1, E.MatrixNodeKnowledge.UNKNOWN)
local original_condition = state.nodes[1].ic_condition; local view, hidden = MatrixSession.traversal_view(state), false
hidden = view.palette_theme == 0 and view.ice_label == " Ice Unknown  "
MatrixNodeAction.input(screen, E.Pad.A, ctx)
for _ = 1, MatrixPrograms.DECEPTION_FRAMES - 1 do
    MatrixNodeAction.input(screen, 0, ctx); view = MatrixSession.traversal_view(state)
    hidden = hidden and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.UNKNOWN and view.palette_theme == 0 and view.ice_label == " Ice Unknown  "
end
assert(hidden, "live IC stays grey and unknown throughout the bypass")
MatrixNodeAction.input(screen, 0, ctx)
assert(state.nodes[1].ic_condition == 0 and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.FULL, "bypass node-menu entry grants full knowledge")
assert(MatrixSession.select_node_action(state, "leave_node") and MatrixSession.commit_node_selection(state) and state.current_node == 2, "leave the beaten node in the same system")
assert(MatrixSession.select_node_action(state, "leave_node") and MatrixSession.step_link(state, true) and MatrixSession.commit_node_selection(state) and state.current_node == 1, "return to the beaten node")
MatrixNodeAction.enter(screen, ctx); view = MatrixSession.traversal_view(state)
assert(screen.world_entry_pending and view.palette_theme == state.nodes[1].colour and not MatrixSession.current_node_has_live_ic(state), "beaten node is coloured and has no IC at the first re-entry frame")
while screen.world_entry_pending do MatrixNodeAction.input(screen, 0, ctx) end
MatrixNodeAction.input(screen, 0, ctx)
assert(screen.matrix_traversal_view == nil and #screen.labels > 0, "beaten re-entry settles into the node menu")
MatrixSession.finish(state); local fresh, fresh_state = MatrixSession.begin(0, nil, 1, nil, false, nil, state.map_knowledge)
assert(fresh and fresh_state.nodes[1].ic_condition == original_condition, "fresh system entry reloads the source IC condition")
MatrixSession.finish(fresh_state); screen, state, ctx, slots, calls = fixture(MatrixCombat.PROGRAM.ATTACK, { 4, 0 }, 4, E.MatrixNodeKnowledge.UNKNOWN)
state.nodes[4].ic_condition = 4; MatrixNodeAction.input(screen, E.Pad.A, ctx); for _ = 1, 63 do MatrixNodeAction.input(screen, 0, ctx) end
assert(state.nodes[4].ic_condition == 0 and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.FULL, "Attack crash grants knowledge at result resolution")
local _, no_ic = MatrixSession.begin(0, nil, 0); assert(MatrixSession.current_node_analysis_level(no_ic) == E.MatrixNodeKnowledge.FULL, "no-IC entry starts with full knowledge")
MatrixSession.finish(no_ic); print("matrix_bypass_program_tests: Deception/Relocate, Attack crash, and knowledge rules pass")
