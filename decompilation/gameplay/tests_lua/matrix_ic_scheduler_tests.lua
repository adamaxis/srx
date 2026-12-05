package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local MatrixRules = require("menu.rules.matrix")
local IcScheduler = require("menu.rules.matrix_ic_scheduler")
local MatrixSession = require("menu.matrix_session")
local MatrixNodeAction = require("menu.screens.matrix_node_action")
local MatrixCombat = require("menu.rules.matrix_combat")
local DeckRules = require("menu.rules.deck")
local ic_presence_probe = {
    current_node = 0,
    nodes = {
        [0] = { ic_condition = 1,
               ic_code = E.MatrixIcComboId.COMBO_0E },
    },
}
assert(MatrixSession.current_node_has_live_ic(ic_presence_probe), "a valid positive-condition IC keeps the combat view live")
ic_presence_probe.nodes[0].ic_condition = 0
assert(not MatrixSession.current_node_has_live_ic(ic_presence_probe), "a depleted IC no longer keeps the combat view live")
ic_presence_probe.nodes[0].ic_condition = 0x80
assert(not MatrixSession.current_node_has_live_ic(ic_presence_probe), "a signed-inactive IC condition no longer keeps the combat view live")
local node = { ic_reaction = 15 }
local scheduler = IcScheduler.new()
-- FFDF84 is clear on node entry. Time before the first program result must
-- not advance the IC turn counter.
for frame = 1, 400 do
    assert(not IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "IC remains idle before the first program result at frame " .. frame)
end
assert(IcScheduler.program_result(scheduler), "first program result starts IC combat")
assert(not IcScheduler.program_result(scheduler), "later program results do not restart the IC interval")
-- 0x17E78 gives reaction 15 + Active alert a 200-frame idle interval.
for frame = 1, 200 do
    assert(not IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "first active IC action waits through frame " .. frame)
end
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "first active IC action starts on frame 201 after the result")
local no_alert_clock = IcScheduler.new()
IcScheduler.program_result(no_alert_clock)
for frame = 1, 240 do
    assert(not IcScheduler.tick(no_alert_clock, node, MatrixRules.NONE), "no-alert IC waits through frame " .. frame)
end
assert(IcScheduler.tick(no_alert_clock, node, MatrixRules.NONE), "reaction-15 IC starts on frame 241 with no alert")
-- 0x1A396 pauses the interval counter while FFE076 is nonzero. The captured
-- active turn occupies 77 frames, followed by another 200 idle frames.
IcScheduler.begin_action(scheduler)
for frame = 1, 277 do
    assert(not IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "next active IC action waits through start-to-start frame " .. frame)
end
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "later active IC actions start exactly 278 frames apart")
IcScheduler.program_result(scheduler)
IcScheduler.begin_action(scheduler)
for frame = 1, 277 do
    assert(not IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "third active IC action waits through start-to-start frame " .. frame)
end
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE),
    "active IC cadence remains 278 frames after the second action")
local passive = IcScheduler.new()
IcScheduler.program_result(passive)
for frame = 1, 220 do
    assert(not IcScheduler.tick(passive, node, MatrixRules.PASSIVE),
        "passive probe waits through frame " .. frame)
end
assert(IcScheduler.tick(passive, node, MatrixRules.PASSIVE),
    "passive IC reaches its probe interval")
assert(passive.action_phase == IcScheduler.IDLE_PHASE,
    "passive IC probe does not start an animation phase")
