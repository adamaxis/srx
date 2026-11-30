package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path

local E = require("enums")
local MatrixRules = require("menu.rules.matrix")
local IcScheduler = require("menu.rules.matrix_ic_scheduler")
local MatrixSession = require("menu.matrix_session")
local MatrixNodeAction = require("menu.screens.matrix_node_action")
local MatrixCombat = require("menu.rules.matrix_combat")
local DeckRules = require("menu.rules.deck")

local node = { ic_reaction = 15 }
local scheduler = IcScheduler.new()

-- FFDF84 is clear on node entry. Time before the first program result must
-- not advance the IC turn counter.
for frame = 1, 400 do
    assert(not IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE),
        "IC remains idle before the first program result at frame " .. frame)
end

assert(IcScheduler.program_result(scheduler),
    "first program result starts IC combat")
assert(not IcScheduler.program_result(scheduler),
    "later program results do not restart the IC interval")

-- 0x17E78 gives reaction 15 + Active alert a 200-frame idle interval.
for frame = 1, 199 do
    assert(not IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE),
        "first active IC action waits through frame " .. frame)
end
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE),
    "first active IC action starts exactly 200 frames after the result")

-- 0x1A396 pauses the interval counter while FFE076 is nonzero. The captured
-- active turn occupies 77 frames, followed by another 200 idle frames.
IcScheduler.begin_action(scheduler)
for frame = 1, 276 do
    assert(not IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE),
        "next active IC action waits through start-to-start frame " .. frame)
end
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE),
    "later active IC actions start exactly 277 frames apart")

IcScheduler.program_result(scheduler)
IcScheduler.begin_action(scheduler)
for frame = 1, 276 do
    assert(not IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE),
        "third active IC action waits through start-to-start frame " .. frame)
end
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE),
    "active IC cadence remains 277 frames after the second action")

local passive = IcScheduler.new()
IcScheduler.program_result(passive)
for frame = 1, 219 do
    assert(not IcScheduler.tick(passive, node, MatrixRules.PASSIVE),
        "passive probe waits through frame " .. frame)
end
assert(IcScheduler.tick(passive, node, MatrixRules.PASSIVE),
    "passive IC reaches its probe interval")
assert(passive.action_phase == IcScheduler.IDLE_PHASE,
    "passive IC probe does not start an animation phase")

local function make_cpu_node(alert, roll)
    local record = {
        mpcp = 6, hardening = 2, response = 1,
        persona = { [0] = 4, [1] = 4, [2] = 4, [3] = 4 },
        persona_condition = 10,
        ratings = { [0] = 5 },
        active = { [0] = MatrixCombat.PROGRAM.ATTACK },
    }
    local slots = { [0] = { status = DeckRules.READY, phase = 1 } }
    local runner = {
        attributes = { quickness = 6, intelligence = 6 },
        skills = { computer = 6 }, physical = 10, karma = 0,
    }
    local party = { [0] = runner }
    local world = { karma_counter = 0, passive_ic_counter = 0 }
    local game = setmetatable({
        source_random_bound = function() return 9 end,
        matrix_alert_random_bound = function() return 9 end,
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
        roll_successes = roll,
    }, { __index = function() return function() return nil end end })
    local started, state = MatrixSession.begin(0, nil, 4, nil, false, 4)
    assert(started and state, "System 0 CPU fixture starts")
    assert(state.nodes[4].ic_reaction == 15 and
           state.nodes[4].ic_code == E.MatrixIcComboId.COMBO_0E,
           "CPU node 4 is the ROM Barrier+Killer combo with reaction 15")
    state.alert = alert
    local active_type = MatrixRules.ic_type(
        state.nodes[4], MatrixRules.ACTIVE, true, true)
    local passive_type = MatrixRules.ic_type(
        state.nodes[4], MatrixRules.PASSIVE, true, true)
    assert(MatrixCombat.ic_kind(active_type, MatrixRules.ACTIVE) == "attack" and
           MatrixCombat.ic_kind(passive_type, MatrixRules.PASSIVE) == "passive",
           "combo 14 selects Killer at Active and Barrier at Passive alert")
    local screen = MatrixNodeAction.new({ matrix_state = state })
    local ctx = { game = game, redraw = function() end }
    MatrixNodeAction.enter(screen, ctx)
    assert(state.alert == alert, "Matrix entry preserves the requested fixture alert")
    return screen, state, ctx
end

local active_screen, active_state, active_context = make_cpu_node(
    MatrixRules.ACTIVE, function() return 0 end)
for _ = 1, 400 do MatrixNodeAction.input(active_screen, 0, active_context) end
assert(not active_state.ic_scheduler.combat_started and
       (active_state.ic_scheduler.actions_started or 0) == 0,
       "production CPU node remains idle before the first program result")
MatrixNodeAction.input(active_screen, E.Pad.A, active_context)
assert(active_state.ic_scheduler.combat_started,
       "production program result arms the IC scheduler")
for frame = 1, 199 do
    MatrixNodeAction.input(active_screen, 0, active_context)
    assert((active_state.ic_scheduler.actions_started or 0) == 0,
           "production IC waits before active frame " .. frame)
end
MatrixNodeAction.input(active_screen, 0, active_context)
assert(active_state.ic_scheduler.actions_started == 1 and
       active_state.ic_scheduler.last_action_kind == "attack",
       "production active IC starts on frame 200 after the program result")
for frame = 1, 276 do
    MatrixNodeAction.input(active_screen, 0, active_context)
    assert(active_state.ic_scheduler.actions_started == 1,
           "production next IC turn waits through cadence frame " .. frame)
end
MatrixNodeAction.input(active_screen, 0, active_context)
assert(active_state.ic_scheduler.actions_started == 2,
       "production active IC starts again exactly 277 frames later")

local passive_rolls = 0
local passive_screen, passive_state, passive_context = make_cpu_node(
    MatrixRules.PASSIVE, function()
        passive_rolls = passive_rolls + 1
        if passive_rolls == 1 or passive_rolls == 3 then return 5 end
        return 0
    end)
MatrixNodeAction.input(passive_screen, E.Pad.A, passive_context)
for _ = 1, 220 do MatrixNodeAction.input(passive_screen, 0, passive_context) end
assert(passive_state.ic_scheduler.last_action_kind == "passive" and
       passive_state.ic_scheduler.action_phase == IcScheduler.IDLE_PHASE and
       passive_state.alert == MatrixRules.PASSIVE,
       "production Barrier probe has no animation before resolution")
for _ = 1, 220 do MatrixNodeAction.input(passive_screen, 0, passive_context) end
assert(passive_state.alert == MatrixRules.ACTIVE and
       passive_state.ic_scheduler.action_phase == IcScheduler.IDLE_PHASE,
       "production Barrier probe raises alert without animation")

print("matrix_ic_scheduler_tests: production CPU IC starts at 200f, repeats at 277f; passive Barrier raises alert without animation")
