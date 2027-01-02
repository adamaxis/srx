package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path; local E = require("enums")
local Session = require("menu.matrix_session"); local Screen = require("menu.screens.matrix_node_action")
local Rules = require("menu.rules.matrix"); local Hud, HudData = require("menu.rules.matrix_hud"), require("data.matrix_hud")
local FailedProgram, FailureData = require("menu.rules.matrix_combat"), require("data.matrix_failed_program")
local Deck = require("menu.rules.deck"); local A, P, S = E.MatrixPersonaAsset, E.MatrixProgramId, E.MatrixProgramStatus; for _, choice in ipairs({{ E.Pad.A, E.MatrixModeResult.ATTACK }, { E.Pad.B, E.MatrixModeResult.BALANCED }, { E.Pad.C, E.MatrixModeResult.DEFENSE }, { E.Pad.A | E.Pad.B, E.MatrixModeResult.ATTACK }, { E.Pad.B | E.Pad.C, E.MatrixModeResult.BALANCED }}) do assert(Session.program_mode_from_buttons(choice[1]) == choice[2], "ROM attack mode for controller input " .. choice[1]) end
local function fixture(program, alert, rolls, path_selector)
    local record = { mpcp = 6, hardening = 2, response = 1, load_io = 8, persona_condition = 5,
        persona = { [0] = 4, [1] = 4, [2] = 4, [3] = 4 }, ratings = { [program] = 4 }, active = { [0] = program } }
    local slots = { [0] = { status = Deck.READY, phase = 1 } }
    local party = { [0] = { attributes = { quickness = 6, intelligence = 6 }, skills = { computer = 6 }, physical = 10, karma = 0 } }
    local world, calls = { karma_counter = 0, passive_ic_counter = 0 }, 0
    local function fixed(value) return function() return value end end
    local game = setmetatable({ deck_record = fixed(record), deck_slots = fixed(slots), party = fixed(party), active_slot = fixed(0),
        deck_commit = function() end, commit_party = function() end, matrix_world_state = fixed(world),
        commit_matrix_world_state = function(update) for k, v in pairs(update) do world[k] = v end end,
        source_random_bound = function() return path_selector or 0 end, matrix_alert_random_bound = fixed(9),
        roll_successes = function() calls = calls + 1; return rolls[calls] or 0 end,
    }, { __index = function() return function() end end })
    local ok, state = Session.begin(0, nil, 4, nil, false, 0); assert(ok)
    state.alert = alert
    local screen, ctx = Screen.new({ matrix_state = state }), { game = game, redraw = function() end }
    Screen.enter(screen, ctx); screen.traversal_view = true
    return screen, state, ctx, record, slots, function() return calls end
end

local attack_paths, attack_results = dofile("research/tools/rom_research/fixtures/load_matrix_b_projectile_gpgx_trace.lua")
local function press(screen, ctx, button) Screen.input(screen, button or 0, ctx) end
for _, path in ipairs(attack_paths) do
    local screen, state, ctx, record, slots, rolls = fixture(P.ATTACK, Rules.ACTIVE, { 2, path.miss and 2 or 0 }, path.variant)
    press(screen, ctx, path.button)
    assert(state.mode == path.mode, path.mode_message)
    assert(not path.miss or rolls() == 0 and slots[0].phase == S.ATTACKING,
           "B miss result is not reported before its ROM result frame")
    for frame = 1, path.last_frame do
        press(screen, ctx)
        local view, expected = screen.matrix_traversal_view, path.trace[frame]
        assert(expected and view.program_effect_frame == expected.asset and view.program_effect_x == expected.x and view.program_effect_y == expected.y or not expected and view.program_effect_frame == -1, (expected and path.frame_message or path.inactive_message) .. frame)
        assert(slots[0].phase == (frame < path.result_frame and S.ATTACKING or path.result_state),
               path.result_message .. frame)
    end
    Session.finish(state)
