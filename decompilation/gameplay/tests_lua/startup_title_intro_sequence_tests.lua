local E = require("enums")
local Startup = require("startup")
local S = E.TitleIntroSequence
local A = E.TitleIntroSequenceAction
local sprites = { 0x8000, 0x8001, 0x8002, 0x8003 }

local function advance(frame, next_frame, stage)
    return Startup.advance_title_intro_sequence(frame, next_frame, stage, table.unpack(sprites))
end

local function check(frame, next_frame, stage, expected_frame, expected_stage, first, second, sprite)
    local result = advance(frame, next_frame, stage)
    assert(result[1] == expected_frame and result[2] == expected_stage, "sequence state at " .. frame)
    assert(result[3] == first and result[4] == second and result[5] == sprite, "sequence actions at " .. frame)
    assert(result[6] == S.SPRITE_DESTINATION and result[7] == S.SPRITE_COLUMNS and
        result[8] == S.SPRITE_ROWS and result[9] == S.SPRITE_PALETTE_FLAGS and
        result[10] == S.SPRITE_ROW_DELTA and result[11] == S.SPRITE_STREAM_STRIDE and
        result[12] == S.TRANSITION_AUDIO and result[13] == S.TRANSITION_START_COLOR and
        result[14] == S.TRANSITION_COLOR and result[15] == S.ANCHOR_X and
        result[16] == S.ANCHOR_Y, "sequence output data at " .. frame)
end

check(0, 0, 0, S.STAGES[1].DELAY, 1, A.RENDER_SPRITE, A.NONE, sprites[1])
check(11, 12, 1, 12, 1, A.NONE, A.NONE, 0)
check(12, 12, 1, 36, 2, A.RENDER_SPRITE, A.NONE, sprites[2])
check(36, 36, 2, 96, 3, A.RENDER_SPRITE, A.NONE, sprites[3])
check(96, 96, 3, 108, 4, A.RENDER_SPRITE, A.NONE, sprites[4])
check(108, 108, 4, 117, 5, A.PLAY_AUDIO, A.STAGE_TRANSITION, 0)
check(144, 144, 8, 153, S.ANCHOR_STAGE, A.REPEATED_STAGE, A.SET_ANCHOR, 0)
check(171, 171, 11, 180, S.COMPLETION_STAGE, A.REPEATED_STAGE, A.FINAL_OVERLAY, 0)
check(172, 180, 12, 180, 12, A.NONE, A.NONE, 0)
check(65530, 65530, 0, 6, 1, A.RENDER_SPRITE, A.NONE, sprites[1])
check(0, 6, 1, 6, 1, A.NONE, A.NONE, 0)

print("startup_title_intro_sequence: passed")
