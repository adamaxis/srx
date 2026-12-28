package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
-- Deception 0x1A030 / Relocate 0x1A0C4; opposition uses Evasion (+9), not Masking.
local E, MatrixRules, MatrixSession = require("enums"), require("menu.rules.matrix"), require("menu.matrix_session")
local MatrixNodeAction, MatrixPrograms = require("menu.screens.matrix_node_action"), require("menu.rules.matrix_programs")
local MatrixCombat, DeckRules, IcScheduler = require("menu.rules.matrix_combat"), require("menu.rules.deck"), require("menu.rules.matrix_ic_scheduler")
local MatrixIcVisualFacts = require("data.matrix_ic_visuals")
-- System 0 CPU node 4: ROM combo 14, Killer at Active alert, reaction 15.
local function fixture(program, rolls, node_id, analysis_level)
    local record = {
        mpcp = 6,
        hardening = 2,
        response = 1,
        persona_condition = 10,
        persona = { [0] = 1, [1] = 7, [2] = 2, [3] = 1 },
        ratings = { [program] = 5 },
        active = { [0] = program },
    }
    local slots = { [0] = { status = DeckRules.READY, phase = 1 } }
    local party = {
        [0] = {
            attributes = { quickness = 6, intelligence = 6 },
            skills = { computer = 6 },
            physical = 10,
            karma = 0,
        },
    }
    local world = { karma_counter = 0, passive_ic_counter = 0 }
    local calls = {}
    local function k(v)
        return function()
            return v
        end
    end
    local game = setmetatable({
        source_random_bound = k(9),
        matrix_alert_random_bound = k(9),
        deck_record = k(record),
        deck_slots = k(slots),
        party = k(party),
        active_slot = k(0),
        matrix_world_state = k(world),
        commit_matrix_world_state = function(u)
            for key, value in pairs(u) do
                world[key] = value
            end
        end,
        roll_successes = function(_, target)
            calls[#calls + 1] = target
            return rolls[#calls] or 0
        end,
    }, {
        __index = function()
            return function()
                return nil
            end
        end,
    })
    local _, state = MatrixSession.begin(0, nil, node_id or 4, nil, false, analysis_level == nil and 4 or analysis_level)
    state.alert = MatrixRules.ACTIVE
    local screen, ctx = MatrixNodeAction.new({ matrix_state = state }), { game = game, redraw = function() end }
    MatrixNodeAction.enter(screen, ctx)
    screen.traversal_view = true
    return screen, state, ctx, slots, calls
end
local screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 4, 0 })
assert(MatrixSession.current_node_has_live_ic(state), "Killer is live before Deception")
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(#calls == 2 and calls[2] == 7, "Deception opposes the IC with Evasion 7")
for _ = 1, MatrixPrograms.DECEPTION_FRAMES - 1 do MatrixNodeAction.input(screen, 0, ctx) end
assert(slots[0].phase == E.MatrixProgramStatus.MASKING and state.nodes[4].ic_condition > 0 and screen.active_program_status_label == MatrixSession.program_status_label(E.MatrixProgramStatus.MASKING), "Deception holds Masking for 106 frames")
local out = MatrixNodeAction.input(screen, 0, ctx)
assert(state.nodes[4].ic_condition == 0 and slots[0].phase == 6 and not MatrixSession.current_node_has_live_ic(state) and not (out and out.transition == E.MenuTransition.EXIT) and not (state.ic_scheduler and state.ic_scheduler.combat_started), "a Deception success crashes the IC, keeps the decker in, and arms nothing (no 0x1B706)")
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 2, 2, 3, 0 })
MatrixNodeAction.input(screen, E.Pad.B, ctx)
for _ = 1, MatrixPrograms.DECEPTION_FRAMES do MatrixNodeAction.input(screen, 0, ctx) end
assert(slots[0].phase == 10 and state.nodes[4].ic_condition > 0, "blocked Deception")
MatrixNodeAction.input(screen, E.Pad.C, ctx)
assert(#calls == 4 and slots[0].phase == E.MatrixProgramStatus.MASKING, "Deception retries")
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, {})
state.ic_scheduler = IcScheduler.new()
state.ic_scheduler.node_id = state.current_node
IcScheduler.start_encounter(state.ic_scheduler)
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(#calls == 0 and slots[0].phase == 11, "Deception is refused once the IC is engaged")
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 0 })
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(slots[0].phase == 7 and ctx.game.deck_record().active[0] == MatrixPrograms.P.DECEPTION and state.ic_scheduler.combat_started, "a failed Deception fails, stays loaded, arms")
-- 0x1A396: zero-hit 0x56268 after failed Deception starts no attack.
local phases = {}
for _ = 1, 260 do
    MatrixNodeAction.input(screen, 0, ctx)
    phases[state.ic_scheduler.action_phase] = true