end
local screen, state, ctx, record, slots, rolls = fixture(P.SLOW, Rules.ACTIVE, { 4, 0 })
local initial_reaction = state.nodes[4].ic_reaction
press(screen, ctx, E.Pad.A)
for frame = 1, 85 do
    press(screen, ctx)
    local view = screen.matrix_traversal_view
    local pose = frame < 5 and A.SLOW_STEP_1 or frame < 10 and A.SLOW_STEP_2 or frame < 15 and A.SLOW_STEP_3 or
        frame < 17 and A.SLOW_STEP_2 or frame <= 77 and A.SLOW_THROW_FIRST + frame - 17 or A.COMBAT_BACK
    assert(view.persona_asset_frame == pose, "Slow captured pose at +" .. frame); assert(view.persona_pose == (frame < 5 and E.MatrixPersonaPose.ATTACK_STEP_1 or frame < 10 and E.MatrixPersonaPose.ATTACK_STEP_2 or frame < 15 and E.MatrixPersonaPose.ATTACK_STEP_3 or frame < 17 and E.MatrixPersonaPose.ATTACK_STEP_2 or frame <= 77 and E.MatrixPersonaPose.SLOW_THROW or E.MatrixPersonaPose.COMBAT_BACK), "Slow semantic pose at +" .. frame)
    assert((view.program_effect_frame >= 0) == (frame >= 78), "Slow impact burst at +" .. frame); assert(screen.active_program_status_label == Session.program_status_label(frame < 76 and S.ATTACKING or S.HIT), "Slow status at +" .. frame)
    assert((rolls() > 0) == (frame >= 76), "Slow resolves only at +76, frame " .. frame)
    assert((state.nodes[4].ic_reaction < initial_reaction) == (frame >= 76), "Slow applies reaction damage at +76")
