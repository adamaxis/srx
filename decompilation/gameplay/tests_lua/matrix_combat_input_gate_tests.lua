package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local Session = require("menu.matrix_session")
local Screen = require("menu.screens.matrix_node_action")
local Rules = require("menu.rules.matrix")
local IcScheduler = require("menu.rules.matrix_ic_scheduler")
local Deck = require("menu.rules.deck")

local function fixed(value)
    return function() return value end
end

local function fixture(phase)
    local record = {
        mpcp = 6, response = 1, hardening = 2, persona_condition = 10,
        persona = { [0] = 4, [1] = 4, [2] = 4, [3] = 4 },
        ratings = { [E.MatrixProgramId.ATTACK] = 4 },
        active = { [0] = E.MatrixProgramId.ATTACK },
    }
    local slots = { [0] = { status = Deck.READY, phase = 1 } }
    local party = { [0] = {
        attributes = { quickness = 6, intelligence = 6 },
        skills = { computer = 6 }, physical = 10, karma = 0,
    } }
    local world = { karma_counter = 0, passive_ic_counter = 0 }
    local rolls = 0
    local game = setmetatable({
        deck_record = fixed(record), deck_slots = fixed(slots),
        party = fixed(party), active_slot = fixed(0),
        deck_commit = function() end, commit_party = function() end,
        matrix_world_state = fixed(world),
        commit_matrix_world_state = function(update)
            for key, value in pairs(update) do world[key] = value end
        end,
        source_random_bound = fixed(0), matrix_alert_random_bound = fixed(9),
        roll_successes = function()
            rolls = rolls + 1
            return 0
        end,
    }, { __index = function() return function() end end })
    local ok, state = Session.begin(0, nil, 4, nil, false, 0)
    assert(ok, "CPU fixture enters the Matrix")
    state.alert = Rules.ACTIVE
    local screen = Screen.new({ matrix_state = state })
    local context = { game = game, redraw = function() end }
    Screen.enter(screen, context)
    screen.traversal_view = true
    state.program_refresh = { ready = true }
    local scheduler = IcScheduler.new()
    scheduler.node_id = state.current_node
    IcScheduler.start_encounter(scheduler)
    scheduler.action_phase = phase
    scheduler.action_frames_remaining = 20
    state.ic_scheduler = scheduler
    return screen, state, context, slots, function() return rolls end
end

local inputs = {
    { E.MatrixIcActionPhase.IC_FLASH, E.Pad.A, E.MatrixModeResult.ATTACK, true },
    { E.MatrixIcActionPhase.IC_FLASH, E.Pad.B, E.MatrixModeResult.BALANCED, true },
    { E.MatrixIcActionPhase.IC_FLASH, E.Pad.C, E.MatrixModeResult.DEFENSE, true },
    { E.MatrixIcActionPhase.PROJECTILE, E.Pad.A, E.MatrixModeResult.ATTACK, true },
    { E.MatrixIcActionPhase.PROJECTILE, E.Pad.B, E.MatrixModeResult.BALANCED, true },
    { E.MatrixIcActionPhase.PROJECTILE, E.Pad.C, E.MatrixModeResult.DEFENSE, true },
    { E.MatrixIcActionPhase.DAMAGE, E.Pad.A, nil, false },
    { E.MatrixIcActionPhase.DAMAGE, E.Pad.B, nil, false },
    { E.MatrixIcActionPhase.DAMAGE, E.Pad.C, nil, false },
    { E.MatrixIcActionPhase.MISS_RETURN, E.Pad.A, nil, false },
    { E.MatrixIcActionPhase.MISS_RETURN, E.Pad.B, nil, false },
    { E.MatrixIcActionPhase.MISS_RETURN, E.Pad.C, nil, false },
    { E.MatrixIcActionPhase.HIT_POSE, E.Pad.A, nil, false },
    { E.MatrixIcActionPhase.HIT_POSE, E.Pad.B, nil, false },
    { E.MatrixIcActionPhase.HIT_POSE, E.Pad.C, nil, false },
}

for _, input in ipairs(inputs) do
    local screen, state, context, slots, roll_count = fixture(input[1])
    local old_label, old_mode = screen.active_program_status_label, state.mode
    Screen.input(screen, input[2], context)
    if input[4] then
        assert(screen.pending_combat_program and state.program_animation and
               slots[0].phase == E.MatrixProgramStatus.ATTACKING and
               screen.active_program_status_label == "Attacking... " and
               state.mode == input[3] and roll_count() == 0,
               "ROM accepts ready Attack during IC phase " .. input[1])
    else
        assert(not screen.pending_combat_program and not state.program_animation and
               slots[0].phase == 1 and screen.active_program_status_label == old_label and
               state.mode == old_mode and roll_count() == 0,
               "ROM ignores Attack during IC phase " .. input[1])
    end
    Session.finish(state)
end

print("matrix_combat_input_gate_tests: 15 phase/mode input cases passed")