local function verify_attack_phase_timeline(hit, boundaries, final_frame)
    local action = IcScheduler.new()
    IcScheduler.begin_attack_animation(action)
    local seen = {}
    local resolver_frame
    for frame = 1, final_frame do
        local active, phase, changed = IcScheduler.advance_attack_animation(
            action, function()
                resolver_frame = frame
                return hit, { test_hit = hit }
            end)
        if changed then seen[#seen + 1] = { frame = frame, phase = phase } end
        if frame < 60 then
            assert(action.attack_event == nil,
                   "IC attack is not resolved before the projectile completes")
        end
        assert(active == (frame < final_frame),
               "IC animation active state matches its final frame")
    end
    assert(#seen == #boundaries,
           "IC animation has the expected number of phase boundaries")
    for index, boundary in ipairs(boundaries) do
        assert(seen[index].frame == boundary.frame and
               seen[index].phase == boundary.phase,
               "IC phase boundary " .. index .. " matches ROM timing")
    end
    assert(action.action_phase == IcScheduler.IDLE_PHASE and
           action.action_frames_remaining == 0,
           "IC animation returns to idle on its terminal frame")
    assert(resolver_frame == 60,
           "IC attack resolves exactly when the projectile ends")
end
verify_attack_phase_timeline(true, {
    { frame = 30, phase = E.MatrixIcActionPhase.PROJECTILE },
    { frame = 60, phase = E.MatrixIcActionPhase.DAMAGE },
    { frame = 68, phase = E.MatrixIcActionPhase.HIT_POSE },
    { frame = 84, phase = E.MatrixIcActionPhase.IDLE },
}, 84)
verify_attack_phase_timeline(false, {
    { frame = 30, phase = E.MatrixIcActionPhase.PROJECTILE },
    { frame = 60, phase = E.MatrixIcActionPhase.MISS_RETURN },
    { frame = 76, phase = E.MatrixIcActionPhase.IDLE },
}, 76)
local function make_cpu_node(alert, roll, persona_condition, d81c)
    local record = {
        mpcp = 6, hardening = 2, response = 1,
        persona = { [0] = 4, [1] = 4, [2] = 4, [3] = 4 },
        persona_condition = persona_condition or 10,
        ratings = { [0] = 5 },
        active = { [0] = MatrixCombat.PROGRAM.ATTACK },
    }
    local slots = { [0] = { status = DeckRules.READY, phase = 1 } }
    local runner = {
        attributes = { quickness = d81c or 6, intelligence = d81c or 6 },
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
    return screen, state, ctx, record
end
local attack_roll_calls = 0
local no_ic_screen, no_ic_state, no_ic_context = make_cpu_node(
    MatrixRules.ACTIVE, function() return 6 end, nil, 1)
no_ic_state.nodes[4].ic_condition = 0
assert(not MatrixSession.current_node_has_live_ic(no_ic_state),
       "depleted IC selects the node-menu input path")
no_ic_screen.traversal_view = true
MatrixNodeAction.child_returned(
    no_ic_screen, {}, { matrix_resumed = true }, no_ic_context)
assert(no_ic_screen.matrix_traversal_view == nil and
       #no_ic_screen.labels > 0,
       "a settled no-IC traversal publishes the node-menu panel, not combat view")
MatrixNodeAction.input(no_ic_screen, E.Pad.A, no_ic_context)
assert(no_ic_screen.pending_combat_program == nil and
       no_ic_screen.active_program_status_label ~= "Attacking... ",
       "A at a no-IC node cannot fire the slotted Attack program")
local fire_screen, fire_state, fire_context = make_cpu_node(
    MatrixRules.ACTIVE, function()
        attack_roll_calls = attack_roll_calls + 1
        return 6
    end, nil, 1)
fire_screen.traversal_view = true
local live_node_action_row = fire_screen.row
MatrixNodeAction.input(fire_screen, E.Pad.DOWN, fire_context)
assert(fire_screen.row == live_node_action_row and
       fire_screen.pending_combat_program == nil,
       "live IC combat input does not navigate node-menu actions")
MatrixNodeAction.input(fire_screen, E.Pad.A, fire_context)
assert(fire_screen.active_program_status_label == "Attacking... " and
       attack_roll_calls == 0 and fire_state.program_refresh.stage == 0 and
       fire_state.program_refresh.interval == 18 and
       fire_screen.matrix_traversal_view.program_attack_frame == 0 and
       not fire_screen.matrix_traversal_view.program_attack_arm_raised and
       fire_screen.matrix_traversal_view.program_attack_beam_step ==
           E.MatrixProgramAnimation.NO_BEAM,
       "Attack fire starts status/result delay and the ROM Response-1 refresh clock")
for frame = 1, 62 do
    MatrixNodeAction.input(fire_screen, 0, fire_context)
    local expected_stage = frame < E.MatrixProgramRefresh.FIRST_STAGE_FRAMES
        and 0 or 1 + ((frame - E.MatrixProgramRefresh.FIRST_STAGE_FRAMES) //
                      fire_state.program_refresh.interval)
    local expected_arm =
        frame >= E.MatrixProgramAnimation.ARM_START_FRAME
    local expected_beam = E.MatrixProgramAnimation.NO_BEAM
    if frame >= E.MatrixProgramAnimation.BEAM_START_FRAME then
        expected_beam = math.min(
            (frame - E.MatrixProgramAnimation.BEAM_START_FRAME) //
                E.MatrixProgramAnimation.BEAM_STEP_FRAMES,
            E.MatrixProgramAnimation.BEAM_STEP_COUNT - 1)
    end
    assert(attack_roll_calls == 0 and
           fire_screen.active_program_status_label == "Attacking... " and
           fire_state.program_refresh.stage == expected_stage and
           fire_screen.matrix_traversal_view.program_attack_frame == frame and
           fire_screen.matrix_traversal_view.program_attack_arm_raised ==
               expected_arm and
           fire_screen.matrix_traversal_view.program_attack_beam_step ==
               expected_beam,
           "Attack/refresh boundary is correct at fire frame " .. (frame + 1))
    if frame == E.MatrixProgramRefresh.FIRST_STAGE_FRAMES then
        assert(fire_state.program_refresh.timer == 17,
               "Test Deck refresh reloads the measured 17-frame countdown")
    end
end
MatrixNodeAction.input(fire_screen, 0, fire_context)
assert(attack_roll_calls > 0 and
       fire_screen.matrix_traversal_view.program_attack_frame ==
           E.MatrixProgramTiming.INACTIVE_FRAME and
       fire_screen.matrix_traversal_view.program_attack_beam_step ==
           E.MatrixProgramAnimation.NO_BEAM,
       "Attack resolves only on fire frame 63")
IcScheduler.stop_combat(fire_state.ic_scheduler)
local first_attack_result_label = fire_screen.active_program_status_label
for _ = 64, 120 do MatrixNodeAction.input(fire_screen, 0, fire_context) end
local refresh_view = MatrixSession.traversal_view(
    fire_state, "Attack-5", first_attack_result_label)
assert(refresh_view.program_refresh_stage == 7,
       "Matrix traversal publishes the current refresh bar stage at fire+120")
local rolls_before_gated_press = attack_roll_calls
MatrixNodeAction.input(fire_screen, E.Pad.A, fire_context)
assert(attack_roll_calls == rolls_before_gated_press and
       fire_screen.pending_combat_program == nil and
       fire_screen.active_program_status_label == first_attack_result_label,
       "early Attack re-fire is consumed while refresh is below stage 12")
for _ = 122, 200 do MatrixNodeAction.input(fire_screen, 0, fire_context) end
assert(fire_state.program_refresh.stage == 11,
       "Response-1 refresh remains at 11 immediately before stage 12")
MatrixNodeAction.input(fire_screen, 0, fire_context)
MatrixNodeAction.input(fire_screen, 0, fire_context)
assert(fire_state.program_refresh.stage == 12 and not fire_state.program_refresh.ready,
       "refresh reaches stage 12 at +202 before the ready flag")
MatrixNodeAction.input(fire_screen, 0, fire_context)
assert(fire_state.program_refresh.ready,
       "refresh sets ready at +203")
for _ = 204, 205 do MatrixNodeAction.input(fire_screen, 0, fire_context) end
MatrixNodeAction.input(fire_screen, E.Pad.A, fire_context)
assert(fire_screen.pending_combat_program ~= nil and
       fire_screen.active_program_status_label == "Attacking... " and
       fire_state.program_refresh.stage == 0,
       "Attack becomes available when the refresh clock reaches stage 12")
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES - 1 do
    MatrixNodeAction.input(fire_screen, 0, fire_context)
    assert(attack_roll_calls == rolls_before_gated_press,
           "second Attack remains unresolved through frame 62")
end
MatrixNodeAction.input(fire_screen, 0, fire_context)
assert(attack_roll_calls > rolls_before_gated_press,
       "second Attack resolves on frame 63 after the refresh gate")
local miss_rolls, miss_roll_index = { 0, 1, 2 }, 0
local miss_screen, miss_state, miss_context, miss_record = make_cpu_node(
    MatrixRules.ACTIVE, function()
        miss_roll_index = miss_roll_index + 1
        return miss_rolls[miss_roll_index] or 0
    end)
for _ = 1, 400 do MatrixNodeAction.input(miss_screen, 0, miss_context) end
assert(not miss_state.ic_scheduler.combat_started and
       (miss_state.ic_scheduler.actions_started or 0) == 0,
       "production CPU node remains idle before the first program result")
MatrixNodeAction.input(miss_screen, E.Pad.A, miss_context)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do
    MatrixNodeAction.input(miss_screen, 0, miss_context)
end
assert(miss_state.ic_scheduler.combat_started,
       "production program result arms the IC scheduler")
for frame = 1, 200 do
    MatrixNodeAction.input(miss_screen, 0, miss_context)
    assert((miss_state.ic_scheduler.actions_started or 0) == 0,
           "production IC waits before active frame " .. frame)
end
MatrixNodeAction.input(miss_screen, 0, miss_context)
assert(miss_state.ic_scheduler.actions_started == 1 and
       miss_state.ic_scheduler.last_action_kind == "attack" and
       miss_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IC_FLASH,
       "production active IC starts on frame 201 after the program result")
for frame = 1, 59 do
    MatrixNodeAction.input(miss_screen, 0, miss_context)
    assert(miss_record.persona_condition == 10,
           "miss path leaves persona unchanged before phase 3 frame " .. frame)
end
MatrixNodeAction.input(miss_screen, 0, miss_context)
assert(miss_record.persona_condition == 10 and
       miss_state.ic_scheduler.attack_event.dodged and
       miss_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.MISS_RETURN,
       "production evasion sets the miss branch at +60 without persona damage")
for _ = 61, 76 do MatrixNodeAction.input(miss_screen, 0, miss_context) end
assert(miss_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IDLE,
       "production miss animation returns to idle at +76")
for frame = 1, 201 do
    MatrixNodeAction.input(miss_screen, 0, miss_context)
    assert(miss_state.ic_scheduler.actions_started == 1,
           "production next miss turn waits through interval frame " .. frame)
end
MatrixNodeAction.input(miss_screen, 0, miss_context)
assert(miss_state.ic_scheduler.actions_started == 2,
       "production miss cadence repeats at the ROM's 278-frame interval")
local hit_rolls = { 0, 6, 0, 4, 0 }
local hit_roll_index = 0
local hit_screen, hit_state, hit_context, hit_record = make_cpu_node(
    MatrixRules.ACTIVE, function()
        hit_roll_index = hit_roll_index + 1
        return hit_rolls[hit_roll_index] or 0
    end)
MatrixNodeAction.input(hit_screen, E.Pad.A, hit_context)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do
    MatrixNodeAction.input(hit_screen, 0, hit_context)
end
for _ = 1, 201 do MatrixNodeAction.input(hit_screen, 0, hit_context) end
assert(hit_state.ic_scheduler.actions_started == 1,
       "production hit fixture begins its first IC turn at +200")
local hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_action_phase == E.MatrixIcActionPhase.IC_FLASH and
       hit_view.persona_condition == 10,
       "traversal view publishes the IC flash and intact persona")
for frame = 1, 30 do
    MatrixNodeAction.input(hit_screen, 0, hit_context)
    assert(hit_record.persona_condition == 10,
           "production hit leaves persona unchanged during flash frame " .. frame)
end
hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_action_phase == E.MatrixIcActionPhase.PROJECTILE and
       hit_view.ic_projectile_x == 160 and hit_view.ic_projectile_y == 73,
       "traversal view publishes projectile at the IC gem on phase-2 entry")
