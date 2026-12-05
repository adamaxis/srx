local E, Startup = require("enums"), require("startup")
local Batch, Late = E.TitleIntroLateBatch, E.TitleIntroLate
local function rows(batch, ...)
    local values = Startup.title_intro_late_text_batch(batch, ...)
    assert(#values % 3 == 0, "late text row shape")
    return values
end
local middle = rows(Batch.MIDDLE, 11, 12, 13)
assert(middle[1] == 11 and middle[2] == 0x2186 and middle[3] == 0xE000 and middle[7] == 13, "middle story text batch")
local center = rows(Batch.CENTER, 21, 21, 21)
assert(center[1] == 21 and center[4] == 21 and center[7] == 21 and center[8] == 0x2386, "center clearing rows")
local late = rows(Batch.LATE, 31, 32, 33)
assert(late[2] == 0x2106 and late[5] == 0x2206 and late[8] == 0x2306 and late[9] == 0xE000, "late story text batch")
local scroll_text = rows(Batch.SCROLL, 41, 41, 41, 41, 41)
assert(#scroll_text == 15 and scroll_text[2] == 0x2106 and scroll_text[14] == 0x2306 and scroll_text[15] == 0xA000, "scroll text rows")

local S = Late.SCROLL
local moved = Startup.advance_title_intro_scroll(S.FILL_X, false, 0)
assert(moved[1] == S.FILL_X - S.STEP and moved[2] == 1 and moved[3] == S.DIRTY_MOVE and moved[4] == 1, "scroll transition fill and movement")
local stopped = Startup.advance_title_intro_scroll(S.END_X - 1, true, 7)
assert(stopped[1] == S.END_X - 1 and stopped[3] == 7 and stopped[4] == 0, "scroll terminal bound")
local fade = Startup.advance_title_intro_scroll_fade(S.CLEAR_X, 0, 0)
assert(fade[1] == 1 and fade[2] == S.DIRTY_FADE and fade[3] == 1, "transition clear and fade start")
local capped = Startup.advance_title_intro_scroll_fade(S.CLEAR_X - 1, S.FADE_MAX, S.DIRTY_FADE)
assert(capped[1] == S.FADE_MAX and capped[3] == 0, "transition fade cap")

local descriptors = { 101, 102, 103, 104, 105, 106 }
local initial = Startup.advance_title_intro_late_animation(0, 0, 0, 0, 0, 0, 0, 0, 0, 0x7C00, 0xB700, 201, 202, 0, table.unpack(descriptors))
assert(initial[1] == 6 and initial[2] == 1 and initial[3] == 101 and initial[4] == 1 and initial[5] == 0x1FC and initial[6] == 0xEF, "pulse start and draw request")
assert(initial[13] == 0 and initial[17] == Late.LANDING.PALETTE and initial[18] == 1 and initial[19] == 1 and initial[20] == Late.SERVICE_DIRTY, "landing lead-in and animation service state")
local landed = Startup.advance_title_intro_late_animation(0x226, initial[1], initial[2], initial[3], 0, 0, 0, 0, 0, 0x7C00, 0xE800, 201, 202, 0, table.unpack(descriptors))
assert(landed[9] == 1 and landed[13] == 1 and landed[14] == 202 and landed[15] == 0x7C and landed[16] == 0x110, "landing special descriptor window")
local event_elapsed, visual_elapsed = { 550, 586, 676, 748, 766, 802, 820 }, { 550, 612, 732, 792, 852 }
local visual_x, visual_y, visual_sprite = { 0x7C, 0xA9, 0xDD, 0xE7, 0xEE }, { 0xDF, 0xEE, 0x108, 0x11C, 0x122 }, { 201, 201, 201, 202, 201 }
local next_frame, phase, sprite, x_acc, y_acc, event_index, visual_index = 0, 0, 0, 0x7C00, 0xB700, 0, 0
for elapsed = 225, 852 do
    local frame = 1000 + elapsed
    local result = Startup.advance_title_intro_late_animation(frame, 0, 0, 0, -0x200, 1000, next_frame, phase, sprite, x_acc, y_acc, 201, 202, 0, table.unpack(descriptors))
    next_frame, phase, sprite, x_acc, y_acc = result[8], result[9], result[10], result[11], result[12]
    while event_index < #event_elapsed and elapsed >= event_elapsed[event_index + 1] do event_index = event_index + 1 end
    assert(phase == event_index and ((elapsed <= 549 and result[13] == 0) or (elapsed > 549 and result[13] == 1)), "landing event timing and draw cadence")
    if elapsed == visual_elapsed[visual_index + 1] then
        visual_index = visual_index + 1
        assert(result[15] == visual_x[visual_index] and result[16] == visual_y[visual_index] and result[14] == visual_sprite[visual_index], "landing trajectory sample")
    end
end
assert(event_index == #event_elapsed and visual_index == #visual_elapsed and next_frame == 1820, "landing schedule completion")

local words = {}; for index = 1, E.TitleIntroLate.ENTITY_COLOR.COUNT * E.TitleIntroLate.ENTITY_COLOR.WORDS do words[index] = 0 end
local filled = Startup.set_title_intro_entity_colors(1, 0x0EEE, table.unpack(words))
assert(filled[16] == 0x0EEE and filled[15] == 0 and filled[30] == 0x0EEE, "entity palette fill boundaries")
local stepped = Startup.step_title_intro_entity_colors(1, table.unpack(filled))
assert(stepped[16] == 0x0CCC and stepped[30] == 0x0CCC and stepped[31] == 0, "entity palette component step")
print("startup_title_intro_late: passed")
