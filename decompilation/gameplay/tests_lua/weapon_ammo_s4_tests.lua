-- ROM 0x36FC displays loaded rounds; reserve clips are separate.
package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local Items = require("items").by_id
local Inventory = require("menu.rules.inventory")
local Shop = require("shop")
local ItemAction = require("menu.screens.item_action").ItemAction
local checks, failures, active, commits = 0, 0
local function check(value, label)
    checks = checks + 1
    if not value then
        failures = failures + 1
        io.write("FAIL ", label, "\n")
    end
end
local context = { game = {
    party = function() return { [0] = active } end,
    active_slot = function() return 0 end,
    magazine_capacity = function(id) return Items[id] and Items[id].weapon.magazine_capacity or 0 end,
    commit_party = function() commits = commits + 1 end,
}, sound = function() end, redraw = function() end }
local function equip(runner, weapon)
    active, commits = runner, 0
    local state = ItemAction.new({ column = weapon.cell.column, row = 0 })
    ItemAction.enter(state, context)
    return ItemAction.input(state, E.Pad.A, context), commits
end

for _, clips in ipairs({ 3, 0 }) do
    local bought = { id = "model_101t", accessories = 0,
        cell = { column = 0, row = 0 } }
    check(Shop.mark_purchased_item(bought),
          "purchase rule marks a firearm from item definitions")
    local runner = { equipment = { bought }, rounds = 0, clips = clips }
    local result, count = equip(runner, bought)
    check(result.transition == E.MenuTransition.POP and count == 1 and
          runner.equipped_weapon_id == "model_101t" and
          runner.rounds == Items.model_101t.weapon.magazine_capacity and
          runner.clips == clips and bought.accessories == 0,
          clips == 3 and "with reserve clips, first equip loads full without spending reserve" or
          "without reserve clips, first equip loads full")
    if clips == 0 then
        runner.rounds = 0
        equip(runner, bought)
        equip(runner, bought)
        check(runner.rounds == 0,
              "emptying, unequipping, and re-equipping grants no ammo")
    end
end

local streetline = { id = "streetline", cell = { column = 0, row = 0 } }
local model = { id = "model_101t", cell = { column = 1, row = 0 } }
local switching = { equipment = { streetline, model },
    equipped_weapon_id = "streetline", equipped_weapon_cell = streetline.cell,
    rounds = 3, clips = 2 }
local result, count = equip(switching, model)
local model_rounds = switching.rounds
check(result.transition == E.MenuTransition.POP and count == 1 and
      model_rounds == 6 and switching.clips == 2,
      "Streetline 3/6 switches to Model 101T 6/12, clips 2")
local back, back_count = equip(switching, streetline)
check(back.transition == E.MenuTransition.POP and back_count == 1 and
      switching.rounds == 3 and switching.clips == 2,
      "Model 101T 6/12 switches back to Streetline 3/6, clips 2")

local bought = { id = "model_101t", accessories = 0,
    cell = { column = 1, row = 0 } }
Shop.mark_purchased_item(bought)
local destination = { equipment = { streetline },
    equipped_weapon_id = "streetline", equipped_weapon_cell = streetline.cell,
    rounds = 3, clips = 2 }
local moved_ok = Inventory.transfer({ equipment = { bought } }, bought,
                                    destination, Inventory.cell(1, 0))
local moved = Inventory.at_cell(destination, Inventory.cell(1, 0)) or bought
local moved_result, moved_commits = equip(destination, moved)
check(moved_ok and moved_result.transition == E.MenuTransition.POP and
      moved_commits == 1 and
      destination.rounds == Items.model_101t.weapon.magazine_capacity and
      moved.newly_purchased_firearm == nil,
      "transferred purchase loads full when another gun is equipped")

io.write(checks - failures, "/", checks, " passed\n")
if failures > 0 then os.exit(1) end
