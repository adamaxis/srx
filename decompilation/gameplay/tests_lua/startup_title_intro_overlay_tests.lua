local E = require("enums")
local Startup = require("startup")
local O, A = E.TitleIntroOverlay, E.TitleIntroOverlayAction
local sprites, final_sprite = { 0x8100, 0x8101, 0x8102, 0x8103, 0x8104, 0x8105 }, 0x8200

local function advance(current, start, next_frame, phase, scroll, horizontal, dirty)
    local descriptors = { table.unpack(sprites) }; descriptors[#descriptors + 1] = final_sprite
    return Startup.advance_title_intro_overlay(current, start, next_frame, phase,
        scroll, horizontal, dirty, table.unpack(descriptors))
end

local phase = advance(0, 0, 0, 0, 0, 0, 0)
assert(phase[1] == O.PHASES[1].DELAY and phase[2] == 1 and phase[3] == 0 and
    phase[7] == A.PHASE and phase[8] == sprites[1], "first overlay phase")
assert(phase[9] == O.PHASE_DESTINATION and phase[10] == O.PHASE_COLUMNS and
    phase[11] == O.PHASE_ROWS and phase[12] == O.PHASE_FLAGS and
    phase[13] == O.PHASE_ROW_DELTA and phase[14] == O.PHASE_STREAM_STRIDE,
    "overlay phase request")

local held = advance(11, 0, 12, 1, 0, 0, 0)
assert(held[1] == 12 and held[2] == 1 and held[7] == A.NONE and held[8] == 0,
    "overlay phase deadline")
local pan = advance(O.SCROLL_START, 0, 300, 2, 0, 0, 0)
assert(pan[3] == O.SCROLL_INCREMENT and pan[4] == 0 and pan[5] == 1 and
    pan[6] == O.SCROLL_DIRTY_BIT and pan[7] == A.NONE,
    "overlay starts accumulating scroll at the source frame")
local wrapped_pan = advance(O.SCROLL_START + 1, 0, 300, 2,
    O.SCROLL_INCREMENT, 0, O.SCROLL_DIRTY_BIT)
assert(wrapped_pan[3] == O.SCROLL_INCREMENT * 2 and wrapped_pan[4] == 1,
    "overlay publishes accumulated high-byte scroll")

local final = advance(O.FINAL_ELAPSED, 0, 0, 0, 0x2FD0, 4, 0x04)
assert(final[4] == 0 and final[5] == 1 and final[7] == A.FINAL and
    final[8] == final_sprite and final[15] == O.FINAL_AUDIO and
    final[16] == 1 and final[17] == 1, "terminal overlay services")
assert(final[9] == O.FINAL_DESTINATION and final[10] == O.FINAL_COLUMNS and
    final[11] == O.FINAL_ROWS and final[12] == O.FINAL_FLAGS and
    final[13] == O.FINAL_ROW_DELTA and final[14] == O.FINAL_STREAM_STRIDE,
    "terminal overlay request")
local ended = advance(O.FINAL_ELAPSED + 1, 0, 0, 3, final[3], final[4], final[6])
assert(ended[5] == 0 and ended[7] == A.NONE, "overlay stops after terminal frame")

print("startup_title_intro_overlay: passed")