for _ = 1, 15 do MatrixNodeAction.input(hit_screen, 0, hit_context) end
hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_action_phase == E.MatrixIcActionPhase.PROJECTILE and
       hit_view.ic_projectile_y > 73 and hit_view.ic_projectile_y < 145,
       "traversal view advances projectile toward the persona")
for _ = 46, 59 do MatrixNodeAction.input(hit_screen, 0, hit_context) end
MatrixNodeAction.input(hit_screen, 0, hit_context)
assert(hit_record.persona_condition == 6 and
       hit_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.DAMAGE,
       "production IC applies 10-to-6 damage on phase-3 frame +60")
hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_action_phase == E.MatrixIcActionPhase.DAMAGE and
       hit_view.persona_condition == 6,
       "traversal view publishes persona health on the phase-3 frame")
for _ = 61, 68 do MatrixNodeAction.input(hit_screen, 0, hit_context) end
assert(hit_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.HIT_POSE,
       "production hit pose starts at +68")
for _ = 69, 84 do MatrixNodeAction.input(hit_screen, 0, hit_context) end
assert(hit_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IDLE,
       "production hit animation returns to idle at +84")
for frame = 1, 201 do
    MatrixNodeAction.input(hit_screen, 0, hit_context)
    assert(hit_state.ic_scheduler.actions_started == 1,
           "production hit interval waits through post-gate frame " .. frame)
