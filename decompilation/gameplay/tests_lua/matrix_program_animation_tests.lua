package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path; local E = require("enums")
local Session = require("menu.matrix_session"); local Screen = require("menu.screens.matrix_node_action")
local Rules = require("menu.rules.matrix"); local Hud, HudData = require("menu.rules.matrix_hud"), require("data.matrix_hud")
local FailedProgram, FailureData = require("menu.rules.matrix_combat"), require("data.matrix_failed_program"); local Facts2 = require("data.matrix_program_animations"); local AttackModeTracks = { [E.MatrixModeResult.DEFENSE] = {} }; do local f = 17; for x, y in Facts2.defense_shuriken:gmatch("(%d+),(%d+)") do AttackModeTracks[E.MatrixModeResult.DEFENSE][f] = { asset = f == 17 and E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_LARGE or f <= 20 and E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_MEDIUM or f <= 33 and E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_SLIM or E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_SMALL, x = tonumber(x), y = tonumber(y) }; f = f + 1 end end
local Deck = require("menu.rules.deck"); local A, P, S = E.MatrixPersonaAsset, E.MatrixProgramId, E.MatrixProgramStatus; for _, choice in ipairs({{ E.Pad.A, E.MatrixModeResult.ATTACK }, { E.Pad.B, E.MatrixModeResult.BALANCED }, { E.Pad.C, E.MatrixModeResult.DEFENSE }, { E.Pad.A | E.Pad.B, E.MatrixModeResult.ATTACK }, { E.Pad.B | E.Pad.C, E.MatrixModeResult.BALANCED }}) do assert(Session.program_mode_from_buttons(choice[1]) == choice[2], "ROM attack mode for controller input " .. choice[1]) end
local function fixture(program, alert, rolls)
    local record = { mpcp = 6, hardening = 2, response = 1, load_io = 8, persona_condition = 5,
        persona = { [0] = 4, [1] = 4, [2] = 4, [3] = 4 }, ratings = { [program] = 4 }, active = { [0] = program } }
    local slots = { [0] = { status = Deck.READY, phase = 1 } }
    local party = { [0] = { attributes = { quickness = 6, intelligence = 6 }, skills = { computer = 6 }, physical = 10, karma = 0 } }
    local world, calls = { karma_counter = 0, passive_ic_counter = 0 }, 0
    local function fixed(value) return function() return value end end
    local game = setmetatable({ deck_record = fixed(record), deck_slots = fixed(slots), party = fixed(party), active_slot = fixed(0),
        deck_commit = function() end, commit_party = function() end, matrix_world_state = fixed(world),
        commit_matrix_world_state = function(update) for k, v in pairs(update) do world[k] = v end end,
        source_random_bound = fixed(9), matrix_alert_random_bound = fixed(9),
        roll_successes = function() calls = calls + 1; return rolls[calls] or 0 end,
    }, { __index = function() return function() end end })
    local ok, state = Session.begin(0, nil, 4, nil, false, 0); assert(ok)
    state.alert = alert
    local screen, ctx = Screen.new({ matrix_state = state }), { game = game, redraw = function() end }
    Screen.enter(screen, ctx); screen.traversal_view = true
    return screen, state, ctx, record, slots, function() return calls end
end

local BalancedPatternByTile = { [540] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_LARGE, 4, 3 }, [552] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_FORM_TWO, 4, 3 }, [528] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_FORM_THREE, 4, 3 }, [570] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_MEDIUM, 3, 2 }, [576] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_ANGLED, 3, 2 }, [564] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_SMALL, 3, 2 }, [582] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_TINY, 3, 2 }, [588] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_TIP, 2, 1 }, [590] = { E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_TURN, 2, 2 } }
local BalancedAttackTrace, next_trace_age = {}, 17; for line in io.lines("research/tools/rom_research/fixtures/matrix_b_projectile_gpgx_trace.tsv") do if line:match("^%d") then
    local age, capture, tile, x, y, width, height, palette = line:match("^(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)$"); age, capture, tile, x, y, width, height, palette = tonumber(age), tonumber(capture), tonumber(tile), tonumber(x), tonumber(y), tonumber(width), tonumber(height), tonumber(palette); local shape = BalancedPatternByTile[tile]
    assert(age == next_trace_age and capture == age + 1 and shape and width == shape[2] and height == shape[3] and palette == 3, "ROM GPGX B projectile trace at port age " .. tostring(age)); BalancedAttackTrace[age] = { asset = shape[1], x = x, y = y }; next_trace_age = age + 1
