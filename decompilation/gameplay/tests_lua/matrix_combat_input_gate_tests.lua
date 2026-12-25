package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local Session = require("menu.matrix_session")
local Screen = require("menu.screens.matrix_node_action")
local Rules = require("menu.rules.matrix")
local IcScheduler = require("menu.rules.matrix_ic_scheduler")
local Deck = require("menu.rules.deck")
local EMPTY_PROGRAM = -1 -- ROM 0x19990 treats this selected slot as absent.

local function fixed(v) return function() return v end end

local function fixture(phase, program, status, timer, alert)
    program = program == nil and E.MatrixProgramId.ATTACK or program
    status = status == nil and Deck.READY or status
    alert = alert == nil and Rules.ACTIVE or alert
    local record = { mpcp = 6, response = 1, hardening = 2, persona_condition = 10,
        persona = { [0] = 4, [1] = 4, [2] = 4, [3] = 4 },
        ratings = { [E.MatrixProgramId.ATTACK] = 4 }, active = { [0] = program } }
    local slots = { [0] = { status = status, phase = 1, timer = timer } }
    local party = { [0] = { attributes = { quickness = 6, intelligence = 6 },
        skills = { computer = 6 }, physical = 10, karma = 0 } }
    local world, rolls = { karma_counter = 0, passive_ic_counter = 0 }, 0
    local game = setmetatable({
        deck_record = fixed(record), deck_slots = fixed(slots), party = fixed(party), active_slot = fixed(0),
        deck_commit = function() end, commit_party = function() end, matrix_world_state = fixed(world),
        commit_matrix_world_state = function(u) for k, v in pairs(u) do world[k] = v end end,
        source_random_bound = fixed(0), matrix_alert_random_bound = fixed(9),
        roll_successes = function() rolls = rolls + 1; return 0 end,
    }, { __index = function() return function() end end })
    local ok, state = Session.begin(0, nil, 4, nil, false, 0)
    assert(ok, "CPU fixture enters the Matrix")
    state.alert = alert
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

local function assert_ignored(screen, state, slots, phase, label, mode, rolls, why)
    assert(not screen.pending_combat_program and not state.program_animation and slots[0].phase == phase and
           screen.active_program_status_label == label and state.mode == mode and rolls() == 0, "ROM ignores Attack: " .. why)
end