end
MatrixNodeAction.input(hit_screen, 0, hit_context)
assert(hit_state.ic_scheduler.actions_started == 2,
       "production hit cadence repeats at the ROM's 286-frame interval")
for _ = 1, 60 do MatrixNodeAction.input(hit_screen, 0, hit_context) end
assert(hit_record.persona_condition == 4 and
       hit_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.DAMAGE,
       "production second Killer hit drops persona from 6 to 4 on phase 3")
local dump_rolls, dump_roll_index = { 0, 6, 0 }, 0
local dump_screen, dump_state, dump_context, dump_record = make_cpu_node(
    MatrixRules.ACTIVE, function()
        dump_roll_index = dump_roll_index + 1
        return dump_rolls[dump_roll_index] or 0
    end, 4)
MatrixNodeAction.input(dump_screen, E.Pad.A, dump_context)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do
    MatrixNodeAction.input(dump_screen, 0, dump_context)
end
for _ = 1, 201 do MatrixNodeAction.input(dump_screen, 0, dump_context) end
for _ = 1, 60 do MatrixNodeAction.input(dump_screen, 0, dump_context) end
assert(dump_record.persona_condition == 0 and
       dump_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.DAMAGE,
       "production persona zero is reached on phase 3")
for _ = 61, 84 do MatrixNodeAction.input(dump_screen, 0, dump_context) end
assert(dump_state.persona_dump and
       dump_state.persona_dump.phase == E.MatrixIcDumpPhase.STATIC_NOISE and
       dump_state.persona_dump.frame == 0,
       "persona zero begins the static-noise dump after the hit pose")