end
Session.finish(state); screen, state, ctx, record, slots, rolls = fixture(P.ATTACK, Rules.ACTIVE, { 2, 0 })
press(screen, ctx, E.Pad.A)
for frame = 1, 72 do
    press(screen, ctx)
    local view = screen.matrix_traversal_view
    local burst = frame < 64 or frame > 71 and -1 or frame < 66 and 0 or frame < 69 and 1 or 2
    if frame < 64 or frame > 71 then burst = -1 end
    if frame >= 17 and frame <= 63 then burst = 3 + ({ 0, 1, 2, 3, 2, 1 })[((frame - 16) // 4) % 6 + 1] end
    assert(view.program_effect_frame == burst, "Attack ROM burst frame at +" .. frame); assert(view.persona_pose == (frame < 5 and E.MatrixPersonaPose.ATTACK_STEP_1 or frame < 10 and E.MatrixPersonaPose.ATTACK_STEP_2 or frame < 15 and E.MatrixPersonaPose.ATTACK_STEP_3 or frame < 17 and E.MatrixPersonaPose.ATTACK_STEP_2 or frame < 65 and E.MatrixPersonaPose.ATTACK_STEP_3 or E.MatrixPersonaPose.COMBAT_BACK), "Attack semantic pose at +" .. frame)
    if frame == attack_results.A.hit.default.age then assert(rolls() == 2 and slots[0].phase == attack_results.A.hit.default.status, "Attack resolves on ROM result frame") end
    if frame == 65 then assert(view.persona_asset_frame == A.COMBAT_BACK, "Attack restores combat pose at +65") end
end
Session.finish(state)
screen, state, ctx, record, slots, rolls = fixture(P.MEDIC, Rules.ACTIVE, { 2 })
press(screen, ctx, E.Pad.A)
for frame = 1, 71 do
    press(screen, ctx)
    local view = screen.matrix_traversal_view
    assert(screen.active_program_status_label == Session.program_status_label(frame < 65 and S.RUNNING or S.LOADING), "Medic status at +" .. frame); assert(view.persona_pose == (frame < 71 and E.MatrixPersonaPose.BOTH_ARMS or E.MatrixPersonaPose.COMBAT_BACK), "Medic semantic pose at +" .. frame)
    assert(record.persona_condition == (frame < 65 and 5 or 7) and view.persona_condition == (frame < 65 and 5 or 7), "Medic heals and publishes persona condition at +65, frame " .. frame); assert((rolls() > 0) == (frame >= 65), "Medic rolls only at +65, frame " .. frame)
    if frame == 22 then assert(view.persona_asset_frame == A.MEDIC_GLOW_1, "Medic glow begins at +22") end
    if frame == 24 then assert(view.persona_asset_frame == A.MEDIC_GLOW_2, "Medic glow alternates at +24") end
    if frame == 65 then assert(slots[0].status == 0 and slots[0].phase == S.LOADING, "Medic enters the real reload at +65") end
    if frame == 71 then assert(view.persona_asset_frame == A.COMBAT_BACK, "Medic restores combat pose at +71") end
end
Session.finish(state)
screen, state, ctx, record, slots, rolls = fixture(P.DECEPTION, Rules.NONE, {})
press(screen, ctx, E.Pad.A)
assert(slots[0].phase == S.MASKING and not state.ic_scheduler.combat_started, "immune Deception starts its pose before arming")
press(screen, ctx)
assert(slots[0].phase == S.MASKING and not state.ic_scheduler.combat_started, "immune Deception has not resolved at +1")
press(screen, ctx)
assert(slots[0].phase == S.SYNTAX_ERROR and state.ic_scheduler.combat_started and rolls() == 0, "immune Deception reports SYNTAX ERROR and arms at +2")
Session.finish(state)
for selected = 0, 4 do local markers, flips = Hud.tile_rows(selected, 12); for slot = 0, 4 do for part = 1, 3 do assert(markers[slot * 3 + part] == (slot == selected and HudData.marker_selected[part] or HudData.marker_empty[part]), "deck marker slot " .. selected .. "/" .. slot); assert(flips[slot * 3 + part] == (slot == selected and HudData.marker_selected_flip_x[part] or HudData.marker_empty_flip_x[part]), "deck marker flip " .. selected .. "/" .. slot .. "/" .. part) end end end
for stage = 0, 12 do local _, _, tiles = Hud.tile_rows(2, stage); assert(#tiles == 13 and tiles[1] == HudData.refresh_label[1] and tiles[5] == HudData.refresh_label[5] and tiles[6] == HudData.refresh_cap and tiles[13] == HudData.refresh_cap, "Refresh label and caps at " .. stage); for cell = 0, 5 do local threshold = cell * 2 + 2; assert(tiles[cell + 7] == (stage >= threshold and HudData.refresh_full or stage == threshold - 1 and HudData.refresh_half or HudData.refresh_empty), "Refresh cell " .. cell .. " at " .. stage) end end
local failure_programs = { E.MatrixProgramId.ATTACK, E.MatrixProgramId.SLOW, E.MatrixProgramId.DEGRADE, E.MatrixProgramId.DECEPTION, E.MatrixProgramId.RELOCATE, E.MatrixProgramId.SLEAZE, E.MatrixProgramId.ANALYZE, E.MatrixProgramId.SMOKE, E.MatrixProgramId.MIRRORS, E.MatrixProgramId.SHIELD, E.MatrixProgramId.REBOUND }
for _, program in ipairs(failure_programs) do
    for _, code in ipairs({ FailureData.minimum_ic_code - 1, FailureData.minimum_ic_code, FailureData.minimum_ic_code + 1 }) do
        local net, status = FailedProgram.run_program({ mpcp = 4, response = 0, ratings = { [program] = 2 } }, { d81c = 4, computer = 2 }, { colour = 1, security = 4, ic_code = code }, { mode = 0, smoke = 0 }, program, function() return 0 end)
        local outcome = FailedProgram.failed_program_path({ ic_code = code }, program, status)
        assert(net == -1 and status == S.FAILURE and (code < FailureData.minimum_ic_code and outcome == nil or code >= FailureData.minimum_ic_code and outcome and outcome.program_id == program and outcome.alert == E.MatrixAlertState.ACTIVE and outcome.permanent_loss == (code % 2 == E.MatrixCodeParity.EVEN)), "ROM failed-program rule for program " .. program .. " at IC code " .. code)
    end
end
local IcScheduler = require("menu.rules.matrix_ic_scheduler")
local dodge_screen, dodge_state, dodge_ctx = fixture(P.ATTACK, Rules.ACTIVE, { 2, 0 })
local evade = dodge_state.ic_scheduler
IcScheduler.start_encounter(evade)
IcScheduler.begin_attack_animation(evade)
for _ = 1, 60 do
    IcScheduler.advance_attack_animation(evade, function() return false, { dodged = true } end)
end
assert(evade.attack_event.dodged and evade.action_phase == E.MatrixIcActionPhase.MISS_RETURN and evade.action_frames_remaining == 16,
       "ROM evade starts the 16-frame result phase after the projectile")
local dodge_redraws = 0
dodge_ctx.redraw = function() dodge_redraws = dodge_redraws + 1 end
for frame = 0, 15 do
    local view = Session.traversal_view(dodge_state)
    local visible = frame >= 2
    assert((view.persona_pose == E.MatrixPersonaPose.DODGE) == visible,
           "ROM evade dodge window at result frame " .. frame)
    if visible then
        assert(view.persona_asset_frame == A.MISS_DODGE and view.persona_x == 127 and view.persona_y == 122,
               "ROM evade uses the four-part dodge sprite and origin")
    end
    IcScheduler.advance_attack_animation(evade, function() return false end)
end
assert(evade.action_phase == E.MatrixIcActionPhase.IDLE,
       "ROM evade returns to idle after the 16-frame miss phase")
assert(evade.miss_dodge_tail_frames == E.MatrixIcPhaseFrames.MISS_DODGE_TAIL and
       Session.traversal_view(dodge_state).persona_pose == E.MatrixPersonaPose.DODGE,
       "ROM evade pose continues for two idle frames after phase 4")
Screen.input(dodge_screen, 0, dodge_ctx)
assert(evade.miss_dodge_tail_frames == 1 and
       Session.traversal_view(dodge_state).persona_pose == E.MatrixPersonaPose.DODGE,
       "ROM evade pose remains visible for the second idle frame")
local redraws_before_tail_expiry = dodge_redraws
Screen.input(dodge_screen, 0, dodge_ctx)
assert(evade.miss_dodge_tail_frames == 0 and
       Session.traversal_view(dodge_state).persona_pose ~= E.MatrixPersonaPose.DODGE and
       dodge_redraws == redraws_before_tail_expiry + 1,
       "ROM combat-back pose returns and redraws on the third idle frame")
evade.action_phase = E.MatrixIcActionPhase.HIT_POSE
local hit_view = Session.traversal_view(dodge_state)
assert(hit_view.persona_pose == E.MatrixPersonaPose.HIT_RECOIL and hit_view.persona_asset_frame == A.HIT_RECOIL,
       "IC hit feedback keeps the existing recoil pose")
Session.finish(dodge_state)
for _, case in ipairs({
    { code = FailureData.minimum_ic_code - 1, alert = Rules.NONE, rating = 4 },
    { code = FailureData.minimum_ic_code, alert = Rules.ACTIVE, rating = 4,
      effect_mode = E.MatrixWorldEffectMode.MODE_04 },
    { code = FailureData.minimum_ic_code + 1, alert = Rules.ACTIVE, rating = 0,
      effect_mode = E.MatrixWorldEffectMode.MODE_05 },
}) do
    local s, st, c, r = fixture(P.ATTACK, Rules.NONE, { 0 })
    local sounds = {}
    c.sound = function(id) sounds[#sounds + 1] = id end
    local node = Session.current_node(st)
    node.ic_code = case.code
    local condition = node.ic_condition
    press(s, c, E.Pad.A)
    for _ = 1, 120 do
        if not s.pending_combat_program then break end
        press(s, c)
    end
    assert(not s.pending_combat_program,
           "failed Attack resolves against IC code " .. case.code)
    assert(st.alert == case.alert,
           "failed Attack alert at IC code " .. case.code)
    assert(r.ratings[P.ATTACK] == case.rating,
           "failed Attack rating at IC code " .. case.code)
    assert(s.active_program_status_label == Session.program_status_label(S.FAILURE) and
           s.active_program_label == (case.rating == 0 and "" or "Attack-4"),
           "failed Attack result is visible on screen at IC code " .. case.code)
    assert(node.ic_condition == condition and st.persona_condition == 5,
           "failed Attack applies no damage at IC code " .. case.code)
    assert(#sounds == (case.alert == Rules.ACTIVE and 1 or 0),
           "failed Attack alert sound at IC code " .. case.code)
    local effect = st.world_effect_animation
    assert((effect and effect.failed_program_frame ~= nil and effect.mode or nil) == case.effect_mode,
           "failed Attack starts the ROM effect mode at IC code " .. case.code)
    if case.effect_mode then
        assert(s.matrix_traversal_view.world_effect_mode == case.effect_mode and
               s.matrix_traversal_view.world_effect_sprite_record_count > 0,
               "failed Attack publishes its ROM effect sprites")
        assert(r.active[0] == P.ATTACK,
               "failed Attack stays loaded during the ROM effect lead-in")
        for frame = 1, E.MatrixProgramFailure.UNLOAD_FRAME do
            press(s, c)
            assert(s.matrix_traversal_view.world_effect_mode == case.effect_mode,
                   "failed Attack keeps the ROM effect mode through +" .. frame)
            assert((r.active[0] == -1) ==
                   (frame == E.MatrixProgramFailure.UNLOAD_FRAME),
                   "failed Attack clears its selected slot at +" .. frame)
        end
        for _ = E.MatrixProgramFailure.UNLOAD_FRAME + 1,
                E.MatrixProgramFailure.FINISH_FRAME do
            press(s, c)
        end
        assert(not st.world_effect_animation.failed_program_frame,
               "failed Attack ends its ROM transition after 156 frames")
    end
    Session.finish(st)
end
for _, program in ipairs({ P.ANALYZE, P.DECEPTION }) do
    local s, st, c, r = fixture(program, Rules.NONE, { 0 })
    local sounds = {}
    c.sound = function(id) sounds[#sounds + 1] = id end
    Session.current_node(st).ic_code = FailureData.minimum_ic_code + 1
    press(s, c, E.Pad.A)
    assert(st.alert == E.MatrixAlertState.ACTIVE,
           "failed " .. program .. " raises active alert on Tar Pit")
    assert(r.ratings[program] == 0,
           "failed " .. program .. " wipes rating on Tar Pit")
    assert(sounds[#sounds] == E.SoundId.MATRIX_ACTIVE_ALERT,
           "failed " .. program .. " plays active alert sound")
    Session.finish(st)
end
-- Matrix M3: MISS_TRACK_FIRST fires from the right hand across A/B/C modes
-- starting at PROJECTILE_START_FRAME (17), so the persona must show the
-- right-arm firing pose (SLOW_STEP_3, x=129) while MISS_TRACK_SECOND and hits
-- keep the left-arm firing pose (ATTACK_STEP_3, x=129 -> asset 2).
for _, mode_case in ipairs({
    { pad = E.Pad.A, name = "A" },
    { pad = E.Pad.B, name = "B" },
    { pad = E.Pad.C, name = "C" },
}) do
    for _, variant_case in ipairs({
        { variant = E.MatrixProgramAnimation.MISS_TRACK_FIRST, fire_asset = A.SLOW_STEP_3, label = "right-hand miss" },
        { variant = E.MatrixProgramAnimation.MISS_TRACK_SECOND, fire_asset = A.ATTACK_STEP_3, label = "left-hand miss" },
    }) do
        local s, st, c = fixture(P.ATTACK, Rules.ACTIVE, { 2, 2 }, variant_case.variant)
        press(s, c, mode_case.pad)
        for frame = 1, 20 do
            press(s, c)
            if frame >= E.MatrixProgramAnimation.PROJECTILE_START_FRAME then
                local v = s.matrix_traversal_view
                assert(st.program_animation.miss_variant == variant_case.variant,
                       mode_case.name .. " " .. variant_case.label .. " selects expected miss variant")
                assert(v.persona_asset_frame == variant_case.fire_asset and v.persona_x == 129,
                       mode_case.name .. " " .. variant_case.label .. " frame " .. frame ..
                       " uses matching hand (got asset=" .. tostring(v.persona_asset_frame) .. ", expected=" .. tostring(variant_case.fire_asset) .. ")")
            end
        end
        Session.finish(st)
    end
end
print("matrix_program_animation_tests: animation timelines and IC dodge pass")
