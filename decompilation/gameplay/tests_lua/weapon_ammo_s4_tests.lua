-- ROM 0x36FC displays loaded rounds; reserve clips are a separate field.
package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local Inventory = require("menu.rules.inventory")
local checks, failures = 0, 0
local function check(value, label)
    checks = checks + 1
    if not value then
        failures = failures + 1
        io.write("FAIL ", label, "\n")
    end
end
local function item(id, column)
    return { id = id, cell = { column = column, row = 0 } }
end
local function equip(runner, weapon, old_capacity, new_capacity)
    return Inventory.toggle_equipment(runner, weapon, old_capacity,
                                      new_capacity)
end

-- Direct post-sale/post-purchase state: ROM 0x1275C clears loaded rounds;
-- 0x57A2E writes the purchased item but does not load its magazine.
local with_clips = item("model_101t", 0)
local replacement = { equipment = { with_clips }, rounds = 0, clips = 3 }
check(equip(replacement, with_clips, 0, 12) == "equipped" and
      replacement.equipped_weapon_id == "model_101t" and
      replacement.rounds == 0 and replacement.clips == 3,
      "sold loaded gun then buy/equip with clips leaves HUD 00 and 3 reserve")

local without_clips = item("model_101t", 0)
local empty = { equipment = { without_clips }, rounds = 0, clips = 0 }
check(equip(empty, without_clips, 0, 12) == "equipped" and
      empty.equipped_weapon_id == "model_101t" and empty.rounds == 0 and
      empty.clips == 0,
      "sold loaded gun then buy/equip without clips leaves HUD 00 and no reserve")

local streetline, model = item("streetline", 0), item("model_101t", 1)
local switching = { equipment = { streetline, model },
    equipped_weapon_id = "streetline", equipped_weapon_cell = streetline.cell,
    rounds = 3, clips = 2 }
local model_result = equip(switching, model, 6, 12)
check(model_result == "equipped" and switching.rounds == 6 and
      switching.clips == 2,
      "Streetline 3/6 switches to Model 101T 6/12, HUD 06, clips 2")
local streetline_result = equip(switching, streetline, 12, 6)
check(streetline_result == "equipped" and switching.rounds == 3 and
      switching.clips == 2,
      "Model 101T 6/12 switches back to Streetline 3/6, HUD 03, clips 2")

io.write(checks - failures, "/", checks, " passed\n")
if failures > 0 then os.exit(1) end
