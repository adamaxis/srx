package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local MatrixSession = require("menu.matrix_session")
local MatrixNodeAction = require("menu.screens.matrix_node_action")
local DeckRules = require("menu.rules.deck")
local MatrixPrograms = require("menu.rules.matrix_programs")

local record = {
    mpcp = 6,
    hardening = 2,
    response = 1,
    persona_condition = 10,
    persona = { [0] = 4, [1] = 7, [2] = 4, [3] = 4 },
    ratings = { [0] = 5, [3] = 5 },
    active = { [0] = MatrixPrograms.P.ATTACK, [1] = MatrixPrograms.P.REBOUND },
}
local slots = {
    [0] = { status = DeckRules.READY, phase = 1 },
    [1] = { status = DeckRules.READY, phase = 1 },
}
local party = {
    [0] = {
        attributes = { quickness = 6, intelligence = 6 },
        skills = { computer = 6 },
        physical = 10,
        karma = 0,
    },
}
local world = { karma_counter = 0, passive_ic_counter = 0 }
local rolls = {}
local roll_count = 0
local game = setmetatable({
    source_random_bound = function() return 0 end,
    matrix_alert_random_bound = function() return 0 end,
    deck_record = function() return record end,
    deck_slots = function() return slots end,
    deck_commit = function() end,
    party = function() return party end,
    active_slot = function() return 0 end,
    commit_party = function() end,
    matrix_world_state = function() return world end,
    commit_matrix_world_state = function(update)
        for key, value in pairs(update) do world[key] = value end
    end,
    roll_successes = function()
        roll_count = roll_count + 1
        return rolls[roll_count] or 6
    end,
}, {
    __index = function()
        return function() return nil end
    end,
})
local function enter_matrix_node(system, node, analysis, settle_limit)
    local ok, node_state = MatrixSession.begin(system, nil, node, nil,
        false, analysis)
    local node_screen = MatrixNodeAction.new({ matrix_state = node_state,
        traversal_view = true })
    local node_context = { game = game, redraw = function() end }
    MatrixNodeAction.enter(node_screen, node_context)
    for _ = 1, settle_limit or 0 do
        if not node_screen.world_entry_pending then break end
        MatrixNodeAction.input(node_screen, 0, node_context)
    end
    return ok, node_state, node_screen, node_context
end
local started, state, screen, context = enter_matrix_node(0, 0, 4)
assert(started and state, "start a fresh production Matrix session")

local function frame(buttons)
    MatrixNodeAction.input(screen, buttons or 0, context)
    if screen.world_entry_pending and state.ic_visual
        and MatrixSession.current_node_has_live_ic(state) then
        local view = MatrixSession.traversal_view(state)
        if state.realtime_frame < state.ic_visual.arrived_at then
            assert(not view.ic_visible, "IC stays hidden before node arrival")
        elseif state.realtime_frame == state.ic_visual.arrived_at then
            assert(view.ic_visible, "IC appears on the ROM arrival frame")
        end
    end
    assert(state.phase == "node" or state.phase == "link_select"
        or state.phase == "goto", "combat remains in the Matrix route")
    if state.ic_scheduler and state.ic_scheduler.combat_started or state.ic_exit then
        assert(screen.matrix_traversal_view and #screen.labels == 0,
            "combat and IC death stay on the traversal screen")
    end
end
local function wait_until(predicate, limit, message)
    for _ = 1, limit do
        if predicate() then return end
        frame(0)
    end
    assert(predicate(), message)
end

wait_until(function()
    return not screen.world_entry_pending and not screen.arrival_view_frames
end, 700, "starting node settles")
frame(E.Pad.A)
assert(state.phase == "link_select", "Enter System opens the node map")
frame(E.Pad.C)
assert(state.current_node == 4 and screen.world_entry_pending,
    "Go To Node starts the production CPU approach")
wait_until(function()
    return not screen.world_entry_pending and not screen.arrival_view_frames
end, 700, "CPU approach settles")
assert(state.world_entry.phase == "settled"
    and MatrixSession.traversal_view(state).ic_visible,
    "live IC appears when the CPU node arrives")

frame(E.Pad.A)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do frame(0) end
assert(state.nodes[4].ic_condition == 10 and state.ic_scheduler.combat_started,
    "player miss keeps combat active")
