local E, Startup = require("enums"), require("startup")
local M, R = E.TitleIntroMotion, E.TitleIntroMotionResult
local sprites = { 0x3000, 0x3001, 0x3002, 0x3003, 0x3004 }
local reset = Startup.reset_title_intro_motion()
assert(reset[1] == 0 and reset[2] == 0, "motion reset")

local first = Startup.advance_title_intro_motion(0, 0, reset[1], reset[2], 0, 0, 0, 0x0200, table.unpack(sprites))
assert(first[1] == M.PHASES[1].DELAY and first[2] == 1 and first[3] == sprites[1] and
    first[4] == 1 and first[5] == 0 and first[6] == R.SPRITE and first[7] == 3 and
    first[8] == M.Y and first[9] == M.PALETTE_FLAGS, "motion first phase and scroll projection")

local second = Startup.advance_title_intro_motion(0x003C, 0, first[1], first[2], first[3], first[4], first[5], 0, table.unpack(sprites))
assert(second[1] == 0x0042 and second[2] == 2 and second[3] == sprites[2] and
    second[4] == 0x011E and second[5] == 4 and second[6] == R.SPRITE,
    "motion second phase and position seed")
local held = Startup.advance_title_intro_motion(0x003D, 0, second[1], second[2], second[3], second[4], second[5], 0, table.unpack(sprites))
assert(held[1] == second[1] and held[2] == second[2] and held[4] == second[4] + second[5] and
    held[6] == R.SPRITE, "motion draws between timed phase updates")

local finished = Startup.advance_title_intro_motion(0x0168, 0, 0x0168, 4, sprites[4], 0x0200, 0, 0, table.unpack(sprites))
assert(finished[1] == 0x01A4 and finished[2] == #M.PHASES and finished[6] == R.FINISHED and
    finished[7] == 0, "motion sequence cutoff")
local before_deadline = Startup.advance_title_intro_motion(0x0169, 0, finished[1], finished[2], finished[3], finished[4], finished[5], 0, table.unpack(sprites))
assert(before_deadline[6] == R.SPRITE, "finished motion retains source draw until next deadline")
local ended = Startup.advance_title_intro_motion(finished[1], 0, finished[1], finished[2], finished[3], finished[4], finished[5], 0, table.unpack(sprites))
assert(ended[6] == R.NO_OP, "finished motion stops at its next deadline")

local wrapped = Startup.advance_title_intro_motion(0xFFFA, 0xFFF0, 0xFFFA, 0, 0, 0, 0, 0xFF00, table.unpack(sprites))
assert(wrapped[1] == (0xFFFA + M.PHASES[1].DELAY) % M.WORD_MODULUS and
    wrapped[4] == 1 and wrapped[7] == 0x0100, "motion deadline and projection wrap as words")
print("startup_title_intro_motion: passed")
