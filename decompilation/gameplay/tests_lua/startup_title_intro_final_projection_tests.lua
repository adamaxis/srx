local E = require("enums")
local Startup = require("startup")

local F = E.TitleIntroFinalProjection
local descriptors = { 0x8000, 0x8001, 0x8002 }

local cases = {
    { 5, 0, 0, 0, 0, F.START_X, { 0, 0, 0, F.START_X, F.Y, F.PALETTE_FLAGS, F.NO_DRAW } },
    { 6, 0, 0, 0, 0, F.START_X, { F.FIRST_DELAY + 6, 1, descriptors[1], F.START_X + F.X_STEP, F.Y, F.PALETTE_FLAGS, F.DRAW } },
    { 7, 0, 9, 1, descriptors[1], F.START_X + F.X_STEP, { 9, 1, descriptors[1], F.START_X + 2 * F.X_STEP, F.Y, F.PALETTE_FLAGS, F.DRAW } },
    { 9, 0, 9, 1, descriptors[1], F.START_X + 2 * F.X_STEP, { 9 + F.SECOND_DELAY, 2, descriptors[2], F.START_X + 3 * F.X_STEP, F.Y, F.PALETTE_FLAGS, F.DRAW } },
    { 18, 0, 18, 2, descriptors[2], F.START_X + 4 * F.X_STEP, { 18 + F.THIRD_DELAY, 3, descriptors[3], F.START_X + 5 * F.X_STEP, F.Y, F.PALETTE_FLAGS, F.DRAW } },
    { 27, 0, 27, 3, descriptors[3], F.START_X + 5 * F.X_STEP, { 27, 3, descriptors[3], F.START_X + 5 * F.X_STEP, F.Y, F.PALETTE_FLAGS, F.NO_DRAW } },
}
for index, case in ipairs(cases) do
    local actual = Startup.advance_title_intro_final_projection(case[1], case[2], case[3], case[4], case[5], case[6], table.unpack(descriptors))
    for field, expected in ipairs(case[7]) do assert(actual[field] == expected, "final projection case " .. index .. " field " .. field) end
end

local assets, destinations = Startup.title_intro_final_text_assets(), Startup.title_intro_final_text_destinations()
local expected_assets = { F.TEXT_ASSET.LANDING, F.TEXT_ASSET.FLAG_CAB, F.TEXT_ASSET.LAST_CREDSTICK, F.TEXT_ASSET.TRANSACTION, F.TEXT_ASSET.MOTEL, F.TEXT_ASSET.REDMOND }
local expected_destinations = { F.TEXT_DESTINATION.LANDING, F.TEXT_DESTINATION.FLAG_CAB, F.TEXT_DESTINATION.LAST_CREDSTICK, F.TEXT_DESTINATION.TRANSACTION, F.TEXT_DESTINATION.MOTEL, F.TEXT_DESTINATION.REDMOND }
for index = 1, #expected_assets do assert(assets[index] == expected_assets[index] and destinations[index] == expected_destinations[index], "final intro text batch row " .. index) end

print("startup_title_intro_final_projection: passed")