rolls[4], rolls[5], rolls[6], rolls[7] = 6, 0, 6, 0
wait_until(function()
    return (state.ic_scheduler.actions_started or 0) >= 2
        and state.ic_scheduler.last_action_kind == "passive"
        and state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IDLE
end, 2000, "Barrier probe completes before the active ICE turn: alert "
    .. tostring(state.alert) .. ", actions "
    .. tostring(state.ic_scheduler.actions_started))
frame(E.Pad.A)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do frame(0) end
assert(state.nodes[4].ic_condition == 4,
    "successful player hit damages the ICE without a screen change")

rolls[8], rolls[9], rolls[10], rolls[11] = 6, 0, 3, 6
wait_until(function()
    return state.ic_scheduler.last_action_kind == "attack"
        and state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IC_FLASH
end, 1600, "Killer attack starts")
wait_until(function()
    return state.ic_scheduler.action_phase == E.MatrixIcActionPhase.MISS_RETURN
end, 100, "Killer miss enters its return phase")
for miss_frame = 0, E.MatrixIcPhaseFrames.MISS_RETURN - 1 do
    local view = MatrixSession.traversal_view(state)
    assert((view.persona_pose == E.MatrixPersonaPose.DODGE) == (miss_frame >= 2),
        "ROM miss pose window at phase frame " .. miss_frame)
    assert((view.ic_attack_effect_frame == E.MatrixIcAttackSprite.PROJECTILE_LARGE)
        == (miss_frame < 9),
        "ROM left-side enemy attack remains visible through miss frame " .. miss_frame)
    if miss_frame < 9 then
        assert(view.ic_attack_effect_x == 40 and view.ic_attack_effect_y == 56,
            "ROM evaded attack effect stays on the left side")
    end
    if miss_frame >= 2 then
        assert(view.persona_asset_frame == E.MatrixPersonaAsset.MISS_DODGE,
            "evaded attack shows the ROM four-part dodge")
    end
    frame(0)
end
assert(state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IDLE
    and state.ic_scheduler.miss_dodge_tail_frames == E.MatrixIcPhaseFrames.MISS_DODGE_TAIL,
    "dodge exits on the ROM frame")

wait_until(function() return state.ic_scheduler.pending_attack and state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IC_FLASH end, 3000, "next Killer attack starts before Rebound is activated")
frame(E.Pad.RIGHT)
frame(E.Pad.A)
assert(state.rebound > 0, "arm Rebound during combat")
wait_until(function() return state.ic_scheduler.reflecting end, 70, "Rebound intercepts the attack already in flight")
local condition_before_block = record.persona_condition
local reflected_frames = 0
while state.ic_scheduler.reflecting do
    assert(MatrixSession.traversal_view(state).ic_attack_effect_frame >= 0,
        "blocked projectile remains visible while reflected")
    assert(record.persona_condition == condition_before_block,
        "blocked attack does not damage the persona")
    reflected_frames = reflected_frames + 1
    frame(0)
end
assert(reflected_frames == E.MatrixIcPhaseFrames.REFLECT
    and state.nodes[4].ic_condition == 1,
    "block ends on the ROM frame and damages the ICE")

frame(E.Pad.LEFT)
rolls[14], rolls[15] = 6, 5
frame(E.Pad.A)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do frame(0) end
local death = MatrixSession.traversal_view(state)
assert(state.nodes[4].ic_condition == 0 and state.ic_exit
    and death.ic_exit_phase == E.MatrixIcExitPhase.EXPLOSION
    and not death.display_black and death.model_canvas_width > 0,
    "final hit starts the visible IC death")
local saw_final_wipe = false
wait_until(function()
    local view = MatrixSession.traversal_view(state)
    local expected_black = state.ic_exit ~= nil
        and view.ic_exit_phase == E.MatrixIcExitPhase.WIPE
    assert(view.display_black == expected_black,
        "travelled node uses only the IC exit's final wipe")
    if state.ic_exit then
        assert(view.model_canvas_width > 0,
            "travelled node stays visible during the IC death")
    end
    saw_final_wipe = saw_final_wipe or expected_black
    return not state.ic_exit and not screen.matrix_traversal_view
        and #screen.labels > 0
end, 700, "IC death returns to the node menu")
assert(saw_final_wipe, "IC death retains its single final wipe frame")
assert(state.current_node == 4 and state.nodes[4].ic_condition == 0,
    "the same system keeps the defeated node down")
MatrixSession.finish(state)
roll_count = 0
rolls[1], rolls[2], rolls[3], rolls[4], rolls[5] = 6, 0, 6, 0, 0
record.persona_condition = 10
record.active[1] = MatrixPrograms.P.SLOW
record.ratings[1] = 5
slots[0], slots[1] = { status = DeckRules.READY, phase = 1 },
    { status = DeckRules.READY, phase = 1 }
