-- Title-screen choice IDs; native startup owns selection, timing, and transitions.
local Startup = {}
local E = require("enums")
local ScreenEffects = require("effects.screen_effects")
-- Lua owns circuit cadence; 0x1D7A preserves strobe state, 0x2634 advances it under DD5A=2, and the host keeps render values.
local title_circuit_lights = { phase = 0, countdown = 0 }
-- Lua shares 0x5B08E's eight-VBlank palette phase for the tail fan and landed 0x5B1B6 rotor.
local opening_tail_rotor = { phase = E.OpeningTailRotor.INITIAL_PHASE }
local sega_logo_reveal_effect
local EACH_INTRO_FRAME = "each"
local TITLE_INTRO_ANIMATION_TIMELINE = {
    { frame = EACH_INTRO_FRAME, action = "persistent_sequence", args = {} }, { frame = EACH_INTRO_FRAME, action = "motion", args = {} },
    { frame = EACH_INTRO_FRAME, action = "dual_sprites", args = {} }, { frame = EACH_INTRO_FRAME, action = "timed_sprites", args = {} },
    { frame = EACH_INTRO_FRAME, action = "targeted_sweep", args = {} }, { frame = EACH_INTRO_FRAME, action = "linear_sweep_a", args = {} },
    { frame = EACH_INTRO_FRAME, action = "linear_sweep_b", args = {} }, { frame = EACH_INTRO_FRAME, action = "final_projection", args = {} },
}
function Startup.title_intro_animation_timeline() return TITLE_INTRO_ANIMATION_TIMELINE end
function Startup.title_intro_animation_actions() local actions = {}; for _, event in ipairs(TITLE_INTRO_ANIMATION_TIMELINE) do actions[#actions + 1] = event.action end; return actions end
function Startup.advance_title_intro_timed_sprites(current_frame, next_event_frame, descriptor_index, current_descriptor, ...) local descriptors, T = { ... }, E.TitleIntroTimedSprite; assert(#descriptors == T.DESCRIPTOR_COUNT, "title intro timed sprite descriptor count")
    if next_event_frame <= current_frame then if descriptor_index >= T.DESCRIPTOR_COUNT then return { next_event_frame, descriptor_index, current_descriptor, T.NO_DRAW } end; current_descriptor = descriptors[descriptor_index + 1]; next_event_frame, descriptor_index = current_frame + T.FRAME_INTERVAL, descriptor_index + 1 end; return { next_event_frame, descriptor_index, current_descriptor, T.DRAW }
end
function Startup.advance_title_intro_sequence(current, next_frame, stage, ...) local descriptors, S = { ... }, E.TitleIntroSequence; assert(#descriptors == S.PHASE_COUNT, "title intro sequence descriptor count"); local row = S.STAGES[stage + 1]; local advance = row ~= nil and current >= next_frame; row = advance and row or S.IDLE
    return { advance and (current + row.DELAY) % S.WORD_MODULUS or next_frame, advance and stage + 1 or stage, row.FIRST, row.SECOND, row.SPRITE ~= 0 and descriptors[row.SPRITE] or 0, S.SPRITE_DESTINATION, S.SPRITE_COLUMNS, S.SPRITE_ROWS, S.SPRITE_PALETTE_FLAGS, S.SPRITE_ROW_DELTA, S.SPRITE_STREAM_STRIDE, S.TRANSITION_AUDIO, S.TRANSITION_START_COLOR, S.TRANSITION_COLOR, S.ANCHOR_X, S.ANCHOR_Y } end
function Startup.reset_title_intro_motion() return { 0, 0 } end
function Startup.advance_title_intro_motion(current, start, next_frame, phase, sprite, position, step, scroll, ...)
    local descriptors, M, result, x, y, flags = { ... }, E.TitleIntroMotion, E.TitleIntroMotionResult.NO_OP, 0, 0, 0; assert(#descriptors == #M.PHASES, "title intro motion descriptor count")
    if next_frame <= current then
        if phase >= #M.PHASES then return { next_frame, phase, sprite, position, step, result, x, y, flags } end
        local row = M.PHASES[phase + 1]; sprite, next_frame = descriptors[phase + 1], (current + row.DELAY) % M.WORD_MODULUS
        if row.POSITION ~= 0 then position = row.POSITION end; step, phase = row.STEP, phase + 1
        if phase >= #M.PHASES then phase = 1; if (current - start) % M.WORD_MODULUS > M.FINISH_ELAPSED then phase = #M.PHASES; return { next_frame, phase, sprite, position, step, E.TitleIntroMotionResult.FINISHED, x, y, flags } end end
    end
    position, result = (position + step) % M.WORD_MODULUS, E.TitleIntroMotionResult.SPRITE
    return { next_frame, phase, sprite, position, step, result, (position + (scroll >> 8)) % M.WORD_MODULUS, M.Y, M.PALETTE_FLAGS }
end
function Startup.control_title_intro_dual_sprites(action, next_frame, phase, active) local C = E.TitleIntroDualSpriteControl; assert(action == C.RESET or action == C.STOP, "title intro dual sprite control"); if action == C.RESET then return { 0, 0, 1 } end; return { next_frame, phase, 0 } end
function Startup.advance_title_intro_dual_sprites(current, next_frame, phase, left, right, active, ...) local sprites, D = { ... }, E.TitleIntroDualSprite; assert(#sprites == D.SPRITE_COUNT and (active == 0 or active == 1), "title intro dual sprite state")
    if active == 0 or phase >= D.PHASE_COUNT then return { next_frame, phase, left, right, active, 0, D.LEFT_X, D.LEFT_Y, D.PALETTE_FLAGS, D.RIGHT_X, D.RIGHT_Y, D.PALETTE_FLAGS } end; if next_frame <= current then left, right, next_frame, phase = sprites[phase + 1], sprites[phase + D.PHASE_COUNT + 1], (current + D.FRAME_INTERVAL) % D.WORD_MODULUS, (phase + 1) % D.PHASE_COUNT end
    return { next_frame, phase, left, right, active, 1, D.LEFT_X, D.LEFT_Y, D.PALETTE_FLAGS, D.RIGHT_X, D.RIGHT_Y, D.PALETTE_FLAGS }
end
function Startup.reset_title_intro_persistent_sequence() return { 0, 0 } end
function Startup.advance_title_intro_persistent_sequence(current, next_frame, stage, sprite, ...)
    local sprites, P, A, O = { ... }, E.TitleIntroPersistent, E.TitleIntroPersistentAction, E.TitleIntroPersistentOutcome; assert(#sprites == #P.PHASES, "title intro persistent descriptor count")
    if stage >= P.COMPLETION_STAGE then return { next_frame, stage, sprite, O.NO_OP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, sprite, 0, 0, 0 } end
    local before, due, outcome, count, first, first_a, first_b, first_c, second, second_a, second_b, second_c = stage, next_frame <= current, O.NO_OP, 0, 0, 0, 0, 0, 0, 0, 0, 0
    if due then
        if stage < #P.PHASES then local row = P.PHASES[stage + 1]; sprite, next_frame, stage = sprites[row.SPRITE], (current + row.DELAY) % P.WORD_MODULUS, stage + 1
        elseif stage == P.TRANSITION_STAGE then first, first_a, second, second_a, second_b, stage, next_frame = A.PLAY_AUDIO, P.TRANSITION_AUDIO, A.STAGE_TRANSITION, P.TRANSITION_COLOR_LINE, P.TRANSITION_COLOR, stage + 1, (current + P.STAGE_DELAY) % P.WORD_MODULUS
        else first, stage, next_frame = A.REPEATED_STAGE, stage + 1, (current + P.STAGE_DELAY) % P.WORD_MODULUS; if stage == P.ANCHOR_STAGE then second, second_a, second_b = A.SET_ANCHOR, P.ANCHOR_X, P.ANCHOR_Y elseif stage >= P.COMPLETION_STAGE then second, second_a, second_b, second_c = A.FINAL_OVERLAY, P.FINAL_DESTINATION, P.FINAL_COLUMNS, P.FINAL_ROWS end end
        count = first ~= 0 and (second ~= 0 and 2 or 1) or 0
        outcome = stage >= P.COMPLETION_STAGE and O.FINAL or before < #P.PHASES and O.PHASE or O.REPEATED
    end
    return { next_frame, stage, sprite, outcome, count, first, first_a, first_b, first_c, second, second_a, second_b, second_c, 1, sprite, P.SPRITE_X, P.SPRITE_Y, P.SPRITE_PALETTE_FLAGS }
end
function Startup.reset_title_intro_schedule(kind) local rows = E.TitleIntroSchedule[kind]; assert(rows and #rows > 0, "title intro schedule kind"); return { 0, rows[1].DELAY } end
function Startup.advance_title_intro_schedule(current_entry, countdown, kind)
    local rows, A = E.TitleIntroSchedule[kind], E.TitleIntroScheduleAction; assert(rows, "title intro schedule kind"); countdown = countdown - 1
    if countdown >= 0 then return { current_entry, countdown, A.NONE, 0 } elseif current_entry >= #rows then return { current_entry, countdown, A.NONE, 1 } end
    local row = rows[current_entry + 1]; current_entry = current_entry + 1; if current_entry >= #rows then return { current_entry, countdown, row.ACTION, 1 } end; countdown = rows[current_entry + 1].DELAY; return { current_entry, countdown, row.ACTION, countdown == 0 and 1 or 0 }
end
function Startup.title_intro_late_text_batch(batch, ...) local spec, assets, rows = E.TitleIntroLate.TEXT[batch], { ... }, {}; assert(spec and #assets == #spec.DESTINATIONS, "title intro late text batch"); for index, destination in ipairs(spec.DESTINATIONS) do rows[#rows + 1] = assets[index]; rows[#rows + 1] = destination; rows[#rows + 1] = spec.PALETTE end; return rows end
function Startup.advance_title_intro_scroll(x, fill_started, dirty) local S, fill, started = E.TitleIntroLate.SCROLL, 0, fill_started == true or fill_started == 1; if x < S.END_X then return { x, started and 1 or 0, dirty, fill } end; if x <= S.FILL_X and not started then started, fill = true, 1 end; return { x - S.STEP, started and 1 or 0, dirty | S.DIRTY_MOVE, fill } end
function Startup.advance_title_intro_scroll_fade(x, fade, dirty) local S = E.TitleIntroLate.SCROLL; if x > S.CLEAR_X then return { fade, dirty, 0 } end; return { math.min(S.FADE_MAX, fade + 1), dirty | S.DIRTY_FADE, x == S.CLEAR_X and 1 or 0 } end
function Startup.reset_title_intro_landing() local L = E.TitleIntroLate.LANDING; return { 0, 0, L.INITIAL_X, L.INITIAL_Y } end
function Startup.advance_title_intro_late_animation(frame, pulse_next, pulse_phase, pulse_sprite, pulse_x, landing_start, landing_next, landing_phase, landing_sprite, landing_x, landing_y, movement_sprite, special_sprite, service_dirty, ...) local M, L, descriptors, output = E.TitleIntroLate.PULSE, E.TitleIntroLate.LANDING, { ... }, {}; assert(#descriptors == M.PHASE_COUNT, "title intro pulse descriptor count"); if pulse_x >= M.WINDOW_X then if frame >= pulse_next then pulse_sprite, pulse_next = descriptors[pulse_phase + 1], (frame + M.FRAME_STEP) % E.TitleIntroLate.WORD_MODULUS; pulse_phase = (pulse_phase + 1) % #descriptors end; output = { pulse_next, pulse_phase, pulse_sprite, 1, (pulse_x + M.X_ORIGIN) % E.TitleIntroLate.WORD_MODULUS, M.Y, M.PALETTE } else output = { pulse_next, pulse_phase, pulse_sprite, 0, 0, 0, 0 } end; local elapsed = (frame - landing_start) % E.TitleIntroLate.WORD_MODULUS; if elapsed <= L.LEAD_IN then return { output[1], output[2], output[3], output[4], output[5], output[6], output[7], landing_next, landing_phase, landing_sprite, landing_x, landing_y, 0, 0, 0, 0, L.PALETTE, 1, 1, service_dirty | E.TitleIntroLate.SERVICE_DIRTY } end; if frame >= landing_next and landing_phase < #L.PHASES then local phase = L.PHASES[landing_phase + 1]; landing_sprite, landing_next, landing_phase = movement_sprite, (frame + phase.DELAY) % E.TitleIntroLate.WORD_MODULUS, landing_phase + 1 end; local phase = L.PHASES[math.max(1, math.min(landing_phase, #L.PHASES))]; landing_x, landing_y = (landing_x + phase.X) % E.TitleIntroLate.WORD_MODULUS, (landing_y + phase.Y) % E.TitleIntroLate.WORD_MODULUS; local x, y = (landing_x >> 8) % E.TitleIntroLate.WORD_MODULUS, ((landing_y >> 8) + L.Y_OFFSET) % E.TitleIntroLate.WORD_MODULUS; local sprite = y >= L.SPECIAL_Y_MIN and y < L.SPECIAL_Y_MAX and special_sprite or landing_sprite; return { output[1], output[2], output[3], output[4], output[5], output[6], output[7], landing_next, landing_phase, landing_sprite, landing_x, landing_y, 1, sprite, x, y, L.PALETTE, 1, 1, service_dirty | E.TitleIntroLate.SERVICE_DIRTY } end
function Startup.set_title_intro_entity_colors(entity_index, value, ...) local C, words = E.TitleIntroLate.ENTITY_COLOR, { ... }; assert(#words == C.COUNT * C.WORDS and entity_index >= 0 and entity_index < C.COUNT, "title intro entity color state"); for index = entity_index * C.WORDS + 1, (entity_index + 1) * C.WORDS do words[index] = value end; return words end
function Startup.step_title_intro_entity_colors(entity_index, ...) local C, words = E.TitleIntroLate.ENTITY_COLOR, { ... }; assert(#words == C.COUNT * C.WORDS and entity_index >= 0 and entity_index < C.COUNT, "title intro entity color state"); for index = entity_index * C.WORDS + 1, (entity_index + 1) * C.WORDS do local word = words[index]; if (word & C.GREEN_MASK) ~= 0 then word = word - C.GREEN_STEP end; if (word & C.BLUE_MASK) ~= 0 then word = word - C.BLUE_STEP end; if (word & C.RED_MASK) ~= 0 then word = word - C.RED_STEP end; words[index] = word % 0x10000 end; return words end
function Startup.title_intro_stage_text_batch(...) local S, assets, rows = E.TitleIntroStage.TEXT, { ... }, {}; assert(#assets == #S.DESTINATIONS, "title intro stage text batch"); for index, destination in ipairs(S.DESTINATIONS) do rows[#rows + 1] = assets[index]; rows[#rows + 1] = destination; rows[#rows + 1] = S.PALETTE end; return rows end
function Startup.reset_title_intro_stage_projection() local P = E.TitleIntroStage.PROJECTION; return { P.RESET_X, P.RESET_Y } end
function Startup.reset_title_intro_stage_timed_sprites() return { 0, 0 } end
function Startup.advance_title_intro_stage_frame(current, start, next_frame, phase, descriptor, x, y, projection_x, projection_y, dirty, base_sprite, moving_sprite, ...) local S, T, phases, sprites, elapsed = E.TitleIntroStage.SERVICE, E.TitleIntroStage.TIMED, E.TitleIntroStage.TIMED.PHASES, { ... }, (current - start) % E.TitleIntroStage.WORD_MODULUS; assert(#sprites == T.PHASE_COUNT, "title intro stage sprite descriptor count"); if elapsed >= T.START_ELAPSED and current >= next_frame and phase < T.PHASE_COUNT then local row = phases[phase + 1]; descriptor, x, y, next_frame, phase = sprites[phase + 1], row.X, row.Y, (current + row.DELAY) % E.TitleIntroStage.WORD_MODULUS, phase + 1 end; local requests = {}; if elapsed >= T.START_ELAPSED then requests[#requests + 1] = { descriptor, x, y, T.PALETTE } end; local P = E.TitleIntroStage.PROJECTION; requests[#requests + 1] = { base_sprite, P.BASE_X, P.BASE_Y, P.BASE_PALETTE }; requests[#requests + 1] = { moving_sprite, P.X + (projection_x >> 8), P.Y + (projection_y >> 8), P.PALETTE }; projection_x, projection_y = (projection_x + P.X_STEP) % E.TitleIntroStage.WORD_MODULUS, (projection_y + P.Y_STEP) % E.TitleIntroStage.WORD_MODULUS; local result = { next_frame, phase, descriptor, x, y, projection_x, projection_y, S.MODE, 1, dirty | S.DIRTY, #requests }; for _, request in ipairs(requests) do for _, value in ipairs(request) do result[#result + 1] = value end end; return result end
function Startup.title_intro_stage_service_steps(current, start) local S = E.TitleIntroStage.SERVICE; local elapsed = (current - start) % E.TitleIntroStage.WORD_MODULUS; return { elapsed > S.FIRST_ELAPSED and (elapsed & S.MASK) == 0 and S.STEP_COUNT or 0 } end; function Startup.reset_title_intro_sweep() return { 0, 0 } end; function Startup.advance_title_intro_sweep(kind, current, next_frame, phase, descriptor, x, base_y, target_x, ...) local S, K, sprites = E.TitleIntroSweep, E.TitleIntroSweepKind, { ... }; local targeted = kind == K.TARGETED; local motion = targeted and S.TARGETED or (kind == K.LINEAR_A and S.LINEAR_A or kind == K.LINEAR_B and S.LINEAR_B); assert(motion and #sprites == #motion.PHASES, "title intro sweep descriptor count"); if current >= next_frame then if phase >= #motion.PHASES then return { next_frame, phase, descriptor, x, base_y, target_x, 0, 0, 0, 0, 0 } end; local row = motion.PHASES[phase + 1]; descriptor, base_y, target_x, next_frame, x, phase = sprites[phase + 1], row.Y, targeted and row.TARGET_X or target_x, (current + row.DELAY) % S.WORD_MODULUS, S.START_X, phase + 1 elseif (targeted and x < target_x) or (not targeted and x < S.STOP_X) then return { next_frame, phase, descriptor, x, base_y, target_x, 0, 0, 0, 0, 0 } end; x = (x - motion.STEP) % S.WORD_MODULUS; return { next_frame, phase, descriptor, x, base_y, target_x, 1, descriptor, x, (base_y + S.Y_OFFSET) % S.WORD_MODULUS, S.PALETTE } end
function Startup.advance_title_intro_overlay(current, start, next_frame, phase, scroll, horizontal, dirty, ...)
    local args, O = { ... }, E.TitleIntroOverlay; assert(#args == #O.PHASES + 1, "title intro overlay descriptor count"); local elapsed = (current - start) % O.WORD_MODULUS; local action, sprite, audio, header, clear, written = E.TitleIntroOverlayAction.NONE, 0, 0, 0, 0, false
    if elapsed == O.FINAL_ELAPSED then horizontal, written, action, sprite, audio, header, clear = 0, true, E.TitleIntroOverlayAction.FINAL, args[#args], O.FINAL_AUDIO, 1, 1
    elseif elapsed < O.FINAL_ELAPSED then
        if elapsed >= O.SCROLL_START then scroll, horizontal, written, dirty = (scroll + O.SCROLL_INCREMENT) % O.WORD_MODULUS, ((scroll + O.SCROLL_INCREMENT) % O.WORD_MODULUS) >> 8, true, dirty | O.SCROLL_DIRTY_BIT end
        if current >= next_frame then local row = O.PHASES[phase + 1]; next_frame, phase, sprite, action = (current + row.DELAY) % O.WORD_MODULUS, (phase + 1) % #O.PHASES, args[row.SPRITE], E.TitleIntroOverlayAction.PHASE end
    end
    local request = action == E.TitleIntroOverlayAction.FINAL and { O.FINAL_DESTINATION, O.FINAL_COLUMNS, O.FINAL_ROWS, O.FINAL_FLAGS, O.FINAL_ROW_DELTA, O.FINAL_STREAM_STRIDE } or { O.PHASE_DESTINATION, O.PHASE_COLUMNS, O.PHASE_ROWS, O.PHASE_FLAGS, O.PHASE_ROW_DELTA, O.PHASE_STREAM_STRIDE }; return { next_frame, phase, scroll, horizontal, written and 1 or 0, dirty, action, sprite, request[1], request[2], request[3], request[4], request[5], request[6], audio, header, clear }
end
function Startup.advance_title_intro_final_projection(current_frame, animation_start_frame, next_event_frame, phase, sprite_descriptor, x, ...)
    local descriptors, F = { ... }, E.TitleIntroFinalProjection; assert(#descriptors == F.DESCRIPTOR_COUNT, "title intro final projection descriptor count")
    if current_frame >= next_event_frame then local elapsed = (current_frame - animation_start_frame) % 0x10000
        if elapsed < F.FIRST_FRAME_WAIT or phase >= F.DESCRIPTOR_COUNT then return { next_event_frame, phase, sprite_descriptor, x, F.Y, F.PALETTE_FLAGS, F.NO_DRAW } end
        local delay = ({ F.FIRST_DELAY, F.SECOND_DELAY, F.THIRD_DELAY })[phase + 1]
        sprite_descriptor, next_event_frame, phase = descriptors[phase + 1], (current_frame + delay) % 0x10000, phase + 1
    end
    return { next_event_frame, phase, sprite_descriptor, (x + F.X_STEP) % 0x10000, F.Y, F.PALETTE_FLAGS, F.DRAW }
end
function Startup.title_intro_final_text_assets() local A = E.TitleIntroFinalProjection.TEXT_ASSET; return { A.LANDING, A.FLAG_CAB, A.LAST_CREDSTICK, A.TRANSACTION, A.MOTEL, A.REDMOND } end
function Startup.title_intro_final_text_destinations() local D = E.TitleIntroFinalProjection.TEXT_DESTINATION; return { D.LANDING, D.FLAG_CAB, D.LAST_CREDSTICK, D.TRANSACTION, D.MOTEL, D.REDMOND } end
function Startup.reset_opening_tail_rotor() opening_tail_rotor.phase = E.OpeningTailRotor.INITIAL_PHASE; return { opening_tail_rotor.phase } end
function Startup.advance_opening_tail_rotor(source_frame)
    if source_frame % E.OpeningTailRotor.ROTATE_INTERVAL == 0 then opening_tail_rotor.phase = (opening_tail_rotor.phase + 1) % E.OpeningTailRotor.PHASE_COUNT end
    return { opening_tail_rotor.phase }
end
function Startup.reset_title_circuit_lights(strobe_phase) title_circuit_lights.phase = strobe_phase % E.TitleCircuitLight.PRE_TITLE_PHASE_COUNT; title_circuit_lights.countdown = E.TitleCircuitLight.TITLE_ENTRY_COUNTDOWN; return { title_circuit_lights.phase, title_circuit_lights.countdown } end
function Startup.advance_title_circuit_lights(completion_state)
    if completion_state == E.TitleCircuitLight.ACTIVE_COMPLETION_STATE then
        title_circuit_lights.countdown = title_circuit_lights.countdown - 1
        if title_circuit_lights.countdown < 0 then title_circuit_lights.countdown = E.TitleCircuitLight.COUNTDOWN_RELOAD; title_circuit_lights.phase = (title_circuit_lights.phase + 1) % E.TitleCircuitLight.PHASE_COUNT end
    end
    return { title_circuit_lights.phase, title_circuit_lights.countdown }
end
local function pack_sega_logo_reveal(effect)
    local values = {
        effect.stage,
        effect.elapsed_vblanks,
        effect.effect_counter,
        effect.visible_rows,
        effect.shimmer_phase,
        effect.edge_row,
        effect.eligible_vblanks,
        effect.counter_step_count,
        effect.counter_stepped and 1 or 0,
    }
    for row = 1, effect.line_count do
        values[#values + 1] = effect.line_offsets[row]
    end
    return values
end

function Startup.create_sega_logo_reveal()
    local R = E.PreTitleLogoReveal
    sega_logo_reveal_effect = ScreenEffects.create(
        E.ScreenEffectKind.LINE_SCROLL_REVEAL, {
            duration_vblanks = R.DURATION_VBLANKS,
            start_counter = R.START_COUNTER,
            counter_cadence = R.COUNTER_STEP_CADENCE,
            first_reveal_counter = R.FIRST_REVEAL_COUNTER,
            full_reveal_counter = R.FULL_REVEAL_COUNTER,
            initial_visible_rows = R.INITIAL_VISIBLE_ROWS,
            line_count = R.LOGO_HEIGHT,
            shimmer_tail_rows = R.SHIMMER_TAIL_ROWS,
            max_line_offset = R.MAX_LINE_OFFSET,
        })
    return pack_sega_logo_reveal(sega_logo_reveal_effect)
end

-- 0x5D746 updates per VBlank; effect module owns delay cadence while host supplies 0x0D44 samples for 32 logo rows.
function Startup.update_sega_logo_reveal(counter_eligible, source_logo_phase, ...)
    if sega_logo_reveal_effect == nil then
        Startup.create_sega_logo_reveal()
    end
    local samples = {...}
    local line_scroll_values = {}
    for row = 1, E.PreTitleLogoReveal.LOGO_HEIGHT do
        line_scroll_values[row] = samples[row] or 0
    end
    ScreenEffects.update(sega_logo_reveal_effect, {
        counter_eligible = counter_eligible ~= 0,
        line_scroll_values = line_scroll_values,
        shimmer_phase = source_logo_phase,
    })
    return pack_sega_logo_reveal(sega_logo_reveal_effect)
end
function Startup.advance_pre_title_logo_strobe(countdown, phase, fade_steps) local S, palette, step = E.PreTitleLogoReveal.STROBE, 0, 0; countdown = countdown - 1; if countdown < 0 then countdown, phase, palette = S.COUNTDOWN_RELOAD, phase + 1, 1; if phase >= S.PHASE_COUNT then phase = 0 end elseif countdown == 2 then fade_steps, step = math.min(S.FIGURE_FADE_STEPS, fade_steps + 1), 1 end; local colors = {}; for index = 1, 8 do colors[index] = palette == 1 and S.COLORS[phase + index] or 0 end; return { countdown, phase, fade_steps, palette == 1 and S.DIRTY_PALETTE or 0, palette, step, table.unpack(colors) } end; function Startup.map_pre_title_horizontal_scroll(...) local S, words, values = E.PreTitleLogoReveal.STROBE, { ... }, {}; assert(#words > 0 and #words <= S.HORIZONTAL_LINE_COUNT, "pre-title scroll sample count"); for index, word in ipairs(words) do values[index] = (word >> S.HORIZONTAL_SCROLL_SHIFT) & S.HORIZONTAL_SCROLL_MASK end; return values end
-- 0x5A0B2 patches precede white hit at 0x5A146; stages 5..11 fade and 0x5A1BE clears center at 12; host displays typed state without editing source art.
function Startup.opening_orc_palette_mode(sequence_stage)
    if sequence_stage >= E.OpeningOrcSequence.CENTER_CLEAR_STAGE then
        return { E.OpeningOrcPaletteMode.CLEARED }
    end
    if sequence_stage >= E.OpeningOrcSequence.FIRST_FADE_STAGE then
        return { E.OpeningOrcPaletteMode.FADE }
    end
    if sequence_stage >= E.OpeningOrcSequence.HIT_PALETTE_STAGE then
        return { E.OpeningOrcPaletteMode.HIT_WHITE }
    end
    return { E.OpeningOrcPaletteMode.SOURCE }
end

function Startup.options()
    return { "new_game", "load_game" }, "startup.options.title", { "startup.option.new_game", "startup.option.load_game" }
end

function Startup.save_slots()
    return { "slot_one", "slot_two" }, nil, { "startup.option.slot_one", "startup.option.slot_two" }
end

function Startup.archetypes()
    return { "samurai", "decker", "gator_shaman" }, nil, { "startup.option.samurai", "startup.option.decker", "startup.option.gator_shaman" }
end

-- Portraits attach to archetype IDs; gameplay records remain extracted templates.
function Startup.archetype_portraits()
    return {
        samurai = "menu.field.runner.portrait.0",
        decker = "menu.field.runner.portrait.1",
        gator_shaman = "menu.field.runner.portrait.2",
    }
end

-- ROM-derived title/archetype/save copy is shared text; this binds screen semantics.
function Startup.text_keys()
    return {
        options_title = "startup.options.title",
        options_separator = "startup.options.separator",
        archetype_heading_choose = "startup.archetype.heading.choose",
        archetype_heading_archetype = "startup.archetype.heading.archetype",
        archetype_separator = "startup.archetype.separator",
        archetype_gator_suffix = "startup.archetype.gator_shaman.suffix",
        no_save_0 = "startup.message.no_save.0",
        no_save_1 = "startup.message.no_save.1",
        no_save_2 = "startup.message.no_save.2",
        no_save_3 = "startup.message.no_save.3",
        save_success_0 = "startup.message.save_success.0",
        save_success_1 = "startup.message.save_success.1",
        save_success_2 = "startup.message.save_success.2",
    }
end
-- Boundary holds freeze/show black through blocking calls; counts follow FFDF88 traces and call structure (docs/ghidra/visual-audits/opening-intro-timeline.md).
local OPENING_HOLD = {
    AUDIO_FADE_0x53126 = 18,     -- 0x53126: six steps, wait_for_vblank_frames(2)
    PALETTE_PASSES_0x131C = 34,  -- 0x131C / 0x12F6: 17 passes x 2 VBlanks
}
Startup.OPENING_HOLD = OPENING_HOLD
function Startup.opening_intro_timeline()
    local H = OPENING_HOLD
    return {
        -- 0x5AF62 -> 0x1406: 34 palette + 22 decode frames; trace spans 56. [C]
        ["0x5AF62.load_title_font"] = "black." .. (H.PALETTE_PASSES_0x131C + 22),
        -- 0x7BA -> 0x1A9E -> 0x1D7A: +34 palette/+35 decode, then 0x12F6 before 0x1AC6; trace lag 720..754, reveal 880. [C]
        ["boot.title_setup"] =
            "black." .. (H.PALETTE_PASSES_0x131C + 35 + H.PALETTE_PASSES_0x131C),
        -- Seattle tail: 10 full-song frames after last visual change, incl. deferral. [H]
        ["0x5AF62.schedule_complete"] = "freeze.9",
        -- 0x53126 holds the last Seattle frame; song 0x11 starts at fade end.
        ["0x59D7C.begin_stage2"] = "freeze." .. H.AUDIO_FADE_0x53126,
        -- Wilderness 0x1406 decode: 30 lag frames.
        ["0x59D9C.install_wilderness_map_layers"] = "black.30",
        -- After ambush, 0x53126 holds the last wilderness frame.
        ["0x5AA96.begin_trivid_orchestrator"] = "freeze." .. H.AUDIO_FADE_0x53126,
        -- 0x5AA96 clears both planes; tri-vid decode takes 22 lag frames.
        ["0x5AA96.decode_trivid_source_streams"] = "black.22",
        -- 0x5AD1A -> 0x1406 decode after 0x131C: 23 lag frames.
        ["0x5AD1A.prepare_airport_resources"] = "black.23",
        -- 0x59D12: 0x131C + 1 lag, plane clears, 0x12F6, then 9 setup lags.
        ["0x59D12.enter_post_intro_mode"] =
            "black." .. (H.PALETTE_PASSES_0x131C + 1 + H.PALETTE_PASSES_0x131C + 9),
        -- 0x59CFE: 0x53126 and 0x07F0 setup to first picture: 91 frames, 37 lag.
        ["0x59CFE.prepare_mode_entry"] = "black." .. (H.AUDIO_FADE_0x53126 + 91),
        -- 0x07F0/0x12F6 reveals field; trace shows first walk step 30 frames later. [C]
        ["field.opening_auto_walk.armed"] = "fade_in.30",
        -- Motel-sign trigger: 0x53126 + dialogue load keep black 18 + 20 frames. [C]
        ["field.opening_auto_walk.consumed"] = "black." .. (H.AUDIO_FADE_0x53126 + 20),
    }
end
-- One-frame audio setup gaps: after 0x53126 until the next audio command.
function Startup.opening_audio_waits()
    -- New Game 0x07F0: 8 frames from 0x53126 end (3554) to 0x2900 song (3562). [C]
    return { ["field.opening_auto_walk.scene_music"] = "8" }
end
-- Opening-story copy is shared source text; the native cutscene owns placement and timing.
function Startup.opening_text_keys()
    return {
        time = "opening.story.time", place = "opening.story.place", team_cover = "opening.story.team_cover",
        team_runners = "opening.story.team_runners", team_wilderness = "opening.story.team_wilderness", without_warning = "opening.story.without_warning",
        ambushed = "opening.story.ambushed", massacre = "opening.story.massacre", captured = "opening.story.captured",
        slain = "opening.story.slain", tri_vid_recovered = "opening.story.tri_vid_recovered", national_news = "opening.story.national_news",
        brother_last_die = "opening.story.brother_last_die", spending = "opening.story.spending", vow = "opening.story.vow",
        brother_death = "opening.story.brother_death", landing = "opening.story.landing", flag_cab = "opening.story.flag_cab",
        last_credstick = "opening.story.last_credstick", transaction = "opening.story.transaction", motel = "opening.story.motel",
        redmond = "opening.story.redmond",
    }
end
function Startup.title_setup_plan(flags) local S, P, A = E.TitleSetup, E.TitleSetup.PALETTE, E.TitleSetup.ACTION; assert(flags >= 0 and flags <= 0xFF, "title setup palette flags"); return { A.PREPARE_SCENE_RESOURCES, A.LOAD_TITLE_RESOURCES, A.LOAD_TITLE_FONT, A.ADVANCE_PALETTE, P.FRAMES, (flags | P.BITS) & 0xFF } end; function Startup.title_text_visibility(action) local A = E.TitleSetup.TEXT_ACTION; assert(action == A.PROMPT_VARIANT_A or action == A.PROMPT_VARIANT_B or action == A.COPYRIGHT, "title text action"); return { action == A.PROMPT_VARIANT_A and 1 or 0, action == A.COPYRIGHT and 1 or 0 } end; return Startup
