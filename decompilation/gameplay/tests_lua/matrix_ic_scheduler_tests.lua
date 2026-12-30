package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local MatrixRules = require("menu.rules.matrix"); local IcScheduler = require("menu.rules.matrix_ic_scheduler")
local MatrixSession = require("menu.matrix_session"); local MatrixNodeAction = require("menu.screens.matrix_node_action")
local MatrixCombat = require("menu.rules.matrix_combat"); local DeckRules = require("menu.rules.deck")
local NodePulse = require("menu.rules.matrix_node_pulse"); local MatrixHud = require("menu.rules.matrix_hud"); for condition, expected in pairs({ [10] = { 28, 8 }, [2] = { 6, 24 }, [0] = { 0, 24 } }) do local meter = MatrixHud.condition_meter(condition); assert(meter.x == 51 and meter.y == 186 and meter.width == 2 and meter.height == 28 and meter.filled_rows == expected[1] and meter.empty_color == 0x0222 and meter.edge_x == 48 and meter.edge_y == 184 and meter.edge_width == 8 and meter.edge_height == expected[2], "ROM persona condition meter geometry/fill for condition " .. condition) end
local MatrixIcVisualFacts = require("data.matrix_ic_visuals")
local ic_presence_probe = { current_node = 0,
    nodes = { [0] = { ic_condition = 1, ic_code = E.MatrixIcComboId.COMBO_0E } } }
assert(MatrixSession.current_node_has_live_ic(ic_presence_probe), "a valid positive-condition IC keeps the combat view live")
ic_presence_probe.nodes[0].ic_condition = 0
assert(not MatrixSession.current_node_has_live_ic(ic_presence_probe), "a depleted IC no longer keeps the combat view live")
ic_presence_probe.nodes[0].ic_condition = 0x80
assert(not MatrixSession.current_node_has_live_ic(ic_presence_probe), "a signed-inactive IC condition no longer keeps the combat view live")
local node = { ic_reaction = 15 }
local function assert_clock_wait(clock, alert, frames, message)
    for frame = 1, frames do assert(not IcScheduler.tick(clock, node, alert), message .. frame) end