end end; assert(next_trace_age == 77, "ROM GPGX B projectile trace covers every age 17 through 76")
local DefensePatternByTile = { [668] = { E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_LARGE, 3, 2, 4, 0 }, [674] = { E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_MEDIUM, 2, 3, 3, 0 }, [680] = { E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_SLIM, 1, 2, 0, 0 }, [682] = { E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_SMALL, 2, 2, 6, 5 } }
local DefenseRomTrace, next_defense_age = {}, 17; for line in io.lines("research/tools/rom_research/fixtures/matrix_c_shuriken_gpgx_trace.tsv") do if line:match("^%d") then
    local age, capture, tile, x, y, width, height, palette = line:match("^(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)$"); age, capture, tile, x, y, width, height, palette = tonumber(age), tonumber(capture), tonumber(tile), tonumber(x), tonumber(y), tonumber(width), tonumber(height), tonumber(palette); local shape = DefensePatternByTile[tile]
    assert(age == next_defense_age and capture == age + 1 and shape and width == shape[2] and height == shape[3] and palette == 1, "ROM GPGX C shuriken trace at port age " .. tostring(age)); DefenseRomTrace[age] = { asset = shape[1], x = x + shape[4], y = y + shape[5] }; next_defense_age = age + 1
end end; assert(next_defense_age == 47, "ROM GPGX C shuriken trace covers every age 17 through 46")
for age = 17, 46 do local authored, rom = AttackModeTracks[E.MatrixModeResult.DEFENSE][age], DefenseRomTrace[age]; assert(authored and rom and authored.asset == rom.asset and authored.x == rom.x and authored.y == rom.y, "C shuriken authored frame matches independent ROM capture at age " .. age) end; assert(AttackModeTracks[E.MatrixModeResult.DEFENSE][47] == nil, "C shuriken stops after the final ROM capture frame")
local function press(screen, ctx, button) Screen.input(screen, button or 0, ctx) end; local screen, state, ctx, record, slots, rolls = fixture(P.ATTACK, Rules.ACTIVE, { 2, 0 }); press(screen, ctx, E.Pad.C); assert(state.mode == E.MatrixModeResult.DEFENSE, "C button selects the ROM defense attack"); for frame = 1, 72 do press(screen, ctx); local view, expected = screen.matrix_traversal_view, AttackModeTracks[E.MatrixModeResult.DEFENSE][frame]; if expected then assert(view.program_effect_frame == expected.asset and view.program_effect_x == expected.x and view.program_effect_y == expected.y and rolls() == (frame >= 46 and 2 or 0), "ROM C shuriken frame " .. frame) else assert(view.program_effect_frame == -1 and rolls() == (frame >= 46 and 2 or 0), "C attack has no other effect at frame " .. frame) end end; Session.finish(state); screen, state, ctx, record, slots, rolls = fixture(P.ATTACK, Rules.ACTIVE, { 2, 0 }); press(screen, ctx, E.Pad.B); assert(state.mode == E.MatrixModeResult.BALANCED, "B button selects the ROM balanced attack"); for frame = 1, 77 do press(screen, ctx); local view, expected = screen.matrix_traversal_view, BalancedAttackTrace[frame]; if expected then assert(view.program_effect_frame == expected.asset and view.program_effect_x == expected.x and view.program_effect_y == expected.y and rolls() == (frame >= 76 and 2 or 0), "ROM GPGX B projectile frame " .. frame) else assert(view.program_effect_frame == -1 and rolls() == (frame >= 76 and 2 or 0), "B attack has no other effect at frame " .. frame) end end; Session.finish(state)
screen, state, ctx, record, slots, rolls = fixture(P.SLOW, Rules.ACTIVE, { 4, 0 })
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
    if frame >= 17 and frame <= 63 then burst = 3 + ({ 0, 1, 2, 3, 2, 1 })[((frame - 17) // 4) % 6 + 1] end
    assert(view.program_effect_frame == burst, "Attack ROM burst frame at +" .. frame); assert(view.persona_pose == (frame < 5 and E.MatrixPersonaPose.ATTACK_STEP_1 or frame < 10 and E.MatrixPersonaPose.ATTACK_STEP_2 or frame < 15 and E.MatrixPersonaPose.ATTACK_STEP_3 or frame < 17 and E.MatrixPersonaPose.ATTACK_STEP_2 or frame < 65 and E.MatrixPersonaPose.ATTACK_STEP_3 or E.MatrixPersonaPose.COMBAT_BACK), "Attack semantic pose at +" .. frame)
    if frame == 63 then assert(rolls() == 2 and slots[0].phase == S.HIT, "Attack resolves on +63") end
    if frame == 65 then assert(view.persona_asset_frame == A.COMBAT_BACK, "Attack restores combat pose at +65") end
end
Session.finish(state)
screen, state, ctx, record, slots, rolls = fixture(P.MEDIC, Rules.ACTIVE, { 2 })
press(screen, ctx, E.Pad.A)
for frame = 1, 71 do
    press(screen, ctx)
    local view = screen.matrix_traversal_view
    assert(screen.active_program_status_label == Session.program_status_label(frame < 65 and S.RUNNING or S.LOADING), "Medic status at +" .. frame); assert(view.persona_pose == (frame < 71 and E.MatrixPersonaPose.BOTH_ARMS or E.MatrixPersonaPose.COMBAT_BACK), "Medic semantic pose at +" .. frame)
    assert(record.persona_condition == (frame < 65 and 5 or 7), "Medic heals only at +65, frame " .. frame); assert((rolls() > 0) == (frame >= 65), "Medic rolls only at +65, frame " .. frame)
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
print("matrix_program_animation_tests: failed-program rules and animation timelines pass")