end
assert(#calls == 2 and not state.ic_scheduler.pending_attack and not phases[E.MatrixIcActionPhase.IC_FLASH], "a zero-hit Killer turn rolls once and plays no attack")
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.RELOCATE, {})
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(#calls == 0 and slots[0].phase == 12 and not state.ic_scheduler.combat_started, "Relocate has no effect on Killer IC and does not arm it")
screen, state, ctx, slots, calls = fixture(MatrixCombat.PROGRAM.ATTACK, { 3, 0 })
MatrixNodeAction.input(screen, E.Pad.A, ctx)
for _ = 1, 63 do MatrixNodeAction.input(screen, 0, ctx) end
assert(calls[2] == 7, "Attack opposes the IC with Evasion, not Masking")
-- A live IC stays hidden through bypass; the beaten node retains knowledge and re-enters in colour.
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 4, 0 }, 1, E.MatrixNodeKnowledge.UNKNOWN)
local original_condition = state.nodes[1].ic_condition
local view, hidden = MatrixSession.traversal_view(state), false
hidden = view.palette_theme == 0 and view.ice_label == " Ice Unknown  "
MatrixNodeAction.input(screen, E.Pad.A, ctx)
for _ = 1, MatrixPrograms.DECEPTION_FRAMES - 1 do
    MatrixNodeAction.input(screen, 0, ctx)
    view = MatrixSession.traversal_view(state)
    hidden = hidden and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.UNKNOWN and view.palette_theme == 0 and view.ice_label == " Ice Unknown  "
end
assert(hidden, "live IC stays grey and unknown throughout the bypass")
MatrixNodeAction.input(screen, 0, ctx)
-- Bypass omits the explosion but follows the ROM's dive, scanline sweep, and wipe.
assert(state.ic_exit and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.UNKNOWN, "bypass waits to reveal knowledge until node-menu entry")
for _ = 1, 95 do
    MatrixNodeAction.input(screen, 0, ctx)
    assert(state.ic_exit and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.UNKNOWN, "bypass holds knowledge through the 95-frame derez")
end
for _ = 96, MatrixIcVisualFacts.win_derez.dive_frames do
    MatrixNodeAction.input(screen, 0, ctx)
    assert(state.ic_exit and MatrixSession.traversal_view(state).ic_exit_phase == E.MatrixIcExitPhase.DIVE, "bypass keeps the node in combat through the ROM dive")
end
for frame = 0, MatrixIcVisualFacts.win_derez.wipe_frames - 1 do
    MatrixNodeAction.input(screen, 0, ctx)
    local view = MatrixSession.traversal_view(state)
    assert(state.ic_exit and view.ic_exit_phase == E.MatrixIcExitPhase.WIPE and view.ic_exit_frame == frame and view.display_black, "bypass ROM wipe frame " .. frame)