for frame = 1, 61 do
    MatrixNodeAction.input(dump_screen, 0, dump_context)
    assert(dump_state.persona_dump.phase == E.MatrixIcDumpPhase.STATIC_NOISE and
           dump_state.persona_dump.frame == frame,
           "static-noise dump frame " .. frame .. " remains visible")
end
MatrixNodeAction.input(dump_screen, 0, dump_context)
assert(dump_state.persona_dump.phase == E.MatrixIcDumpPhase.BLACK and
       dump_state.persona_dump.frame == 0,
       "62 static-noise frames transition to the black dump")
for frame = 1, 139 do
    MatrixNodeAction.input(dump_screen, 0, dump_context)
    assert(dump_state.persona_dump.phase == E.MatrixIcDumpPhase.BLACK and
           dump_state.persona_dump.frame == frame,
           "black dump frame " .. frame .. " stays in Matrix")
end
local dump_exit = MatrixNodeAction.input(dump_screen, 0, dump_context)
assert(dump_exit and dump_exit.transition == E.MenuTransition.EXIT and
       dump_exit.result.matrix_crash and dump_exit.result.matrix_dump_complete,
       "persona dump leaves Matrix after 140 black frames")
local passive_rolls = 0
local passive_screen, passive_state, passive_context = make_cpu_node(
    MatrixRules.PASSIVE, function()
        passive_rolls = passive_rolls + 1
        if passive_rolls == 1 or passive_rolls == 3 then return 5 end
        return 0
    end)
