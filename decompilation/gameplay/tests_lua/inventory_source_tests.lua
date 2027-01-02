package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local Items = require("items")
local Source = require("menu.rules.inventory_source")
local effects = { medkit = 1, stim_patch = 2, trauma_patch = 3 }
local checks = 0
for _, definition in ipairs(Items.catalog) do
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
print("inventory source tests: " .. checks .. "/4 passed")
