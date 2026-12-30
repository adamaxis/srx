-- ROM 0x36FC displays loaded rounds; reserve clips are a separate field.
package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local Items = require("items").by_id
local ItemAction = require("menu.screens.item_action").ItemAction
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
local function equip(runner, weapon)
    local commits = 0
    local context = {
        game = {
            party = function() return { [0] = runner } end,
            active_slot = function() return 0 end,
            magazine_capacity = function(id)
                local item_data = id and Items[id]
                return item_data and item_data.weapon.magazine_capacity or 0
            end,
            commit_party = function() commits = commits + 1 end,
        },
        sound = function() end,
        redraw = function() end,
    }
    local state = ItemAction.new({ column = weapon.cell.column, row = 0 })
    ItemAction.enter(state, context)
    local result = ItemAction.input(state, E.Pad.A, context)
    return result, commits
end

-- The owner expects a replacement firearm to arrive loaded after the sale.
local with_clips = item("model_101t", 0)
local replacement = { equipment = { with_clips }, rounds = 0, clips = 3 }
local with_clips_result, with_clips_commits = equip(replacement, with_clips)
check(with_clips_result.transition == E.MenuTransition.POP and
      with_clips_commits == 1 and
      replacement.equipped_weapon_id == "model_101t" and
      replacement.rounds == Items.model_101t.weapon.magazine_capacity and replacement.clips == 3,
      "sold loaded gun then buy/equip with clips loads the new gun without using reserve")

local without_clips = item("model_101t", 0)
local empty = { equipment = { without_clips }, rounds = 0, clips = 0 }
local empty_result, empty_commits = equip(empty, without_clips)
check(empty_result.transition == E.MenuTransition.POP and empty_commits == 1 and
      empty.equipped_weapon_id == "model_101t" and
      empty.rounds == Items.model_101t.weapon.magazine_capacity and empty.clips == 0,
      "sold loaded gun then buy/equip without clips loads the new gun")

local streetline, model = item("streetline", 0), item("model_101t", 1)
local switching = { equipment = { streetline, model },
    equipped_weapon_id = "streetline", equipped_weapon_cell = streetline.cell,
    rounds = 3, clips = 2 }
local model_result, model_commits = equip(switching, model)
check(model_result.transition == E.MenuTransition.POP and model_commits == 1 and
      switching.rounds == 6 and
      switching.clips == 2,
      "Streetline 3/6 switches to Model 101T 6/12, HUD 06, clips 2")
local streetline_result, streetline_commits = equip(switching, streetline)
check(streetline_result.transition == E.MenuTransition.POP and
      streetline_commits == 1 and switching.rounds == 3 and
      switching.clips == 2,
      "Model 101T 6/12 switches back to Streetline 3/6, HUD 03, clips 2")

io.write(checks - failures, "/", checks, " passed\n")
if failures > 0 then os.exit(1) end