end
local scheduler = IcScheduler.new()
assert_clock_wait(scheduler, MatrixRules.ACTIVE, 400, "IC remains idle before the first program start at frame ")
assert(IcScheduler.start_encounter(scheduler), "first program start arms IC combat")
assert(not IcScheduler.start_encounter(scheduler), "later program starts do not restart the IC interval")
assert_clock_wait(scheduler, MatrixRules.ACTIVE, 200, "first active IC action waits through frame ")
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "first active IC action starts on frame 201 after the result")
local no_alert_clock = IcScheduler.new()
IcScheduler.start_encounter(no_alert_clock)
assert_clock_wait(no_alert_clock, MatrixRules.NONE, 240, "no-alert IC waits through frame ")
assert(IcScheduler.tick(no_alert_clock, node, MatrixRules.NONE), "reaction-15 IC starts on frame 241 with no alert")
IcScheduler.begin_action(scheduler)
assert_clock_wait(scheduler, MatrixRules.ACTIVE, 277, "next active IC action waits through start-to-start frame ")
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "later active IC actions start exactly 278 frames apart")
IcScheduler.start_encounter(scheduler)
IcScheduler.begin_action(scheduler)
assert_clock_wait(scheduler, MatrixRules.ACTIVE, 277, "third active IC action waits through start-to-start frame ")
assert(IcScheduler.tick(scheduler, node, MatrixRules.ACTIVE), "active IC cadence remains 278 frames after the second action")
local passive = IcScheduler.new()
IcScheduler.start_encounter(passive)
assert_clock_wait(passive, MatrixRules.PASSIVE, 220, "passive probe waits through frame ")
assert(IcScheduler.tick(passive, node, MatrixRules.PASSIVE), "passive IC reaches its probe interval")
assert(passive.action_phase == IcScheduler.IDLE_PHASE, "passive IC probe does not start an animation phase")
local function verify_attack_phase_timeline(hit, boundaries, final_frame)
    local action = IcScheduler.new()
    IcScheduler.begin_attack_animation(action)
    local seen = {}
    local resolver_frame
    for frame = 1, final_frame do
        local active, phase, changed = IcScheduler.advance_attack_animation(action, function() resolver_frame = frame; return hit, { test_hit = hit } end)
        if changed then seen[#seen + 1] = { frame = frame, phase = phase } end
        if frame < 60 then
            assert(action.attack_event == nil, "IC attack is not resolved before the projectile completes")
        end
        assert(active == (frame < final_frame), "IC animation active state matches its final frame")
    end
    assert(#seen == #boundaries, "IC animation has the expected number of phase boundaries")
    for index, boundary in ipairs(boundaries) do
        assert(seen[index].frame == boundary.frame and seen[index].phase == boundary.phase, "IC phase boundary " .. index .. " matches ROM timing")
    end
    assert(action.action_phase == IcScheduler.IDLE_PHASE and action.action_frames_remaining == 0, "IC animation returns to idle on its terminal frame")
    assert(resolver_frame == 60, "IC attack resolves exactly when the projectile ends")
end
verify_attack_phase_timeline(true, {{ frame = 30, phase = E.MatrixIcActionPhase.PROJECTILE }, { frame = 60, phase = E.MatrixIcActionPhase.DAMAGE }, { frame = 68, phase = E.MatrixIcActionPhase.HIT_POSE }, { frame = 84, phase = E.MatrixIcActionPhase.IDLE }}, 84)
verify_attack_phase_timeline(false, {{ frame = 30, phase = E.MatrixIcActionPhase.PROJECTILE }, { frame = 60, phase = E.MatrixIcActionPhase.MISS_RETURN }, { frame = 76, phase = E.MatrixIcActionPhase.IDLE }}, 76)
local Spark = E.MatrixPlaneATileEffectFrame; local spark_phases = E.MatrixIcActionPhase; local Feedback = require("menu.rules.matrix_ic_attack_feedback")
local spark_rows = { {1, spark_phases.PROJECTILE, 25, 0, Spark.SPARK_1}, {1, spark_phases.PROJECTILE, 27, 0, Spark.SPARK_2}, {1, spark_phases.PROJECTILE, 29, 0, Spark.SPARK_1}, {1, spark_phases.DAMAGE, 0, 0, Spark.SPARK_1}, {1, spark_phases.DAMAGE, 2, 0, Spark.NONE}, {1, spark_phases.IDLE, 0, 15, Spark.SPARK_1}, {1, spark_phases.IDLE, 0, 17, Spark.SPARK_2}, {1, spark_phases.IDLE, 0, 22, Spark.NONE}, {2, spark_phases.PROJECTILE, 25, 0, Spark.NONE} }
for _, row in ipairs(spark_rows) do assert(select(1, Feedback.plane_a_spark({ actions_started = row[1], action_phase = row[2], action_phase_frame = row[3], interval_frames = row[4] })) == row[5], "ROM t_kdmg Plane-A spark follows first-action age") end
local function roll_sequence(values)
    local index = 0
    return function() index = index + 1; return values[index] or 0 end
end
local function fixed(value) return function() return value end end
local function idle_frames(screen, ctx, count, final_buttons)
    for frame = 1, count do MatrixNodeAction.input(screen, frame == count and (final_buttons or 0) or 0, ctx) end
end
local function checked_frames(screen, ctx, count, condition, message)
    for frame = 1, count do MatrixNodeAction.input(screen, 0, ctx); assert(condition(frame), message:format(frame)) end
end
local function arm_with_attack(screen, ctx)
    MatrixNodeAction.input(screen, E.Pad.A, ctx); idle_frames(screen, ctx, E.MatrixProgramTiming.RESULT_FRAMES)
end
local function make_cpu_node(alert, roll, persona_condition, d81c, initial_node_id, traversal_view)
    local record = {
        mpcp = 6, hardening = 2, response = 1,
        persona = { [0] = 4, [1] = 4, [2] = 4, [3] = 4 },
        persona_condition = persona_condition or 10,
        ratings = { [0] = 5 }, active = { [0] = MatrixCombat.PROGRAM.ATTACK },
    }
    local slots = { [0] = { status = DeckRules.READY, phase = 1 } }
    local runner = {
        attributes = { quickness = d81c or 6, intelligence = d81c or 6 },
        skills = { computer = 6 }, physical = 10, karma = 0,
    }
    local party = { [0] = runner }
    local world = { karma_counter = 0, passive_ic_counter = 0 }
    local game = setmetatable({
        source_random_bound = function(bound) return bound and bound > 0 and (9 % bound) or 9 end,
        matrix_alert_random_bound = fixed(9),
        deck_record = fixed(record), deck_slots = fixed(slots),
        deck_commit = function() end, party = fixed(party), active_slot = fixed(0),
        commit_party = function() end, matrix_world_state = fixed(world),
        commit_matrix_world_state = function(update)
            for key, value in pairs(update) do world[key] = value end
        end,
        roll_successes = roll,
    }, { __index = function() return function() return nil end end })
    local started, state = MatrixSession.begin(0, nil, initial_node_id or 4, nil, false, not traversal_view and 4 or nil)
    assert(started and state, "System 0 CPU fixture starts")
    assert(state.nodes[4].ic_reaction == 15 and state.nodes[4].ic_code == E.MatrixIcComboId.COMBO_0E,
           "CPU node 4 is the ROM Barrier+Killer combo with reaction 15")
    state.alert = alert
    local active_type = MatrixRules.ic_type(state.nodes[4], MatrixRules.ACTIVE, true, true)
    local passive_type = MatrixRules.ic_type(state.nodes[4], MatrixRules.PASSIVE, true, true)
    assert(MatrixCombat.ic_kind(active_type, MatrixRules.ACTIVE) == "attack" and MatrixCombat.ic_kind(passive_type, MatrixRules.PASSIVE) == "passive",
           "combo 14 selects Killer at Active and Barrier at Passive alert")
    local screen = MatrixNodeAction.new({ matrix_state = state, traversal_view = traversal_view })
    local ctx = { game = game, redraw = function() end }
    MatrixNodeAction.enter(screen, ctx)
    assert(state.alert == alert, "Matrix entry preserves the requested fixture alert")
    return screen, state, ctx, record
end
local function settle_world_entry(screen, ctx)
    for _ = 1, 700 do
        if not screen.world_entry_pending and not screen.arrival_view_frames then break end
        MatrixNodeAction.input(screen, 0, ctx)
    end
end
local unknown_screen, unknown_state, unknown_context = make_cpu_node(MatrixRules.ACTIVE, roll_sequence({ 0, 6, 0 }), nil, 6, nil, true)
settle_world_entry(unknown_screen, unknown_context)
assert(MatrixSession.current_node_analysis_level(unknown_state) == E.MatrixNodeKnowledge.UNKNOWN and
       MatrixSession.traversal_view(unknown_state).ice_label == " Ice Unknown  " and
       MatrixSession.traversal_view(unknown_state).file_class_label == "     ???",
       "live IC combat starts with the ROM's unknown HUD label")
arm_with_attack(unknown_screen, unknown_context)
idle_frames(unknown_screen, unknown_context, 200); MatrixNodeAction.input(unknown_screen, 0, unknown_context)
assert(unknown_state.ic_scheduler.last_action_kind == "attack" and unknown_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IC_FLASH and
       MatrixSession.current_node_analysis_level(unknown_state) == E.MatrixNodeKnowledge.UNKNOWN and MatrixSession.traversal_view(unknown_state).ice_label == " Ice Unknown  ",
       "armed IC attacks while its HUD analysis remains unknown")
local attack_roll_calls = 0
local no_ic_screen, no_ic_state, no_ic_context = make_cpu_node(MatrixRules.ACTIVE, function() return 6 end, nil, 1)
no_ic_state.nodes[4].ic_condition = 0
assert(not MatrixSession.current_node_has_live_ic(no_ic_state), "depleted IC selects the node-menu input path")
no_ic_screen.traversal_view = true
MatrixNodeAction.child_returned(no_ic_screen, {}, { matrix_resumed = true }, no_ic_context)
assert(no_ic_screen.matrix_traversal_view == nil and #no_ic_screen.labels > 0,
       "a settled no-IC traversal publishes the node-menu panel, not combat view")
MatrixNodeAction.input(no_ic_screen, E.Pad.A, no_ic_context)
assert(no_ic_screen.pending_combat_program == nil and no_ic_screen.active_program_status_label ~= "Attacking... ", "A at a no-IC node cannot fire the slotted Attack program")
local hop_screen, hop_state, hop_context = make_cpu_node(MatrixRules.NONE, function(dice) return dice >= 6 and dice or 0 end, nil, 10, 0, true)
settle_world_entry(hop_screen, hop_context)
MatrixNodeAction.input(hop_screen, E.Pad.A, hop_context)
assert(hop_state.phase == "link_select", "SAN Enter System opens through pad input")
MatrixNodeAction.input(hop_screen, E.Pad.C, hop_context)
settle_world_entry(hop_screen, hop_context)
assert(hop_state.current_node == 4 and MatrixSession.current_node_has_live_ic(hop_state), "SAN pad hop reaches CPU with its live IC")
MatrixNodeAction.input(hop_screen, E.Pad.A, hop_context)
assert(hop_screen.pending_combat_program and hop_screen.active_program_status_label == "Attacking... ", "ready Test Deck Attack starts at the CPU")
for _ = 1, E.MatrixProgramTiming.RESULT_FRAMES - 1 do MatrixNodeAction.input(hop_screen, 0, hop_context) end
assert(hop_screen.pending_combat_program.frames == 62 and hop_state.nodes[4].ic_condition == 10, "production hop Attack remains unresolved through frame 62")
MatrixNodeAction.input(hop_screen, 0, hop_context)
assert(not hop_screen.pending_combat_program and hop_state.nodes[4].ic_condition < 10, "production hop Attack resolves on frame 63 and damages the IC")
for _ = 1, 4 do if hop_state.nodes[4].ic_condition <= 0 then break end; idle_frames(hop_screen, hop_context, 140); assert(hop_state.program_refresh.ready, "Test Deck refresh is ready for the next Attack"); MatrixNodeAction.input(hop_screen, E.Pad.A, hop_context); idle_frames(hop_screen, hop_context, E.MatrixProgramTiming.RESULT_FRAMES) end
assert(hop_state.nodes[4].ic_condition == 0, "repeated production Attack crashes the live CPU IC")
local derez_random_calls = 0
hop_context.game.source_random_bound = function(bound)
    derez_random_calls = derez_random_calls + 1
    return bound - 1
end
for _ = 1, MatrixIcVisualFacts.crash_frames + 1 do MatrixNodeAction.input(hop_screen, 0, hop_context) end
local first_derez_view = MatrixSession.traversal_view(hop_state)
assert(first_derez_view.ic_exit_phase == E.MatrixIcExitPhase.DIVE and first_derez_view.persona_pose == E.MatrixPersonaPose.DIVE and first_derez_view.persona_asset_frame == E.MatrixPersonaAsset.DIVE_1, "ROM IC-win dissolve begins from the DIVE_1 pose")
local expected_derez_masks = { 0, 0x80, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC, 0xFE }
for row = 0, MatrixIcVisualFacts.win_derez.band_rows - 1 do
    assert(first_derez_view.persona_derez_row_masks[row + 1] == expected_derez_masks[math.floor(row / 4) + 1], "ROM derez row mask keeps the selected bit count at row " .. row)
end
for scanline = MatrixIcVisualFacts.win_derez.first_scanline, MatrixIcVisualFacts.win_derez.last_scanline do
    local derez_view = MatrixSession.traversal_view(hop_state)
    assert(derez_view.ic_exit_phase == E.MatrixIcExitPhase.DIVE and derez_view.persona_derez_scanline == scanline and #derez_view.persona_derez_row_masks == MatrixIcVisualFacts.win_derez.band_rows, "ROM IC-win dissolve scanline " .. scanline)
    MatrixNodeAction.input(hop_screen, 0, hop_context)
end
local sweep_frames = MatrixIcVisualFacts.win_derez.last_scanline - MatrixIcVisualFacts.win_derez.first_scanline + 1
assert(derez_random_calls == sweep_frames * MatrixIcVisualFacts.win_derez.band_rows, "ROM derez samples one mask for each row in every sweep frame")
idle_frames(hop_screen, hop_context, MatrixIcVisualFacts.win_derez.dive_frames - sweep_frames + MatrixIcVisualFacts.win_derez.wipe_frames)
assert(not hop_state.ic_exit and not hop_screen.matrix_traversal_view and #hop_screen.labels > 0, "ROM kill opens the node menu after its dive and wipe")
MatrixNodeAction.input(hop_screen, E.Pad.A, hop_context); assert(hop_state.phase == "goto", "CPU Go To Node leaves the crashed node through pad input")
MatrixNodeAction.input(hop_screen, E.Pad.C, hop_context); settle_world_entry(hop_screen, hop_context); assert(hop_state.current_node == 0, "Go To Node reaches SAN through the ROM map links")
MatrixNodeAction.input(hop_screen, E.Pad.A, hop_context); MatrixNodeAction.input(hop_screen, E.Pad.C, hop_context); settle_world_entry(hop_screen, hop_context)
assert(hop_state.current_node == 4 and hop_state.nodes[4].ic_condition == 0 and not MatrixSession.current_node_has_live_ic(hop_state) and not hop_screen.pending_combat_program, "re-entering crashed CPU keeps the IC down and does not restart combat")
local fire_screen, fire_state, fire_context = make_cpu_node(MatrixRules.ACTIVE, function() attack_roll_calls = attack_roll_calls + 1; return 6 end, nil, 1)
fire_screen.traversal_view = true
local live_node_action_row = fire_screen.row
MatrixNodeAction.input(fire_screen, E.Pad.DOWN, fire_context)
assert(fire_screen.row == live_node_action_row and fire_screen.pending_combat_program == nil, "live IC combat input does not navigate node-menu actions")
MatrixNodeAction.input(fire_screen, E.Pad.A, fire_context)
assert(fire_screen.active_program_status_label == "Attacking... " and
       attack_roll_calls == 0 and fire_state.program_refresh.stage == 0 and
       fire_state.program_refresh.interval == 18 and
       fire_screen.matrix_traversal_view.program_attack_frame == 0 and
       fire_screen.matrix_traversal_view.persona_asset_frame == E.MatrixPersonaAsset.COMBAT_BACK and
       fire_screen.matrix_traversal_view.program_attack_beam_step == E.MatrixProgramAnimation.NO_BEAM,
       "Attack fire starts status/result delay and the ROM Response-1 refresh clock")
for frame = 1, 62 do
    MatrixNodeAction.input(fire_screen, 0, fire_context)
    local expected_stage = frame < E.MatrixProgramRefresh.FIRST_STAGE_FRAMES and 0 or 1 + ((frame - E.MatrixProgramRefresh.FIRST_STAGE_FRAMES) // fire_state.program_refresh.interval)
    -- ROM t_atk1: exact windup at +1/+5/+10/+15/+17; four beam sets ping-pong from +17.
    local A = E.MatrixPersonaAsset
    local expected_pose = frame < 5 and A.ATTACK_STEP_1 or frame < 10 and A.ATTACK_STEP_2 or frame < 15 and A.ATTACK_STEP_3 or frame < 17 and A.ATTACK_STEP_2 or A.ATTACK_STEP_3
    local expected_beam = frame < 17 and E.MatrixProgramAnimation.NO_BEAM or ({0, 1, 2, 3, 2, 1})[((frame - 16) // 4) % 6 + 1]
    local expected_roll_calls = frame >= E.MatrixProgramAnimation.PROJECTILE_START_FRAME and 2 or 0
    assert(attack_roll_calls == expected_roll_calls and
           fire_screen.active_program_status_label == "Attacking... " and
           fire_state.program_refresh.stage == expected_stage and
           fire_screen.matrix_traversal_view.program_attack_frame == frame and
           fire_screen.matrix_traversal_view.persona_asset_frame == expected_pose and
           fire_screen.matrix_traversal_view.program_attack_beam_step ==
               expected_beam,
           "Attack/refresh boundary is correct at fire frame " .. (frame + 1))
    if frame == E.MatrixProgramRefresh.FIRST_STAGE_FRAMES then
        assert(fire_state.program_refresh.timer == 17,
               "Test Deck refresh reloads the measured 17-frame countdown")
    end
end
MatrixNodeAction.input(fire_screen, 0, fire_context)
assert(attack_roll_calls == 2 and
       fire_screen.matrix_traversal_view.program_attack_frame ==
           E.MatrixProgramTiming.INACTIVE_FRAME and
       fire_screen.matrix_traversal_view.program_attack_beam_step ==
           E.MatrixProgramAnimation.ATTACK_BEAM_RETURN,
       "Attack resolves only on fire frame 63")
IcScheduler.stop_combat(fire_state.ic_scheduler)
local first_attack_result_label = fire_screen.active_program_status_label
idle_frames(fire_screen, fire_context, 57)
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
idle_frames(fire_screen, fire_context, 79)
assert(fire_state.program_refresh.stage == 11,
       "Response-1 refresh remains at 11 immediately before stage 12")
MatrixNodeAction.input(fire_screen, 0, fire_context)
MatrixNodeAction.input(fire_screen, 0, fire_context)
assert(fire_state.program_refresh.stage == 12 and not fire_state.program_refresh.ready,
       "refresh reaches stage 12 at +202 before the ready flag")
MatrixNodeAction.input(fire_screen, 0, fire_context)
assert(fire_state.program_refresh.ready,
       "refresh sets ready at +203")
idle_frames(fire_screen, fire_context, 2)
MatrixNodeAction.input(fire_screen, E.Pad.A, fire_context)
assert(fire_screen.pending_combat_program ~= nil and
       fire_screen.active_program_status_label == "Attacking... " and
       fire_state.program_refresh.stage == 0,
       "Attack becomes available when the refresh clock reaches stage 12")
for frame = 1, E.MatrixProgramTiming.RESULT_FRAMES - 1 do
    MatrixNodeAction.input(fire_screen, 0, fire_context)
    local expected_roll_calls = rolls_before_gated_press + (frame >= E.MatrixProgramAnimation.PROJECTILE_START_FRAME and 2 or 0)
    assert(attack_roll_calls == expected_roll_calls and fire_screen.active_program_status_label == "Attacking... ", "second Attack result is not applied through frame 62")
end
MatrixNodeAction.input(fire_screen, 0, fire_context)
assert(attack_roll_calls == rolls_before_gated_press + 2,
       "second Attack resolves on frame 63 after the refresh gate")
local miss_screen, miss_state, miss_context, miss_record = make_cpu_node(MatrixRules.ACTIVE, roll_sequence({ 0, 1, 2 }), nil, 6, nil, true)
idle_frames(miss_screen, miss_context, 400)
assert(not miss_state.ic_scheduler.combat_started and (miss_state.ic_scheduler.actions_started or 0) == 0,
       "production CPU node remains idle before the first program result")
MatrixNodeAction.input(miss_screen, E.Pad.A, miss_context)
checked_frames(miss_screen, miss_context, E.MatrixProgramTiming.RESULT_FRAMES - 1,
    function() return not miss_state.ic_scheduler.combat_started and miss_state.ic_visual.armed_at == nil and MatrixSession.traversal_view(miss_state).ic_asset_mode == -1 end,
    "first Attack keeps the IC unknown until result frame %d")
MatrixNodeAction.input(miss_screen, 0, miss_context)
assert(miss_state.ic_scheduler.combat_started and miss_state.ic_visual.armed_at == miss_state.realtime_frame and MatrixSession.traversal_view(miss_state).ic_asset_mode == -1,
       "Attack result arms the IC clock while still drawing Unknown")
MatrixNodeAction.input(miss_screen, 0, miss_context)
assert(MatrixSession.traversal_view(miss_state).ic_asset_mode == E.MatrixWorldEffectMode.MODE_02,
       "real IC type appears one VBlank after the Attack result")
checked_frames(miss_screen, miss_context, 199,
    function() return (miss_state.ic_scheduler.actions_started or 0) == 0 end,
    "production IC waits through frame %d after result")
MatrixNodeAction.input(miss_screen, 0, miss_context)
assert(miss_state.ic_scheduler.actions_started == 1 and
       miss_state.ic_scheduler.last_action_kind == "attack" and
       miss_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IC_FLASH,
       "production active IC starts on frame 201 after the result")
checked_frames(miss_screen, miss_context, 59,
    function(frame) return miss_record.persona_condition == 10 end,
    "miss path leaves persona unchanged before phase 3 frame %d")
MatrixNodeAction.input(miss_screen, 0, miss_context)
assert(miss_record.persona_condition == 10 and
       miss_state.ic_scheduler.attack_event.dodged and
       miss_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.MISS_RETURN,
       "production evasion sets the miss branch at +60 without persona damage")
idle_frames(miss_screen, miss_context, 16)
assert(miss_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IDLE,
       "production miss animation returns to idle at +76")
checked_frames(miss_screen, miss_context, 200,
    function(frame) return miss_state.ic_scheduler.actions_started == 1 end,
    "production next miss turn waits through 200 idle interval frames")
MatrixNodeAction.input(miss_screen, 0, miss_context)
assert(miss_state.ic_scheduler.actions_started == 2,
       "production miss cadence repeats at the ROM's 277-frame interval")
local hit_screen, hit_state, hit_context, hit_record = make_cpu_node(MatrixRules.ACTIVE, roll_sequence({ 0, 6, 0, 4, 0 }))
arm_with_attack(hit_screen, hit_context); idle_frames(hit_screen, hit_context, 200); MatrixNodeAction.input(hit_screen, 0, hit_context)
assert(hit_state.ic_scheduler.actions_started == 1, "production hit fixture begins its first IC turn 201 frames after the result")
local hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_action_phase == E.MatrixIcActionPhase.IC_FLASH and hit_view.persona_condition == 10 and hit_view.ic_attack_effect_frame == -1,
    "ROM charge begins with the original IC sprite and intact persona")
idle_frames(hit_screen, hit_context, 1); hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_attack_effect_frame == E.MatrixIcAttackSprite.CHARGE and hit_view.ic_attack_effect_x == 156 and hit_view.ic_attack_effect_y == 74,
    "ROM f698 publishes the small charge sprite at its captured origin")
checked_frames(hit_screen, hit_context, 29, function(frame) return hit_record.persona_condition == 10 end,
    "production hit leaves persona unchanged during flash frame %d")
hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_action_phase == E.MatrixIcActionPhase.PROJECTILE and hit_view.ic_attack_effect_frame == E.MatrixIcAttackSprite.SMALL and hit_view.ic_attack_effect_x == 166 and hit_view.ic_attack_effect_y == 72,
    "ROM f727 publishes the projectile sprite at the IC origin")
idle_frames(hit_screen, hit_context, 1); hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_attack_effect_frame == E.MatrixIcAttackSprite.PROJECTILE_LARGE and hit_view.ic_attack_effect_x == 156 and hit_view.ic_attack_effect_y == 66 and hit_view.ic_attack_effect_flip_x,
    "ROM f728 switches to the flipped large projectile sprite")
idle_frames(hit_screen, hit_context, 14); hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_action_phase == E.MatrixIcActionPhase.PROJECTILE and hit_view.ic_attack_effect_y > 72 and hit_view.ic_attack_effect_y < 116,
    "captured projectile table advances toward the persona")
idle_frames(hit_screen, hit_context, 14); MatrixNodeAction.input(hit_screen, 0, hit_context)
assert(hit_record.persona_condition == 6 and hit_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.DAMAGE,
    "production IC applies 10-to-6 damage on phase-3 frame +60")
hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.ic_action_phase == E.MatrixIcActionPhase.DAMAGE and hit_view.persona_condition == 6 and hit_view.ic_attack_effect_frame == E.MatrixIcAttackSprite.LARGE and hit_view.ic_attack_effect_x == 145 and hit_view.ic_attack_effect_y == 116 and hit_view.ic_attack_effect_flip_x,
    "traversal view publishes persona health and the ROM f757 impact sprite")
idle_frames(hit_screen, hit_context, 8)
assert(hit_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.HIT_POSE, "production hit pose starts at +68")
hit_view = MatrixSession.traversal_view(hit_state)
assert(hit_view.persona_pose == E.MatrixPersonaPose.HIT_RECOIL and hit_view.persona_asset_frame == E.MatrixPersonaAsset.HIT_RECOIL and hit_view.ic_attack_effect_frame == -1,
    "production hit-pose phase publishes the captured recoil sprite")
idle_frames(hit_screen, hit_context, 16)
assert(hit_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.IDLE, "production hit animation returns to idle at +84"); assert(MatrixSession.traversal_view(hit_state).persona_asset_frame == E.MatrixPersonaAsset.DAMAGED_IDLE and MatrixSession.traversal_view(hit_state).persona_pose == E.MatrixPersonaPose.DAMAGED_IDLE, "ROM f781 damaged persona pose persists after the recoil window")
checked_frames(hit_screen, hit_context, 200, function() return hit_state.ic_scheduler.actions_started == 1 end,
    "production hit interval waits through 200 idle frames")
MatrixNodeAction.input(hit_screen, 0, hit_context)
assert(hit_state.ic_scheduler.actions_started == 2, "production hit cadence repeats at the ROM's 285-frame interval")
idle_frames(hit_screen, hit_context, 60, E.Pad.A)
assert(hit_record.persona_condition == 4 and
       hit_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.DAMAGE and hit_screen.pending_combat_program and hit_screen.pending_combat_program.program == MatrixCombat.PROGRAM.ATTACK,
       "production attack input remains available on the incoming-hit frame")
local dump_screen, dump_state, dump_context, dump_record = make_cpu_node(MatrixRules.ACTIVE, roll_sequence({ 0, 10, 0, 10, 0 }), 10)
dump_record.mpcp = 1; dump_record.persona[0], dump_record.persona[1] = 1, 1; dump_state.nodes[4].ic_rating2 = 8
arm_with_attack(dump_screen, dump_context)
idle_frames(dump_screen, dump_context, 200); MatrixNodeAction.input(dump_screen, 0, dump_context)
idle_frames(dump_screen, dump_context, 60)
assert(dump_record.persona_condition == 2 and MatrixRules.ic_rating(dump_state.nodes[4], MatrixRules.ACTIVE) == 10 and dump_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.DAMAGE, "rating-10 Killer deals 8 damage to the weak deck at first impact")
idle_frames(dump_screen, dump_context, 285)
assert(dump_record.persona_condition == 0 and dump_state.ic_scheduler.action_phase == E.MatrixIcActionPhase.DAMAGE, "second rating-10 Killer hit dumps the persona at the ROM impact interval")
local fatal_impact = MatrixSession.traversal_view(dump_state); assert(fatal_impact.ic_attack_effect_frame == E.MatrixIcAttackSprite.LARGE and fatal_impact.ic_attack_effect_x == 151 and fatal_impact.ic_attack_effect_y == 116 and not fatal_impact.ic_attack_effect_flip_x, "ROM t_kdmg f1082 fatal impact uses its unflipped SAT origin")
assert(dump_state.persona_dump and dump_state.persona_dump.phase == E.MatrixIcDumpPhase.STATIC_NOISE and dump_state.persona_dump.frame == 0 and MatrixSession.traversal_view(dump_state).hud_visible, "ROM f1082 keeps the HUD visible on the fatal impact frame"); local dump_world_frame, dump_ic_frame = dump_state.realtime_frame, MatrixSession.traversal_view(dump_state).ic_asset_frame; idle_frames(dump_screen, dump_context, 1); checked_frames(dump_screen, dump_context, 2, function(frame) return dump_state.persona_dump.frame == frame + 1 and MatrixSession.traversal_view(dump_state).persona_asset_frame == E.MatrixPersonaAsset.DUMP_STATIC_OVERLAY end, "captured dump SAT overlay at initial frame %d"); idle_frames(dump_screen, dump_context, 21)
assert(dump_state.realtime_frame == dump_world_frame + 24 and MatrixSession.traversal_view(dump_state).ic_asset_frame ~= dump_ic_frame and MatrixSession.traversal_view(dump_state).persona_asset_frame == E.MatrixPersonaAsset.DAMAGED_IDLE, "Matrix clocks and fatal-hit pose continue through the persona dump"); assert(dump_state.persona_dump and dump_state.persona_dump.phase == E.MatrixIcDumpPhase.STATIC_NOISE and dump_state.persona_dump.frame == 24 and MatrixSession.traversal_view(dump_state).hud_visible, "the HUD remains visible while the IC hit pose advances")
checked_frames(dump_screen, dump_context, 35, function(frame) local view, dump_frame = MatrixSession.traversal_view(dump_state), frame + 24; local overlay = (dump_frame >= 28 and dump_frame <= 35) or (dump_frame >= 44 and dump_frame <= 51); return dump_state.persona_dump.phase == E.MatrixIcDumpPhase.STATIC_NOISE and dump_state.persona_dump.frame == dump_frame and view.persona_asset_frame == (overlay and E.MatrixPersonaAsset.DUMP_STATIC_OVERLAY or E.MatrixPersonaAsset.DAMAGED_IDLE) end, "static-noise service frame %d remains visible")
MatrixNodeAction.input(dump_screen, 0, dump_context)
assert(dump_state.persona_dump.phase == E.MatrixIcDumpPhase.STATIC_HOLD and dump_state.persona_dump.frame == 60 and MatrixSession.traversal_view(dump_state).persona_asset_frame == E.MatrixPersonaAsset.DUMP_STATIC_OVERLAY and MatrixSession.traversal_view(dump_state).hud_visible, "the final static frame and HUD hold their ROM state at the 60-frame service boundary")
checked_frames(dump_screen, dump_context, 11, function(frame) local view = MatrixSession.traversal_view(dump_state); local dump_frame = frame + 60; return dump_state.persona_dump.phase == E.MatrixIcDumpPhase.STATIC_HOLD and dump_state.persona_dump.frame == dump_frame and view.persona_asset_frame == E.MatrixPersonaAsset.DUMP_STATIC_OVERLAY and view.hud_visible == (dump_frame < 71) end, "static-hold HUD and SAT overlay match ROM through dump frame %d"); local dump_view, dump_node, dump_status = MatrixSession.traversal_view(dump_state), MatrixSession.current_node(dump_state), MatrixSession.node_status(dump_state); local expected_dump_window = NodePulse.view(dump_state.realtime_frame, dump_node.security, dump_status.analysis_level, dump_status.palette_theme).pulse_window; assert(not dump_view.model_palette_animation_active and dump_view.persona_dump_palette_steps == 4, "static dump uses one shared fade when no node pulse is active"); for index = 1, 7 do assert(dump_view.model_pulse_window[index] == expected_dump_window[index], "static dump preserves base model ramp entry " .. index) end
MatrixNodeAction.input(dump_screen, 0, dump_context)
assert(dump_state.persona_dump.phase == E.MatrixIcDumpPhase.BLACK and dump_state.persona_dump.frame == 72, "the 54-frame logout transition follows the captured +71 frame")
checked_frames(dump_screen, dump_context, 53, function(frame) return dump_state.persona_dump.phase == E.MatrixIcDumpPhase.BLACK and dump_state.persona_dump.frame == frame + 72 end, "black dump frame %d stays in Matrix")
local dump_exit = MatrixNodeAction.input(dump_screen, 0, dump_context)
assert(dump_exit and dump_exit.transition == E.MenuTransition.EXIT and dump_exit.result.matrix_crash and dump_exit.result.matrix_dump_complete, "persona dump leaves Matrix after the 54-frame logout transition")
local passive_screen, passive_state, passive_context =
    make_cpu_node(MatrixRules.PASSIVE, roll_sequence({ 5, 0, 5 }))
arm_with_attack(passive_screen, passive_context)
idle_frames(passive_screen, passive_context, 220); MatrixNodeAction.input(passive_screen, 0, passive_context)
assert(passive_state.ic_scheduler.last_action_kind == "passive" and passive_state.ic_scheduler.action_phase == IcScheduler.IDLE_PHASE and
       passive_state.alert == MatrixRules.PASSIVE,
       "production Barrier probe has no animation before resolution")
idle_frames(passive_screen, passive_context, 221)
assert(passive_state.alert == MatrixRules.ACTIVE and
       passive_state.ic_scheduler.action_phase == IcScheduler.IDLE_PHASE,
       "production Barrier probe raises alert without animation")
local quiet_screen, quiet_state, quiet_context = make_cpu_node(MatrixRules.NONE, function() return 0 end); MatrixNodeAction.input(quiet_screen, E.Pad.A, quiet_context)
idle_frames(quiet_screen, quiet_context, E.MatrixProgramTiming.RESULT_FRAMES)
for frame = 1, 240 do MatrixNodeAction.input(quiet_screen, 0, quiet_context); assert((quiet_state.ic_scheduler.actions_started or 0) == 0, "no-alert production IC waits through result interval frame " .. frame) end
MatrixNodeAction.input(quiet_screen, 0, quiet_context)
assert(quiet_state.ic_scheduler.actions_started == 1 and quiet_state.ic_scheduler.last_action_kind == "passive", "no-alert production IC probes on frame 241 independent of player input")
local concurrent_screen, concurrent_state, concurrent_context = make_cpu_node(MatrixRules.ACTIVE, function() return 0 end)
concurrent_state.ic_scheduler = IcScheduler.new(); concurrent_state.ic_scheduler.node_id = concurrent_state.current_node; IcScheduler.start_encounter(concurrent_state.ic_scheduler); concurrent_state.ic_scheduler.pending_attack = {}; IcScheduler.begin_attack_animation(concurrent_state.ic_scheduler)
concurrent_state.program_refresh = { stage = E.MatrixProgramRefresh.READY_STAGE, ready = true }
MatrixNodeAction.input(concurrent_screen, E.Pad.A, concurrent_context)
idle_frames(concurrent_screen, concurrent_context, 5)
assert(concurrent_screen.pending_combat_program.frames == 5 and concurrent_state.ic_scheduler.action_phase_frame == 6 and concurrent_state.ic_scheduler.action_frames_remaining == E.MatrixIcPhaseFrames.IC_FLASH - 6 and concurrent_state.realtime_frame == 6 and concurrent_state.program_refresh.elapsed_frames == 5, "IC action, player Attack, refresh, and Matrix frame clocks advance together")
local pulse_windows = {
    { 0x0EEE, 0, 0, 0x0222, 0x0444, 0x0666, 0x0888 }, { 0x0AAA, 0x0EEE, 0, 0, 0x0222, 0x0444, 0x0666 },
    { 0x0888, 0x0AAA, 0x0EEE, 0, 0, 0x0222, 0x0444 }, { 0x0666, 0x0888, 0x0AAA, 0x0EEE, 0, 0, 0x0222 },
    { 0x0444, 0x0666, 0x0888, 0x0AAA, 0x0EEE, 0, 0 }, { 0x0222, 0x0444, 0x0666, 0x0888, 0x0AAA, 0x0EEE, 0 },
    { 0, 0x0222, 0x0444, 0x0666, 0x0888, 0x0AAA, 0x0EEE }, { 0, 0, 0x0222, 0x0444, 0x0666, 0x0888, 0x0AAA },
}
for frame, row in ipairs(pulse_windows) do local view = NodePulse.view(384 + frame - 1, 4, 0, 3, 384); assert(view.period == 99 and view.pulse_frame == frame - 1, "security-4 pulse cadence from IC appearance frame " .. frame); for index, value in ipairs(row) do assert(view.pulse_window[index] == value, "ROM pulse window frame " .. frame .. " entry " .. index) end end
local unknown = NodePulse.view(0, 4, 0, 3); local known = NodePulse.view(0, 4, 4, 3)
assert(unknown.palette_theme == 0 and known.palette_theme == 3 and unknown.palette_ramp[3] ~= known.palette_ramp[3], "unknown node uses grey ramp; revealed node uses its color");
print("matrix_ic_scheduler_tests: SAN-to-CPU hop, Attack result, crash, re-entry, IC feedback, pulse windows, palettes, and persona dump pass")
