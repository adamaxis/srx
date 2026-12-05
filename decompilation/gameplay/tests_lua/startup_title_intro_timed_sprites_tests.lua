local E = require("enums")
local Startup = require("startup")

local descriptors = { 0x5000, 0x5001, 0x5002, 0x5003, 0x5004, 0x5005 }
local cases = {
    { 0, 0, 0, 0, { 8, 1, 0x5000, E.TitleIntroTimedSprite.DRAW } },
    { 7, 8, 1, 0x5000, { 8, 1, 0x5000, E.TitleIntroTimedSprite.DRAW } },
    { 8, 8, 1, 0x5000, { 16, 2, 0x5001, E.TitleIntroTimedSprite.DRAW } },
    { 40, 40, 5, 0x5004, { 48, 6, 0x5005, E.TitleIntroTimedSprite.DRAW } },
    { 48, 48, 6, 0x5005, { 48, 6, 0x5005, E.TitleIntroTimedSprite.NO_DRAW } },
}

assert(E.TitleIntroTimedSprite.DESCRIPTOR_COUNT == #descriptors,
       "timed sprite descriptor count matches source list")
assert(E.TitleIntroTimedSprite.FRAME_INTERVAL == 8,
       "timed sprite deadline interval")
for index, case in ipairs(cases) do
    local actual = Startup.advance_title_intro_timed_sprites(
        case[1], case[2], case[3], case[4], table.unpack(descriptors))
    for field, expected in ipairs(case[5]) do
        assert(actual[field] == expected,
               "timed sprite case " .. index .. " field " .. field)
    end
end

print("startup_title_intro_timed_sprites: 22/22")
