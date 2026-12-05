local E, Startup = require("enums"), require("startup")
local K, S = E.TitleIntroSweepKind, E.TitleIntroSweep
local targeted = {
    { 0x00BB, 0x002A, 0x0040 }, { 0x00A3, 0x0030, 0x0040 },
    { 0x0113, 0x004E, 0x0145 }, { 0x00E3, 0x0030, 0x0183 },
    { 0x00F8, 0x006A, 0x0040 }, { 0x0105, 0x002A, 0x0104 },
    { 0x00BC, 0x003C, 0x0040 },
}
local linear_a = { {0x00AC,0x0030}, {0x00E6,0x003C}, {0x00BB,0x0030}, {0x0116,0x003C}, {0x00B1,0x0030}, {0x012A,0x003C}, {0x00AC,0x0030}, {0x0116,0x003C} }
local linear_b = { {0x0120,0x0036}, {0x00D7,0x0048}, {0x0094,0x0036}, {0x00A6,0x0048}, {0x010C,0x0036}, {0x00E2,0x0048}, {0x00C4,0x0036}, {0x00F8,0x0048} }
for i, row in ipairs(targeted) do local actual = S.TARGETED.PHASES[i]; assert(actual.Y == row[1] and actual.DELAY == row[2] and actual.TARGET_X == row[3], "targeted sweep phase data") end
for i, row in ipairs(linear_a) do assert(S.LINEAR_A.PHASES[i].Y == row[1] and S.LINEAR_A.PHASES[i].DELAY == row[2], "linear A sweep phase data") end
for i, row in ipairs(linear_b) do assert(S.LINEAR_B.PHASES[i].Y == row[1] and S.LINEAR_B.PHASES[i].DELAY == row[2], "linear B sweep phase data") end
local descriptors = { 101, 102, 103, 104, 105, 106, 107, 108 }
local first = Startup.advance_title_intro_sweep(K.TARGETED, 0, 0, 0, 0, 0, 0, 0, table.unpack(descriptors, 1, 7))
assert(first[1] == targeted[1][2] and first[2] == 1 and first[3] == 101 and first[4] == 0x01F7 and first[5] == targeted[1][1] and first[6] == targeted[1][3] and first[7] == 1 and first[9] == 0x01F7 and first[10] == 0x00D3 and first[11] == S.PALETTE, "targeted sweep entry motion")
local waits = Startup.advance_title_intro_sweep(K.TARGETED, 1, first[1], first[2], first[3], 0x0037, first[5], first[6], table.unpack(descriptors, 1, 7))
assert(waits[7] == 0 and waits[4] == 0x0037, "targeted sweep target cutoff")
local linear = Startup.advance_title_intro_sweep(K.LINEAR_A, 0, 0, 0, 0, 0, 0, 0, table.unpack(descriptors))
assert(linear[1] == 0x0030 and linear[3] == 101 and linear[4] == 0x01F8 and linear[10] == 0x00C4, "linear A entry motion")
local terminal = Startup.advance_title_intro_sweep(K.LINEAR_B, 9, 9, #S.LINEAR_B.PHASES, 108, 0x0038, 0x00F8, 0, table.unpack(descriptors))
assert(terminal[7] == 0 and terminal[3] == 108 and terminal[4] == 0x0038, "linear sweep terminal phase")
print("startup_title_intro_sweeps: passed")
