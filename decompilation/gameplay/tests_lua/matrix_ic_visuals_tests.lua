package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local Visuals = require("menu.rules.matrix_ic_visuals")
local Mode = require("enums").MatrixWorldEffectMode
local node = { ic_condition = 10 }
-- Independent t_ic0..6 pattern hashes: armed f456, first real-type frame f457.
local captures = {
    { Mode.MODE_01, { {457,1}, {459,1}, {460,2}, {463,3}, {466,0}, {469,1} } },
    { Mode.MODE_02, { {457,1}, {464,1}, {465,2}, {473,3}, {481,4}, {489,5}, {497,0}, {505,1} } },
    { Mode.MODE_03, { {457,1}, {462,1}, {463,2}, {469,3}, {475,4}, {481,5}, {487,0}, {493,1} } },
    { Mode.MODE_06, { {457,1}, {459,1}, {460,2}, {463,3}, {466,0}, {469,1} } },
    { Mode.MODE_07, { {457,1}, {459,1}, {460,2}, {463,3}, {466,0}, {469,1} } },
    { Mode.MODE_00, { {457,1}, {478,4}, {484,4}, {485,5}, {492,6}, {499,7}, {527,11}, {534,12}, {541,13}, {548,0}, {576,4} } },
    { Mode.MODE_08, { {457,1}, {523,7}, {533,7}, {534,8}, {545,9}, {556,10}, {589,13}, {600,14}, {677,21}, {687,21}, {688,22}, {699,23} } },
}
for _, capture in ipairs(captures) do
    local armed = Visuals.view(node, { frame = 456, arrived_at = 384, armed_at = 456, resolved_type = capture[1] })
    assert(armed.name == "unknown", "armed frame retains Unknown for type " .. capture[1])
    for _, sample in ipairs(capture[2]) do
        local view = Visuals.view(node, { frame = sample[1], arrived_at = 384, armed_at = 456, resolved_type = capture[1] })
        assert(view.visible and view.asset_mode == capture[1] and view.asset_frame == sample[2],
            "ROM IC pattern at frame " .. sample[1] .. " type " .. capture[1])
        assert(view.x_offset == 0 and view.y_offset == 0, "ROM asset keeps its own sprite origin")
    end
end
for _, sample in ipairs({ {54, 3}, {55, 2}, {70, 2}, {71, 2} }) do local dump = Visuals.view(node, { frame = 1200, arrived_at = 384, armed_at = 456, resolved_type = Mode.MODE_02, dump_frame = sample[1] }); assert(dump.asset_mode == Mode.MODE_02 and dump.asset_frame == sample[2], "ROM t_kdmg Killer pattern holds through dump frame " .. sample[1]) end
for _, sample in ipairs({ {384,1}, {394,1}, {395,2}, {406,3}, {417,4}, {428,5}, {439,0}, {450,1} }) do
    local view = Visuals.view(node, { frame = sample[1], arrived_at = 384, resolved_type = Mode.MODE_01 })
    assert(view.name == "unknown" and view.asset_frame == sample[2] and view.x_offset == 0 and view.y_offset == 0,
        "Unknown spin and baked bob at " .. sample[1])
end
assert(not Visuals.view(node, { frame = 383, arrived_at = 384 }).visible, "IC hidden before arrival")
assert(Visuals.view(node, { frame = 384, arrived_at = 384, knowledge = 1, resolved_type = Mode.MODE_01 }).name == "barrier", "Analyze reveals the type")
-- ROM 0x1A908..0x1AB18 selects the revealed descriptor, without a condition-dependent tint or spin variant.
node.ic_condition = 8
local damaged = Visuals.view(node, { frame = 460, arrived_at = 384, armed_at = 456, resolved_type = Mode.MODE_01 })
assert(damaged.name == "barrier" and damaged.asset_mode == Mode.MODE_01 and damaged.asset_frame == 2,
    "damaged Barrier retains the captured revealed spin rather than an invented tint")
for _, sample in ipairs({ {696, 0, false}, {697, 1, true}, {900, 1, true} }) do
    local portrait = Visuals.view(node, { frame = sample[1], arrived_at = 384, armed_at = 456,
        resolved_type = Mode.MODE_08, actions_started = sample[2] })
    assert(portrait.deck_portrait_visible == sample[3] and portrait.deck_portrait_x == 16 and portrait.deck_portrait_y == 184,
        "Black IC human portrait starts with the first turn and persists, ROM frame " .. sample[1])
end
assert(not Visuals.view(node, { frame = 697, arrived_at = 384, resolved_type = Mode.MODE_02, actions_started = 1 }).deck_portrait_visible,
    "ordinary attack IC retains the decker portrait")
node.ic_condition = 0
assert(not Visuals.view(node, { frame = 384, arrived_at = 384 }).visible, "beaten node has no IC")
assert(Visuals.view(node, { frame = 950, arrived_at = 384, resolved_type = Mode.MODE_08, human_portrait = true }).deck_portrait_visible,
    "human portrait persists after the Black IC crashes")
for _, sample in ipairs({ {1,Mode.MODE_01}, {9,Mode.MODE_01}, {10,Mode.CRASH,0}, {15,Mode.CRASH,0}, {16,Mode.CRASH,1}, {22,Mode.CRASH,2}, {28,Mode.CRASH,3}, {34,Mode.CRASH,4}, {40,Mode.CRASH,5}, {45,Mode.CRASH,5} }) do
    local crash = Visuals.view(node, { frame = 280 + sample[1], arrived_at = 1, armed_at = 1, resolved_type = Mode.MODE_01, crash_frame = sample[1] })
    assert(crash.visible and crash.asset_mode == sample[2] and (sample[3] == nil or crash.asset_frame == sample[3]),
        "ROM t_kill crash sprite phase at +" .. sample[1])
end
assert(not Visuals.view(node, { frame = 326, arrived_at = 1, crash_frame = 46 }).visible, "crash sprite ends before the dive at +46")