end
MatrixNodeAction.input(screen, 0, ctx)
assert(state.nodes[1].ic_condition == 0 and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.FULL, "bypass node-menu entry grants full knowledge")
assert(MatrixSession.select_node_action(state, "leave_node") and MatrixSession.commit_node_selection(state) and state.current_node == 2, "leave the beaten node in the same system")
assert(MatrixSession.select_node_action(state, "leave_node") and MatrixSession.step_link(state, true) and MatrixSession.commit_node_selection(state) and state.current_node == 1, "return to the beaten node")
state.attempts = 3
MatrixNodeAction.enter(screen, ctx)
view = MatrixSession.traversal_view(state)
assert(screen.world_entry_pending and state.attempts == 0 and view.palette_theme == state.nodes[1].colour and not MatrixSession.current_node_has_live_ic(state), "ROM node entry clears alert attempts before rebuilding its coloured no-IC menu")
while screen.world_entry_pending do MatrixNodeAction.input(screen, 0, ctx) end
MatrixNodeAction.input(screen, 0, ctx)
assert(screen.matrix_traversal_view == nil and #screen.labels > 0, "beaten re-entry settles into the node menu")
MatrixSession.finish(state)
local fresh, fresh_state = MatrixSession.begin(0, nil, 1, nil, false, nil, state.map_knowledge)
assert(fresh and fresh_state.nodes[1].ic_condition == original_condition, "fresh system entry reloads the source IC condition")
MatrixSession.finish(fresh_state)
screen, state, ctx, slots, calls = fixture(MatrixCombat.PROGRAM.ATTACK, { 4, 0 }, 4, E.MatrixNodeKnowledge.UNKNOWN)
state.nodes[4].ic_condition = 4
MatrixNodeAction.input(screen, E.Pad.A, ctx)
for _ = 1, 63 do MatrixNodeAction.input(screen, 0, ctx) end
-- ROM 0x1A824/0x1AED8/0x1D280: 46-frame explosion, 95-frame derez (scanlines 81..175), then node menu.
-- In-flight projectile setup: its impact would fall on crash+9, when ROM 0x1A824 cancels it.
state.ic_scheduler.pending_attack = {
    game = ctx.game,
    record = ctx.game.deck_record(),
    slots = slots,
    party = ctx.game.party(),
    runner = ctx.game.party()[0],
    node = state.nodes[4],
    world = ctx.game.matrix_world_state(),
    hits = 4,
    deck = { persona = 10, mpcp = 6, response = 1, hardening = 2 },
    decker = { d81c = 6, computer = 6, physical = 10 },
    action_state = {
        mode = 0,
        alert = state.alert,
        shield = 0,
        smoke = 0,
        mirrors = 0,
        karma_counter = 0,
    },
}
state.ic_scheduler.action_phase = E.MatrixIcActionPhase.PROJECTILE
state.ic_scheduler.action_frames_remaining = 9
state.ic_scheduler.action_phase_frame = 0
local scanline_frames = MatrixIcVisualFacts.win_derez.last_scanline - MatrixIcVisualFacts.win_derez.first_scanline + 1
local dive_end_frame = MatrixIcVisualFacts.crash_frames + MatrixIcVisualFacts.win_derez.dive_frames
local wipe_start_frame = dive_end_frame + 1
local menu_frame = wipe_start_frame + MatrixIcVisualFacts.win_derez.wipe_frames
for frame = 0, menu_frame - 1 do
    local view = MatrixSession.traversal_view(state)
    if frame == 8 then assert(state.ic_scheduler.pending_attack, "an IC projectile can continue until the impact burst ends") elseif frame == 9 then assert(not state.ic_scheduler.pending_attack and not state.ic_scheduler.combat_started and ctx.game.deck_record().persona_condition == 10, "the ROM crash handoff cancels an in-flight IC attack before its late impact") end
    assert(state.ic_exit and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.UNKNOWN and #screen.labels == 0, "crash cannot reveal the node menu early")
    if frame > 0 and frame <= 9 then assert(view.ic_visible and view.ic_asset_mode == E.MatrixWorldEffectMode.MODE_02 and view.ic_asset_frame >= 0, "crash retains the last live IC descriptor until the ROM explosion upload") end
    if frame > 0 and frame <= 46 then assert(view.ic_exit_phase == E.MatrixIcExitPhase.EXPLOSION and view.ic_exit_frame == frame, "crash explosion lasts exactly 46 frames")
    elseif frame >= 47 and frame < wipe_start_frame then
        local dive_frame = frame - MatrixIcVisualFacts.crash_frames - 1
        local scanline = MatrixIcVisualFacts.win_derez.first_scanline + math.min(dive_frame, scanline_frames - 1)
        assert(view.ic_exit_phase == E.MatrixIcExitPhase.DIVE and view.ic_exit_frame == dive_frame and view.persona_pose == E.MatrixPersonaPose.DIVE and view.persona_derez_scanline == scanline and not view.display_black, "crash keeps the ROM dive through frame " .. dive_frame)
    elseif frame >= wipe_start_frame then
        assert(view.ic_exit_phase == E.MatrixIcExitPhase.WIPE and view.ic_exit_frame == frame - wipe_start_frame and view.display_black, "crash uses the ROM node-menu wipe frame " .. frame - wipe_start_frame)
    end
    MatrixNodeAction.input(screen, 0, ctx)
end
assert(state.nodes[4].ic_condition == 0 and MatrixSession.current_node_analysis_level(state) == E.MatrixNodeKnowledge.FULL, "Attack crash grants knowledge at result resolution")
assert(not state.ic_exit and not screen.matrix_traversal_view and #screen.labels > 0, "crash opens the node menu on the ROM frame after the wipe")
local _, no_ic = MatrixSession.begin(0, nil, 0)
local no_ic_screen = MatrixNodeAction.new({ matrix_state = no_ic, traversal_view = true })
assert(MatrixSession.current_node_analysis_level(no_ic) == E.MatrixNodeKnowledge.FULL, "no-IC entry starts with full knowledge")
MatrixNodeAction.enter(no_ic_screen, ctx)
assert(no_ic_screen.world_entry_pending and not MatrixSession.current_node_has_live_ic(no_ic), "ROM no-IC node enters through the production path without a fight")
while no_ic_screen.world_entry_pending do MatrixNodeAction.input(no_ic_screen, 0, ctx) end
assert(not MatrixSession.current_node_has_live_ic(no_ic) and no_ic_screen.matrix_traversal_view and no_ic.world_entry.phase == "settled" and not no_ic_screen.matrix_traversal_view.ic_visible, "no-IC entry settles to the node view without IC combat")
MatrixSession.finish(no_ic)
-- Defensive programs activate at their rating (ROM 0x19C6C/0x1C1C0/0x1B7EC).
for program, defense in pairs(MatrixPrograms.DEFENSES) do
    if program ~= MatrixPrograms.P.REBOUND then
        -- Rebound rolls for its charges and is tested separately below.
        screen, state, ctx, slots, calls = fixture(program, {})
        MatrixNodeAction.input(screen, E.Pad.A, ctx)
        local owner = defense == "shield" and state.ic_scheduler or state
        assert(owner[defense] == 5 and slots[0].phase == E.MatrixProgramStatus.RUNNING,
            defense .. " did not activate")
        if defense == "shield" then
            ctx.game.deck_record().active[0] = -1
            MatrixNodeAction.input(screen, 0, ctx)
        else
            for _ = 1, 241 * 5 do MatrixNodeAction.input(screen, 0, ctx) end
        end
        assert(owner[defense] == 0 and ctx.game.deck_record().active[0] == -1,
            defense .. " did not clear")
    end
end

-- Rebound 0x1B8BC / 0x56658: charges are the activation successes.
for _, case in ipairs({
    { charges = 4, hits = 3, remaining = 3, reflected = true },
    { charges = 3, hits = 3, remaining = 0, reflected = true },
    { charges = 2, hits = 3, remaining = 0, reflected = false },
}) do
    screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.REBOUND, { case.charges, case.hits, 0 })
    local node = MatrixSession.current_node(state)
    local condition = node.ic_condition
    MatrixNodeAction.input(screen, E.Pad.A, ctx)
    assert(state.rebound == case.charges and slots[0].phase == E.MatrixProgramStatus.RUNNING
        and state.ic_scheduler.combat_started, "Rebound activates with its rolled charges and engages the IC")
    local reflected = false
    local reflected_frames = 0
    local resolved = false
    for _ = 1, 600 do
        MatrixNodeAction.input(screen, 0, ctx)
        if state.ic_scheduler.reflecting then
            reflected = true
            reflected_frames = reflected_frames + 1
            local view = MatrixSession.traversal_view(state)
            if state.ic_scheduler.action_phase_frame == 0 then
                assert(state.ic_scheduler.action_frames_remaining == E.MatrixIcPhaseFrames.REFLECT,
                    "Rebound starts its 30-frame ROM reflection phase")
            end
            assert(view.ic_attack_effect_frame ~= nil and view.ic_attack_effect_frame >= 0,
                "reflected projectile is visible")
        end
        if #calls >= 2 and not state.ic_scheduler.pending_attack then
            resolved = true
            break
        end
    end
    assert(resolved and reflected == case.reflected and
           reflected_frames == (case.reflected and E.MatrixIcPhaseFrames.REFLECT or 0),
           "Rebound interception result matches its ROM reflection duration")
    assert(state.rebound == case.remaining, "Rebound charges after interception")
    local loaded = ctx.game.deck_record().active[0] == MatrixPrograms.P.REBOUND
    assert(loaded == (case.remaining > 0), "exhausted Rebound unloads")
    if case.reflected then
        assert(ctx.game.deck_record().persona_condition == 10, "reflected attack does not damage the decker")
        assert(node.ic_condition == math.max(0, condition - (case.hits >> 1)), "IC takes half the reflected hits")
    else
        assert(ctx.game.deck_record().persona_condition == 9, "overwhelmed Rebound lets the IC attack land")
        assert(node.ic_condition == condition, "failed reflection does not damage the IC")
    end
end
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.REBOUND, { 0 })
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert((state.rebound or 0) == 0 and ctx.game.deck_record().active[0] == -1
    and state.ic_scheduler.combat_started, "failed Rebound activation unloads the program and engages the IC")

print("matrix_bypass_program_tests: Deception/Relocate, Attack crash, no-IC entry, and knowledge rules pass")