party[0].physical = 10
local spu_started, spu_state, spu_screen, spu_context =
    enter_matrix_node(2, 6, nil, 400)
assert(spu_started and spu_state.nodes[6].ic_code >= 0x11,
       "SPU Datastore starts with the ROM high-code IC")
assert(not spu_screen.world_entry_pending,
       "SPU entry finishes before the combat regression")
MatrixNodeAction.input(spu_screen, E.Pad.A, spu_context)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do
    MatrixNodeAction.input(spu_screen, 0, spu_context)
end
for _ = 1, 300 do
    if spu_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IC_FLASH then break end
    MatrixNodeAction.input(spu_screen, 0, spu_context)
end
assert(spu_state.ic_scheduler.pending_attack and
       spu_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IC_FLASH,
       "SPU Killer starts its live attack through the node action flow")
MatrixNodeAction.input(spu_screen, E.Pad.RIGHT, spu_context)
MatrixNodeAction.input(spu_screen, E.Pad.A, spu_context)
for _ = 1, 120 do
    if spu_state.world_effect_animation.failed_program_frame ~= nil then break end
    MatrixNodeAction.input(spu_screen, 0, spu_context)
end
assert(spu_state.world_effect_animation.failed_program_frame ~= nil and
       spu_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.HIT_POSE,
       "failed Slow overlaps the SPU Killer's incoming hit pose")
for _ = 1, E.MatrixIcPhaseFrames.HIT_POSE do
    MatrixNodeAction.input(spu_screen, 0, spu_context)
end
assert(spu_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IDLE and
       spu_state.ic_scheduler.pending_attack == nil and
       record.persona_condition == 6 and
       spu_state.world_effect_animation.failed_program_frame <
           E.MatrixProgramFailure.FINISH_FRAME,
       "SPU hit lands and its pose ends while the failed-program effect continues")
for _ = 1, E.MatrixProgramFailure.FINISH_FRAME do
    if not spu_state.world_effect_animation or
       spu_state.world_effect_animation.failed_program_frame == nil then break end
    MatrixNodeAction.input(spu_screen, 0, spu_context)
end
MatrixNodeAction.input(spu_screen, E.Pad.LEFT, spu_context)
MatrixNodeAction.input(spu_screen, E.Pad.A, spu_context)
assert(spu_screen.pending_combat_program and
       spu_screen.pending_combat_program.program == MatrixPrograms.P.ATTACK,
       "player can attack again after the failure and hit animations finish")
MatrixSession.finish(spu_state)
roll_count = 0
rolls = { 6, 0, 6, 0 }
record.active[0] = MatrixPrograms.P.ATTACK
slots[0] = { status = DeckRules.READY, phase = 1 }
party[0].physical = 10
local black_started, black_state, black_screen, black_context =
    enter_matrix_node(5, 8, nil, 400)
assert(black_started and black_state.nodes[8].ic_code == E.MatrixIcComboId.COMBO_04,
    "System 5 node 8 is the ROM Black IC")
MatrixNodeAction.input(black_screen, E.Pad.A, black_context)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do
    MatrixNodeAction.input(black_screen, 0, black_context)
end
for _ = 1, 240 do
    if black_state.ic_scheduler.pending_attack then break end
    MatrixNodeAction.input(black_screen, 0, black_context)
end
assert(black_state.ic_scheduler.last_action_kind == "attack" and
       black_state.ic_scheduler.pending_attack ~= nil,
       "real Black IC attacks after the player arms combat")
while black_state.ic_scheduler.pending_attack do
    MatrixNodeAction.input(black_screen, 0, black_context)
end
assert(party[0].physical == 6 and record.persona_condition == 6,
       "Black IC hit keeps physical/persona at 6/6, got " ..
       party[0].physical .. "/" .. record.persona_condition)
party[0].physical = 4
rolls[5], rolls[6] = 6, 0
for _ = 1, 300 do
    if black_screen.matrix_dump then break end
    MatrixNodeAction.input(black_screen, 0, black_context)
end
assert(black_screen.matrix_dump and party[0].physical == 0,
       "fatal Black IC hit reaches the production persona dump")
MatrixSession.finish(black_state)
print("matrix_combat_lifecycle_tests: approach, miss, hit, attack, block, failed-run overlap, and IC death pass")
