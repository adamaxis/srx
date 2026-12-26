-- Command overview return timing from the source field-entry palette handoff.
-- ROM 0xB62 calls menu loop 0x10D30; its field return reaches 0x2BD2 ->
-- 0x131C. That routine repeats 0x1088 CRAM decrements after the 0x1342
-- frame wait. Seven visible two-level decreases take bright Genesis channels
-- to black; emulator routes e3/e4 establish the root-close offsets and the
-- field reload hold after that palette work [C].
local E = require("enums")

local M = {}
local Phase = E.FieldReturnTransitionPhase
local Timing = E.FieldReturnTransitionTiming

function M.new()
    return {
        active = true,
        elapsed_frames = 0,
        phase = Phase.MENU_FADE_OUT,
        palette_step = 0,
    }
end

function M.advance(state)
    if not state.active then return state end

    state.elapsed_frames = state.elapsed_frames + 1
    local frame = state.elapsed_frames
    if frame < Timing.FADE_OUT_FIRST_FRAME then
        state.phase = Phase.MENU_FADE_OUT
        state.palette_step = 0
    elseif frame <= Timing.FADE_OUT_LAST_FRAME then
        state.phase = Phase.MENU_FADE_OUT
        state.palette_step = (frame - 1) // 2
    elseif frame <= Timing.BLACK_HOLD_LAST_FRAME then
        state.phase = Phase.BLACK_HOLD
        state.palette_step = Timing.PALETTE_STEPS
    elseif frame < Timing.FIELD_LIVE_FRAME then
        state.phase = Phase.FIELD_FADE_IN
        state.palette_step = (frame - 98) // 2
    else
        state.active = false
        state.phase = Phase.COMPLETE
        state.palette_step = 0
    end
    return state
end

-- Closing ordinary dialogue reloads the field (ROM 0xB34 -> 0x2BD2 -> 0x8C0).
-- GPGX: the HUD fades out through frame 16, the field is black until 90,
-- and control returns after the 17 fade-in passes at frame 121.
-- Palette values 0..9 are field fade-in darkness; 16..23 are HUD fade-out.
function M.dialogue_palette(elapsed)
    if elapsed <= 16 then
        return {16 + math.min(7, math.max(0, (elapsed - 2) // 2))}
    elseif elapsed < 90 then
        return {9}
    elseif elapsed < E.DialogueTransitionFrames.MODAL_RETURN then
        return {9 - math.min(7, 1 + (elapsed - 89) // 2)}
    end
    return {0}
end

function M.modal_palette(duration, remaining)
    if duration == E.DialogueTransitionFrames.MODAL_RETURN then
        return M.dialogue_palette(duration - remaining)
    end
    -- Leaving a shop or terminal fades out the whole screen (ROM 0x131C, 0x2BD2).
    -- GPGX: black by frame 13; field fades in from 99 (shop) or 105 (terminal).
    local fade_in = duration == 130 and 99 or duration == 136 and 105
    if fade_in then
        local elapsed = duration - remaining
        if elapsed <= 16 then
            return M.dialogue_palette(elapsed)
        elseif elapsed < fade_in then
            return {9}
        end
        return M.dialogue_palette(elapsed - fade_in + 90)
    end
    -- Other modal returns retain their existing fade-in.
    return {(remaining * 9 + duration // 2) // duration}
end

return M