local inputs = {}
local buttons = { { E.Pad.A, E.MatrixModeResult.ATTACK }, { E.Pad.B, E.MatrixModeResult.BALANCED }, { E.Pad.C, E.MatrixModeResult.DEFENSE } }
for _, ph in ipairs({ { E.MatrixIcActionPhase.IC_FLASH, true }, { E.MatrixIcActionPhase.PROJECTILE, true },
                      { E.MatrixIcActionPhase.DAMAGE, false }, { E.MatrixIcActionPhase.MISS_RETURN, false }, { E.MatrixIcActionPhase.HIT_POSE, false } }) do
    for _, b in ipairs(buttons) do inputs[#inputs + 1] = { ph[1], b[1], ph[2] and b[2] or nil, ph[2] } end
end
for _, al in ipairs({ E.MatrixAlertState.NONE, E.MatrixAlertState.PASSIVE, E.MatrixAlertState.ACTIVE }) do
    inputs[#inputs + 1] = { E.MatrixIcActionPhase.IC_FLASH, E.Pad.A, E.MatrixModeResult.ATTACK, true, al }
end

for _, input in ipairs(inputs) do
    local screen, state, context, slots, roll_count = fixture(input[1], nil, nil, nil, input[5])
    local old_label, old_mode = screen.active_program_status_label, state.mode
    Screen.input(screen, input[2], context)
    if input[4] then
        assert(screen.pending_combat_program and state.program_animation and
               slots[0].phase == E.MatrixProgramStatus.ATTACKING and
               screen.active_program_status_label == "Attacking... " and
               state.mode == input[3] and roll_count() == 0,
               "ROM accepts ready Attack during IC phase " .. input[1] ..
               (input[5] and " at alert " .. input[5] or ""))
    else
        assert_ignored(screen, state, slots, 1, old_label, old_mode, roll_count, "IC phase " .. input[1])
    end
    Session.finish(state)
end

-- ROM 0x19998 ignores another action while the selected program status is below 6.
local repeat_screen, repeat_state, repeat_context, repeat_slots, repeat_roll_count =
    fixture(E.MatrixIcActionPhase.IDLE)
Screen.input(repeat_screen, E.Pad.A, repeat_context)
local first_attack = repeat_screen.pending_combat_program
assert(first_attack and repeat_slots[0].phase == E.MatrixProgramStatus.ATTACKING,
       "first A starts the selected Attack program")
Screen.input(repeat_screen, E.Pad.A, repeat_context)
assert(repeat_screen.pending_combat_program == first_attack and first_attack.frames == 1 and
       repeat_slots[0].phase == E.MatrixProgramStatus.ATTACKING and
       repeat_screen.active_program_status_label == "Attacking... " and
       repeat_roll_count() == 0,
       "ROM ignores a repeated A while the Attack slot is busy")
Session.finish(repeat_state)

-- ROM 0x19976 returns when no program is selected or slot status is below 6.
for _, input in ipairs({
    { EMPTY_PROGRAM, Deck.READY, 0, "empty Attack slot" },
    { E.MatrixProgramId.ATTACK, Deck.READY - 1, Deck.MAX_LOAD_STEPS,
      "Attack still loading" },
}) do
    local screen, state, context, slots, roll_count = fixture(
        E.MatrixIcActionPhase.IDLE, input[1], input[2], input[3])
    local old_label, old_mode = screen.active_program_status_label, state.mode
    Screen.input(screen, E.Pad.A, context)
    assert_ignored(screen, state, slots, 1, old_label, old_mode, roll_count, input[4])
    Session.finish(state)
end

-- Refresh gates a loaded, idle-result slot until its measured counter is ready.
local refresh_screen, refresh_state, refresh_context, refresh_slots, refresh_rolls =
    fixture(E.MatrixIcActionPhase.IDLE)
refresh_slots[0].phase = E.MatrixProgramStatus.HIT
refresh_state.program_refresh = Rules.new_program_refresh(1, 6)
local refresh_label, refresh_mode = refresh_screen.active_program_status_label, refresh_state.mode
Screen.input(refresh_screen, E.Pad.A, refresh_context)
assert(not refresh_state.program_refresh.ready)
assert_ignored(refresh_screen, refresh_state, refresh_slots, E.MatrixProgramStatus.HIT, refresh_label, refresh_mode, refresh_rolls, "refresh")
Session.finish(refresh_state)


-- ROM 0x547D4/0x561AC alerts: no random alert during live IC; passive IC plays SFX (no popup) & overloads.
do
    local sounds, call_n = {}, 0
    local screen, state, ctx = fixture(E.MatrixIcActionPhase.IDLE, nil, nil, nil, Rules.NONE)
    ctx.sound = function(id) sounds[#sounds + 1] = id end
    ctx.game.matrix_alert_random_bound = fixed(0)
    state.attempts = 5
    Screen.child_returned(screen, nil, { matrix_resumed = true }, ctx)
    assert(state.alert == Rules.NONE and not screen.matrix_message_kind and #sounds == 0, "no random alert during live IC")
    ctx.game.roll_successes = function() call_n = call_n + 1; return call_n % 2 == 1 and 5 or 0 end
    local node = state.nodes[state.current_node]; node.ic_code = 0; node.ic_condition = 10
    for _ = 1, 2 do state.ic_scheduler.interval_frames = 1000; Screen.input(screen, 0, ctx) end
    assert(state.alert == Rules.PASSIVE and not screen.matrix_message_kind and sounds[1] == E.SoundId.MATRIX_PASSIVE_ALERT, "passive IC alert SFX without popup")
    node.ic_condition = 0
    Screen.child_returned(screen, nil, { matrix_resumed = true }, ctx)
    assert(state.alert == Rules.ACTIVE and screen.matrix_message_kind == "system_alert" and sounds[2] == E.SoundId.MATRIX_ACTIVE_ALERT, "post-IC random alert")
    node.ic_condition = 10; state.overload_armed = true
    IcScheduler.start_encounter(state.ic_scheduler); ctx.game.matrix_world_state().passive_ic_counter = -1
    state.ic_scheduler.interval_frames = 1000; Screen.input(screen, 0, ctx)
    assert(screen.matrix_transition ~= nil and #sounds == 2, "passive IC overload exits without alert SFX")
    Session.finish(state)
end

print("matrix_combat_input_gate_tests: phase, alert, slot, repeat, and refresh gates passed")
