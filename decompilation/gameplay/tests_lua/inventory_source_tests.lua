package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local Items = require("items")
local Source = require("menu.rules.inventory_source")
local effects = { medkit = 1, stim_patch = 2, trauma_patch = 3 }
for _, definition in ipairs(Items.catalog) do
    local expected = definition.use_profile == "first_aid" and
        effects[definition.use_effect_profile] or definition.weapon and 4 or
        definition.throwable_action and 5 or 0
    assert(Source.inspect_source_item(
        definition.source_inventory_code, false)[4] == expected)
    if definition.use_profile == "first_aid" then
        local result = Source.inspect_source_item(
            definition.source_inventory_code, 1)
        assert(result[1] == 1 and
               result[4] == effects[definition.use_effect_profile])
    end
end
local code = Items.by_id.medkit.source_inventory_code
local packed = { code, code, 0, 0, 0, 0, 0, 0,
    2, 3, 0, 0, 0, 0, 0, 0 }
local result = Source.consume_source_item(code, 0, table.unpack(packed))
assert(result[1] == 1 and result[2] == code and result[3] == 1 and
       packed[2] == code and packed[10] == 3)
local frag = Items.by_id.frag.source_inventory_code
local thrown = { frag, frag, 0, 0, 0, 0, 0, 0,
    3, 1, 0, 0, 0, 0, 0, 0 }
assert(Source.first_empty_slot({ 1, 2, 0, 0, 0, 0, 0, 0 },
    { rows = 4, columns = 2 }) == 3)
assert(Source.first_empty_slot({ 1, 2, 3, 4, 5, 6, 7, 8 },
    { rows = 4, columns = 2 }) == nil)
local spent = Source.consume_source_item(frag, 1, table.unpack(thrown))
assert(spent[1] == 2 and spent[2] == 0 and spent[3] == 0)
local discarded = Source.consume_source_item(frag, 0, table.unpack(thrown))
assert(discarded[1] == 1 and discarded[2] == frag and discarded[3] == 2)
local passkey = Items.by_id.maglock_passkey.source_inventory_code
local kit = Items.by_id.electronic_kit.source_inventory_code
local stacks = { frag, 0, frag, 0, frag, 0, 0, 0,
    3, 0, 2, 0, 1, 0, 0, 0 }
local profiles = {
    { passkey, "maglock_passkey", 5, 5 },
    { kit, "electronics_kit", 0, 1 },
    { passkey, "field_grenade", 4, -1 },
    { frag, "field_grenade", 1, 1 },
}
for _, case in ipairs(profiles) do
    assert(Source.inspect_source_item(case[1], false, case[2], case[3])[4] ==
           case[4])
end
local profile_spent = Source.consume_source_item(
    frag, 4, table.unpack(stacks))
assert(table.concat(profile_spent, ",") == "5,0,0")
-- ROM 0x2177E..0x21796: without a selection, consume the last matching slot.
assert(table.concat(Source.consume_source_item(frag, -1,
    table.unpack(stacks)), ",") == "5,0,0")
stacks[5], stacks[13] = 0, 0
assert(table.concat(Source.consume_source_item(frag, -1,
    table.unpack(stacks)), ",") == "3," .. frag .. ",1")
assert(table.concat(Source.consume_source_item(frag, 0,
    table.unpack(stacks)), ",") == "1," .. frag .. ",2")
local empty_stacks = {}
for i = 1, 16 do empty_stacks[i] = 0 end
assert(table.concat(Source.consume_source_item(frag, -1,
    table.unpack(empty_stacks)), ",") == "0,0,0")

local transferable
for _, definition in ipairs(Items.catalog) do
    if definition.flags.tradeable and definition.weapon then
        transferable = definition.source_inventory_code
        break
    end
end
assert(transferable)
local function try_transfer(source_code, destination_code, requested)
    local view = {}
    for i = 1, 48 do view[i] = 0 end
    view[2] = source_code
    view[27] = destination_code
    return Source.transfer_source_item(1, requested, 2, 1, source_code,
        4, 0, 0, 0, table.unpack(view))
end
local moved = try_transfer(transferable, 0, transferable)
assert(moved[1] == 1 and moved[4] == 4 and moved[6] == transferable)
local occupant = code ~= transferable and code or frag
assert(occupant ~= transferable)
assert(try_transfer(transferable, occupant, transferable)[1] == 0)
assert(try_transfer(occupant, 0, transferable)[1] == 0)
assert(try_transfer(0, 0, transferable)[1] == 0)

print("inventory source tests passed")
