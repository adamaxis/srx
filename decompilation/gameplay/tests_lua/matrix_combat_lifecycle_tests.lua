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
local started, state = MatrixSession.begin(0, nil, 0, nil, false, 4)
assert(started and state, "start a fresh production Matrix session")
local screen = MatrixNodeAction.new({ matrix_state = state,
    traversal_view = true })
local context = { game = game, redraw = function() end }
MatrixNodeAction.enter(screen, context)
screen.traversal_view = true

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
    "defeated ICE stays down until the runner leaves the node")

local function return_to_cpu()
    frame(E.Pad.A)
    frame(E.Pad.C)
    wait_until(function()
        return not screen.world_entry_pending and not screen.arrival_view_frames
    end, 700, "travel away from the cleared CPU")
    frame(E.Pad.A)
    frame(E.Pad.C)
    assert(state.current_node == 4 and screen.world_entry_pending
        and not MatrixSession.traversal_view(state).ic_visible,
        "respawned ICE stays hidden until the CPU arrival")
    wait_until(function()
        return not screen.world_entry_pending and not screen.arrival_view_frames
    end, 700, "return to the CPU")
    assert(MatrixSession.traversal_view(state).ic_visible,
        "a fresh ICE appears at the completed CPU arrival")
end

local function kill_cpu()
    for _ = 1, 3 do
        wait_until(function()
            return state.program_refresh.ready
        end, 300, "Attack refresh is ready")
        rolls[roll_count + 1], rolls[roll_count + 2] = 10, 0
        frame(E.Pad.A)
        for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do frame(0) end
        if state.nodes[4].ic_condition == 0 then return end
    end
    assert(state.nodes[4].ic_condition == 0, "Attack defeats the respawned CPU")
end

return_to_cpu()
assert(state.nodes[4].ic_condition == state.nodes[4].initial_ic_condition
    and state.nodes[4].ic_reaction == state.nodes[4].initial_ic_reaction
    and state.nodes[4].ic_rating == state.nodes[4].initial_ic_rating
    and state.nodes[4].ic_rating2 == state.nodes[4].initial_ic_rating2
    and state.nodes[4].ic_code == state.nodes[4].initial_ic_code,
    "returning to the defeated CPU restores its original combat profile")
kill_cpu()
wait_until(function()
    return not state.ic_exit and not screen.matrix_traversal_view and #screen.labels > 0
end, 700, "respawned IC death returns to the node menu")
assert(state.nodes[4].ic_condition == 0,
    "the second CPU encounter can be defeated")
return_to_cpu()
assert(state.nodes[4].ic_condition == state.nodes[4].initial_ic_condition,
    "a third ICE can spawn after two successive defeats")
MatrixSession.finish(state)
print("matrix_combat_lifecycle_tests: approach, miss, hit, block, IC death, and repeated respawn pass")
