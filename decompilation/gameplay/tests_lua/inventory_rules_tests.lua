package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local Inventory = require("menu.rules.inventory")
local Layouts = require("data.inventory").layouts
local function cell(column, row)
    return { column = column, row = row }
end
local function item(id, column, row, definition)
    return { id = id, cell = cell(column, row), definition = definition }
end
local checks = 0
local function check(condition, message)
    checks = checks + 1
    assert(condition, message)
end

local member = { equipment = {} }
local offers = {}
for column = 0, 5 do
    offers[#offers + 1] = item("offer", column, 0)
end
local stock = Inventory.offer_container(offers)
for row = 0, Layouts.player.rows - 1 do
    for column = 0, Layouts.player.columns - 1 do
        local position = cell(column, row)
        check(Inventory.set_cell(member, position,
                  item("fixture", column, row)) and
              Inventory.same_cell(
                  Inventory.selected(member, column, row).cell, position),
              "player item remains in its visual cell")
    end
end
check(Inventory.capacity(Inventory.container(member)) == 8 and
      Inventory.container(member).options.empty_selectable and
      Inventory.capacity(stock) == 8 and stock.stock == "unlimited" and
      not stock.options.empty_selectable,
      "player and offer containers retain their declared layout rules")
check(Inventory.free_cell(member) == nil and
      Inventory.same_cell(Inventory.move_cursor(stock, cell(4, 0), "right"),
          cell(5, 0)) and
      Inventory.same_cell(Inventory.move_cursor(stock, cell(5, 0), "right"),
          cell(5, 0)),
      "full player inventory and offer cursor obey container dimensions")
local cleared = cell(1, 2)
check(Inventory.set_cell(member, cleared, nil) and
      Inventory.same_cell(Inventory.free_cell(member), cleared),
      "first free player cell follows row-major visual order")
check(Inventory.percent(15, 30) == 50 and
      Inventory.percent(1, 6) == 17 and Inventory.scale(50, 30) == 15 and
      Inventory.scale(100, 64) == 64 and Inventory.percent(12, 0) == 0,
      "ammo ratios keep their exact integer results")
check(table.concat(Inventory.consume_source_item(
          13, 0, 0, 13, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0), ",") ==
          "3,13,1" and
      table.concat(Inventory.consume_source_item(
          13, 0, 0, 13, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0), ",") ==
          "3,0,0",
      "source charge consumption keeps exact slot and remaining quantity")

local fixed_definition = {
    flags = {
        tradeable = false,
        discardable = true,
        fixed_cell = cell(1, 3),
    },
    use_profile = "automatic_use",
}
local fixed_item = item("fixture", 1, 3, fixed_definition)
local fixed_elsewhere = item("fixture", 0, 3, fixed_definition)
check(not Inventory.can_trade(fixed_item) and
      not Inventory.remove_item({ equipment = { fixed_item } },
          fixed_item, true, true) and
      Inventory.remove_item({ equipment = { fixed_elsewhere } },
          fixed_elsewhere, true, true) and
      not Inventory.transfer({ equipment = { fixed_item } }, fixed_item,
          { equipment = {} }, cell(0, 0)),
      "flags control trade and fixed-cell removal")
local first_aid_item = item("fixture", 0, 0, {
    flags = { tradeable = true, discardable = true },
    use_profile = "first_aid",
})
local protected_item = item("fixture", 0, 0, {
    flags = { tradeable = true, discardable = false },
    use_profile = "automatic_use",
})
check(Inventory.can_trade(first_aid_item) and
      Inventory.classify(first_aid_item, true) == E.ItemBranch.FIRST_AID and
      Inventory.classify(first_aid_item, false) == E.ItemBranch.WEAPON_OR_GEAR and
      Inventory.classify(protected_item, true) == E.ItemBranch.AUTOMATIC_USE and
      not Inventory.remove_item({ equipment = { protected_item } },
          protected_item, true, true),
      "action and removal rules read profiles and flags")

local Items = require("items")
local old_weapon = item("streetline", 0, 0)
local next_weapon = item("model_101t", 1, 0)
local weapon_runner = {
    dimensions = Layouts.player,
    items = { old_weapon, next_weapon },
    equipped_weapon_id = old_weapon.id,
    equipped_weapon_cell = cell(0, 0),
    rounds = 3,
}
local old_capacity = Items.by_id[old_weapon.id].weapon.magazine_capacity
local next_capacity = Items.by_id[next_weapon.id].weapon.magazine_capacity
check(Inventory.toggle_equipment(weapon_runner, next_weapon,
          old_capacity, next_capacity) == "equipped" and
      weapon_runner.equipped_weapon_id == next_weapon.id and
      weapon_runner.rounds == 6,
      "weapon profile supplies capacity to the shared equipment rule")
print("inventory rules tests: " .. checks .. "/" .. checks .. " passed")