MatrixNodeAction.input(passive_screen, E.Pad.A, passive_context)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do
    MatrixNodeAction.input(passive_screen, 0, passive_context)
end
for _ = 1, 221 do MatrixNodeAction.input(passive_screen, 0, passive_context) end
assert(passive_state.ic_scheduler.last_action_kind == "passive" and
       passive_state.ic_scheduler.action_phase == IcScheduler.IDLE_PHASE and
       passive_state.alert == MatrixRules.PASSIVE,
       "production Barrier probe has no animation before resolution")
for _ = 1, 221 do MatrixNodeAction.input(passive_screen, 0, passive_context) end
assert(passive_state.alert == MatrixRules.ACTIVE and
       passive_state.ic_scheduler.action_phase == IcScheduler.IDLE_PHASE,
       "production Barrier probe raises alert without animation")
local quiet_screen, quiet_state, quiet_context = make_cpu_node(MatrixRules.NONE, function() return 0 end); MatrixNodeAction.input(quiet_screen, E.Pad.A, quiet_context)
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES do MatrixNodeAction.input(quiet_screen, 0, quiet_context) end
for frame = 1, 240 do MatrixNodeAction.input(quiet_screen, 0, quiet_context); assert((quiet_state.ic_scheduler.actions_started or 0) == 0, "no-alert production IC waits through frame " .. frame) end
MatrixNodeAction.input(quiet_screen, 0, quiet_context)
assert(quiet_state.ic_scheduler.actions_started == 1 and quiet_state.ic_scheduler.last_action_kind == "passive", "no-alert production IC probes on frame 241 independent of player input")
local concurrent_screen, concurrent_state, concurrent_context = make_cpu_node(MatrixRules.ACTIVE, function() return 0 end)
concurrent_state.ic_scheduler = IcScheduler.new(); concurrent_state.ic_scheduler.node_id = concurrent_state.current_node; IcScheduler.program_result(concurrent_state.ic_scheduler); concurrent_state.ic_scheduler.pending_attack = {}; IcScheduler.begin_attack_animation(concurrent_state.ic_scheduler)
concurrent_state.program_refresh = { stage = E.MatrixProgramRefresh.READY_STAGE, ready = true }
MatrixNodeAction.input(concurrent_screen, E.Pad.A, concurrent_context)
for _ = 1, 5 do MatrixNodeAction.input(concurrent_screen, 0, concurrent_context) end
assert(concurrent_screen.pending_combat_program.frames == 5 and concurrent_state.ic_scheduler.action_phase_frame == 6 and concurrent_state.ic_scheduler.action_frames_remaining == E.MatrixIcPhaseFrames.IC_FLASH - 6 and concurrent_state.realtime_frame == 6 and concurrent_state.program_refresh.elapsed_frames == 5, "IC action, player Attack, refresh, and Matrix frame clocks advance together")
print("matrix_ic_scheduler_tests: production hit/miss phases, phase-3 damage, passive alert, and persona dump pass")
