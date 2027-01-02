-- ROM 0x36FC displays loaded rounds; reserve clips are separate.
package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local ItemCatalog = require("items")
local Items = ItemCatalog.by_id
local Inventory = require("menu.rules.inventory")
local SourceInventory = require("menu.rules.inventory_source")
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

local function purchase_firearm(runner)
    local stock = Inventory.offer_container({ {
        id = "model_101t", accessories = 0,
    } })
    local purchase = Inventory.purchase_item(
        stock, stock.items[1], runner, 1000, 500)
    return purchase, Inventory.at_cell(runner, Inventory.cell(0, 0))
end

for _, clips in ipairs({ 3, 0 }) do
    local runner = { equipment = {}, rounds = 0, clips = clips }
    local purchase, bought = purchase_firearm(runner)
    check(purchase.status == "purchased" and purchase.funds == 500 and
          bought.newly_purchased_firearm == true,
          "shared stock purchase marks a firearm as newly purchased")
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

local bought_from = { equipment = {} }
local purchase = purchase_firearm(bought_from)
local bought = Inventory.at_cell(bought_from, Inventory.cell(0, 0))
local destination = { equipment = { streetline },
    equipped_weapon_id = "streetline", equipped_weapon_cell = streetline.cell,
    rounds = 3, clips = 2 }
local moved_ok = purchase.status == "purchased" and
    Inventory.transfer(bought_from, bought,
                                    destination, Inventory.cell(1, 0))
local moved = Inventory.at_cell(destination, Inventory.cell(1, 0)) or bought
local moved_result, moved_commits = equip(destination, moved)
check(moved_ok and moved_result.transition == E.MenuTransition.POP and
      moved_commits == 1 and
      destination.rounds == Items.model_101t.weapon.magazine_capacity and
      moved.newly_purchased_firearm == nil,
      "transferred purchase loads full when another gun is equipped")

local firearm
local throwable
for _, definition in ipairs(ItemCatalog.catalog) do
    if firearm == nil and definition.weapon ~= nil then firearm = definition end
    if throwable == nil and definition.use_profile == "equip" and
       definition.throwable_animation_resource ~= nil then
        throwable = definition
    end
end
assert(firearm ~= nil and throwable ~= nil,
       "item data has weapon and charge-use profiles")
local firearm_meter = SourceInventory.toggle_source_equipment(
    3, firearm.source_inventory_code, 3, firearm.source_inventory_code,
    firearm.weapon.magazine_capacity + 1, 0, 0, 0, 0)
check(firearm_meter[1] == 1 and
      firearm_meter[4] == firearm.weapon.magazine_capacity and
      firearm_meter[3] == firearm.source_inventory_code,
      "shared item meter clamps loaded rounds from the firearm profile")
local remaining_throwable = SourceInventory.toggle_source_equipment(
    2, throwable.source_inventory_code, 2, throwable.source_inventory_code,
    0, 0, 2, 0, -1)
check(remaining_throwable[1] == 1 and remaining_throwable[2] == 2 and
      remaining_throwable[3] == throwable.source_inventory_code and
      remaining_throwable[6] == 1,
      "shared item meter keeps an equipped charge item with remaining uses")
local spent_throwable = SourceInventory.toggle_source_equipment(
    2, throwable.source_inventory_code, 2, throwable.source_inventory_code,
    0, 0, 1, 0, -1)
check(spent_throwable[1] == 2 and spent_throwable[4] == 0 and
      spent_throwable[3] == 0 and spent_throwable[6] == 0,
      "shared item meter removes an exhausted item and clears equipment")

io.write(checks - failures, "/", checks, " passed\n")
if failures > 0 then os.exit(1) end
