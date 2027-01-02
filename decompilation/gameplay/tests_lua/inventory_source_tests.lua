package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local Items = require("items")
local Source = require("menu.rules.inventory_source")
local effects = { medkit = 1, stim_patch = 2, trauma_patch = 3 }
local checks = 0
for _, definition in ipairs(Items.catalog) do
    local expected = definition.use_profile == "first_aid" and
        effects[definition.use_effect_profile] or definition.weapon and 4 or
        definition.throwable_action and 5 or 0
    assert(Source.inspect_source_item(
        definition.source_inventory_code, false)[4] == expected)
    checks = checks + 1
    if definition.use_profile == "first_aid" then
        local result = Source.inspect_source_item(
            definition.source_inventory_code, 1)
        assert(result[1] == 1 and
               result[4] == effects[definition.use_effect_profile])
        checks = checks + 1
    end
end
local code = Items.by_id.medkit.source_inventory_code
local packed = { code, code, 0, 0, 0, 0, 0, 0,
    2, 3, 0, 0, 0, 0, 0, 0 }
local result = Source.consume_source_item(code, 0, table.unpack(packed))
assert(result[1] == 1 and result[2] == code and result[3] == 1 and
       packed[2] == code and packed[10] == 3)
checks = checks + 1
local frag = Items.by_id.frag.source_inventory_code
local thrown = { frag, frag, 0, 0, 0, 0, 0, 0,
    3, 1, 0, 0, 0, 0, 0, 0 }
assert(Source.first_empty_slot({ 1, 2, 0, 0, 0, 0, 0, 0 },
    { rows = 4, columns = 2 }) == 3)
assert(Source.first_empty_slot({ 1, 2, 3, 4, 5, 6, 7, 8 },
    { rows = 4, columns = 2 }) == nil)
checks = checks + 2
local spent = Source.consume_source_item(frag, 1, table.unpack(thrown))
assert(spent[1] == 2 and spent[2] == 0 and spent[3] == 0)
checks = checks + 1
local discarded = Source.consume_source_item(frag, 0, table.unpack(thrown))
assert(discarded[1] == 1 and discarded[2] == frag and discarded[3] == 2)
checks = checks + 1
print("inventory source tests: " .. checks .. "/" .. checks .. " passed")
