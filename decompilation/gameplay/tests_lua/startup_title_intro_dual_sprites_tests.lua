local E, Startup = require("enums"), require("startup")
local D, C = E.TitleIntroDualSprite, E.TitleIntroDualSpriteControl
local sprites = { 0x4000, 0x4001, 0x4002, 0x4003, 0x4010, 0x4011, 0x4012, 0x4013 }
local reset = Startup.control_title_intro_dual_sprites(C.RESET, 20, 3, 0)
assert(reset[1] == 0 and reset[2] == 0 and reset[3] == 1, "dual sprite reset")

local first = Startup.advance_title_intro_dual_sprites(0, reset[1], reset[2], 0, 0, reset[3], table.unpack(sprites))
assert(first[1] == D.FRAME_INTERVAL and first[2] == 1 and first[3] == sprites[1] and
    first[4] == sprites[D.PHASE_COUNT + 1] and first[5] == 1 and first[6] == 1,
    "dual sprite first pair")
assert(first[7] == D.LEFT_X and first[8] == D.LEFT_Y and first[9] == D.PALETTE_FLAGS and
    first[10] == D.RIGHT_X and first[11] == D.RIGHT_Y and first[12] == D.PALETTE_FLAGS,
    "dual sprite render requests")
local held = Startup.advance_title_intro_dual_sprites(D.FRAME_INTERVAL - 1, first[1], first[2], first[3], first[4], first[5], table.unpack(sprites))
assert(held[1] == first[1] and held[2] == first[2] and held[3] == first[3] and
    held[4] == first[4] and held[6] == 1, "dual sprites retain pair before deadline")
local second = Startup.advance_title_intro_dual_sprites(D.FRAME_INTERVAL, first[1], first[2], first[3], first[4], first[5], table.unpack(sprites))
assert(second[1] == D.FRAME_INTERVAL * 2 and second[2] == 2 and
    second[3] == sprites[2] and second[4] == sprites[D.PHASE_COUNT + 2], "dual sprite cadence")

local stopped = Startup.control_title_intro_dual_sprites(C.STOP, second[1], second[2], second[5])
local inactive = Startup.advance_title_intro_dual_sprites(12, stopped[1], stopped[2], second[3], second[4], stopped[3], table.unpack(sprites))
assert(stopped[1] == second[1] and stopped[2] == second[2] and stopped[3] == 0 and
    inactive[6] == 0 and inactive[3] == second[3] and inactive[4] == second[4],
    "dual sprites stop without consuming a descriptor")
local restarted = Startup.control_title_intro_dual_sprites(C.RESET, 12, 2, 0)
local resumed = Startup.advance_title_intro_dual_sprites(12, restarted[1], restarted[2], 0, 0, restarted[3], table.unpack(sprites))
assert(resumed[1] == D.FRAME_INTERVAL + 12 and resumed[2] == 1 and
    resumed[3] == sprites[1] and resumed[6] == 1, "dual sprite reset resumes first phase")
print("startup_title_intro_dual_sprites: passed")
