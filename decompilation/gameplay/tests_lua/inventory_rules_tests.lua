package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local Inventory = require("menu.rules.inventory")
local SourceInventory = require("menu.rules.inventory_source")
local ItemCatalog = require("items")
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
local source_view = {}
for index = 1, 24 do source_view[index] = 0 end
local first_source_buy = SourceInventory.purchase_item(
    13, 6, 500, 400, 1, table.unpack(source_view))
source_view[1] = 13
local second_source_buy = SourceInventory.purchase_item(
    13, 6, 500, 400, 1, table.unpack(source_view))
source_view[2] = 13
for slot = 3, 8 do source_view[slot] = 13 end
local full_source_buy = SourceInventory.purchase_item(
    13, 6, 500, 400, 1, table.unpack(source_view))
check(first_source_buy[1] == 1 and first_source_buy[2] == 100 and
      first_source_buy[3] == 13 and first_source_buy[11] == 6 and
      second_source_buy[4] == 13 and
      full_source_buy[1] == 3,
      "shared source purchase fills free slots and refuses a full runner")
for _, expected in ipairs({
    { "frag_grenades", "frag", 400, 6 },
    { "hk227_s", "hk227_s", 1000, 24 },
    { "maglock_passkey_level_3", "maglock_passkey", 10000, 3 },
    { "maglock_passkey_level_5", "maglock_passkey", 20000, 5 },
    { "smart_goggles", "smart_goggles", 3000, 0 },
    { "power_focus", "power_focus", 50000, 2 },
    { "max_hk227_s", "hk227_s", 1500, 28 },
    { "ak97", "ak_97", 2000, 37 },
    { "max_maglock_passkey_level_4", "maglock_passkey", 30000, 4 },
    { "max_maglock_passkey_level_5", "maglock_passkey", 42000, 5 },
}) do
    local item = ItemCatalog.by_id[expected[2]]
    local offer = SourceInventory.vid_phone_supply_offer(
        "vid_phone.purchase_" .. expected[1], 0)
    check(offer[1] == 1 and offer[2] == item.source_inventory_code and
          offer[3] == expected[4] and offer[4] == expected[3],
          "Vid-Phone supply uses the shared offer data")
end
check(SourceInventory.vid_phone_supply_offer(
          "vid_phone.purchase_power_focus", 2)[1] == 2,
      "Power Focus offer respects its archetype requirement")
local firearm_code = ItemCatalog.by_id.warhawk.source_inventory_code
local discard_view = { firearm_code }
discard_view[2] = ItemCatalog.by_id.medkit.source_inventory_code
for slot = 3, 8 do
    discard_view[slot] = 0
end
for slot = 9, 16 do
    discard_view[slot] = 0
end
discard_view[9] = 4
discard_view[17] = 1
for slot = 18, 48 do
    discard_view[slot] = 0
end
local discard_result = SourceInventory.transfer_source_item(
    0, firearm_code, -1, 0, firearm_code, 9, 0, 0, 1,
    table.unpack(discard_view))
check(#discard_result == 8 and discard_result[1] == 1 and
      discard_result[2] == -1 and discard_result[3] == 0 and
      discard_result[4] == 0 and discard_result[5] == 0 and
      discard_result[6] == 0 and discard_result[7] == 0 and
      discard_result[8] == 0,
      "shared discard removes the selected item and clears its equipment state")
local sale_result = SourceInventory.transfer_source_item(
    0, firearm_code, -1, 0, firearm_code, 9, 0, 0, 0,
    table.unpack(discard_view))
check(sale_result[1] == 1 and sale_result[2] == -1 and
      sale_result[3] == 0 and sale_result[4] == 0,
      "shared sale removal clears only the equipped firearm")
local transfer_result = SourceInventory.transfer_source_item(
    0, firearm_code, 0, 0, firearm_code, 9, 0, 0, 0,
    table.unpack(discard_view))
check(transfer_result[1] == 1 and transfer_result[2] == -1 and
      transfer_result[4] == 9 and transfer_result[6] == firearm_code and
      transfer_result[8] == 1,
      "shared transfer preserves rounds and moves the item and purchase marker")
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
check(Inventory.free_cell({ dimensions = { rows = 1, columns = 3 },
      items = { item("fixture", 0, 0), item("fixture", 1, 0) } }).column == 2, "declared width sets the free cell")
check(Inventory.percent(15, 30) == 50 and
      Inventory.percent(1, 6) == 17 and Inventory.scale(50, 30) == 15 and
      Inventory.scale(100, 64) == 64 and Inventory.percent(12, 0) == 0 and
      Inventory.percent(1, 7) == 15 and Inventory.scale(15, 50) == 8,
      "ammo ratios keep their exact integer results")
local source_use = item("fixture", 0, 0)
local source_use_other = item("fixture", 1, 0)
source_use.uses_remaining = 2
source_use_other.uses_remaining = 3
local source_use_items = { source_use, source_use_other }
check(Inventory.consume_uses(source_use_items, source_use.id, 1,
          source_use) == "consumed" and source_use.uses_remaining == 1 and
      source_use_other.uses_remaining == 3,
      "shared use rule consumes only the selected duplicate")
check(Inventory.consume_uses(source_use_items, source_use.id, 1,
          source_use) == "consumed" and source_use.uses_remaining == 0 and
      #source_use_items == 1 and
      source_use_items[1] == source_use_other,
      "shared use rule removes the selected item when its charges reach zero")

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
check(not Inventory.has_flag(fixed_item, "tradeable") and
      not Inventory.remove_item({ equipment = { fixed_item } },
          fixed_item, true, true) and
      Inventory.remove_item({ equipment = { fixed_elsewhere } },
          fixed_elsewhere, true, true) and
      not Inventory.transfer({ equipment = { fixed_item } }, fixed_item,
          { equipment = {} }, cell(0, 0)),
      "flags control trade and fixed-cell removal")
local protected_but_sellable = item("fixture", 0, 0, {
    flags = { tradeable = false, sellable = true, discardable = true },
    use_profile = "automatic_use",
})
check(not Inventory.has_flag(protected_but_sellable, "tradeable") and
      Inventory.has_flag(protected_but_sellable, "sellable") and
      not Inventory.transfer({ equipment = { protected_but_sellable } },
          protected_but_sellable, { equipment = {} }, cell(0, 0)),
      "sale permission is independent from party-transfer permission")
local first_aid_item = item("fixture", 0, 0, {
    flags = { tradeable = true, discardable = true },
    use_profile = "first_aid",
})
local protected_item = item("fixture", 0, 0, {
    flags = { tradeable = true, discardable = false },
    use_profile = "automatic_use",
})
check(Inventory.has_flag(first_aid_item, "tradeable") and
      Inventory.classify(first_aid_item, true) == E.ItemBranch.FIRST_AID and
      Inventory.classify(first_aid_item, false) == E.ItemBranch.WEAPON_OR_GEAR and
      Inventory.classify(protected_item, true) == E.ItemBranch.AUTOMATIC_USE and
      not Inventory.remove_item({ equipment = { protected_item } },
          protected_item, true, true),
      "action and removal rules read profiles and flags")
local first_aid_effects = {
    medkit = 1, stim_patch = 2, trauma_patch = 3,
}
for _, definition in ipairs(ItemCatalog.catalog) do
    if definition.use_profile == "first_aid" then
        local inspected = SourceInventory.inspect_source_item(
            definition.source_inventory_code, 1)
        check(inspected[1] == 1 and
              inspected[4] == first_aid_effects[definition.use_effect_profile],
              "first-aid effect comes from the item use profile")
    end
end
local sale_item = item("fixture", 0, 0, {
    flags = { tradeable = true, discardable = false },
    use_profile = "equip",
    weapon = { magazine_capacity = 12 },
})
local sale_runner = {
    equipment = { sale_item },
    equipped_weapon_id = sale_item.id,
    equipped_weapon_cell = sale_item.cell,
    rounds = 9,
}
check(Inventory.remove_item(sale_runner, sale_item, false, false) and
      sale_runner.equipment[1] == nil and
      sale_runner.equipped_weapon_id == nil and sale_runner.rounds == 0,
      "sale removes tradeable items without requiring discard permission")

local purchased_weapon = item("fixture", 0, 0, {
    flags = { tradeable = true, discardable = true },
    use_profile = "equip",
    weapon = { magazine_capacity = 12 },
})
local weapon_stock = Inventory.offer_container({ purchased_weapon })
local buyer = { dimensions = Layouts.player, equipment = {} }
local purchase = Inventory.purchase_item(
    weapon_stock, purchased_weapon, buyer, 500, 100)
check(purchase.status == "purchased" and purchase.funds == 400 and
      buyer.equipment[1].newly_purchased_firearm and
      weapon_stock.items[1] == purchased_weapon,
      "shop purchase marks only the copied firearm for first equip")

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
check(Inventory.toggle_equipment(weapon_runner, next_weapon,
          next_capacity, next_capacity) == "unequipped" and
      weapon_runner.rounds == 50 and
      Inventory.toggle_equipment(weapon_runner, next_weapon,
          0, next_capacity) == "equipped" and weapon_runner.rounds == 6,
      "unequip and re-equip preserve the loaded percentage")

local eleven_round = item("american_l36", 0, 0)
local eleven_capacity = Items.by_id[eleven_round.id].weapon.magazine_capacity
local eleven_runner = {
    dimensions = Layouts.player,
    items = { eleven_round },
    equipped_weapon_id = eleven_round.id,
    equipped_weapon_cell = eleven_round.cell,
    rounds = 4,
}
check(Inventory.toggle_equipment(eleven_runner, eleven_round,
          eleven_capacity, eleven_capacity) ==
          "unequipped" and eleven_runner.rounds == 37 and
      Inventory.toggle_equipment(eleven_runner, eleven_round,
          0, eleven_capacity) ==
          "equipped" and eleven_runner.rounds == 4,
      "eleven-round magazines keep the ROM's rounded fill percentage")

local seven_round = item("streetline", 0, 0)
local fifty_round = item("security_500", 1, 0)
local seven_capacity = Items.by_id[seven_round.id].weapon.magazine_capacity
local fifty_capacity = Items.by_id[fifty_round.id].weapon.magazine_capacity
local direct_switch = {
    dimensions = Layouts.player,
    items = { seven_round, fifty_round },
    equipped_weapon_id = seven_round.id,
    equipped_weapon_cell = seven_round.cell,
    rounds = 1,
}
check(Inventory.toggle_equipment(direct_switch, fifty_round,
          seven_capacity, fifty_capacity) ==
          "equipped" and direct_switch.rounds == 4,
      "direct firearm switching converts the carried fill percentage")

local gear = item("electronic_kit", 1, 0)
local gear_switch_target = item("security_500", 2, 0)
local gear_switch = {
    dimensions = Layouts.player,
    items = { seven_round, gear, gear_switch_target },
    equipped_weapon_id = seven_round.id,
    equipped_weapon_cell = seven_round.cell,
    rounds = 1,
}
check(Inventory.toggle_equipment(gear_switch, gear,
          seven_capacity, 0) == "equipped" and gear_switch.rounds == 17 and
      Inventory.toggle_equipment(gear_switch, gear_switch_target,
          0, fifty_capacity) ==
          "equipped" and gear_switch.rounds == 4,
      "switching through gear preserves the carried fill percentage")

local armor_one = item("fixture", 0, 0, {
    flags = { tradeable = true, discardable = true }, use_profile = "armor",
})
local armor_two = item("fixture", 1, 0, {
    flags = { tradeable = true, discardable = true }, use_profile = "armor",
})
local armor_runner = { dimensions = Layouts.player,
    items = { armor_one, armor_two } }
check(Inventory.toggle_equipment(armor_runner, armor_one, 0, 0) ==
          "armor_equipped" and armor_one.armor_marker_id == armor_one.id and
      Inventory.toggle_equipment(armor_runner, armor_two, 0, 0) ==
          "armor_unequipped" and armor_runner.equipped_armor_id == nil and
          armor_two.armor_marker_id == nil and
      Inventory.toggle_equipment(armor_runner, armor_two, 0, 0) ==
          "armor_equipped" and armor_runner.equipped_armor_id == armor_two.id,
      "armor replacement clears then equips the selected cell")

for _, definition in ipairs(ItemCatalog.catalog) do
    if definition.armor ~= nil then
        local slot = definition.armor.equipment_index - 1
        local equipped = SourceInventory.toggle_source_equipment(
            slot, definition.source_inventory_code, -1, 0, 0, 0, 0, 0)
        check(equipped[1] == 3 and
              equipped[5] == definition.armor.equipment_index and
              equipped[6] == definition.armor.equipment_index,
              "armor equipment publishes the item's declared index")
        local removed = SourceInventory.toggle_source_equipment(
            slot, definition.source_inventory_code, -1, 0, 0,
            definition.armor.equipment_index,
            definition.armor.equipment_index, 0)
        check(removed[1] == 4 and removed[5] == 0 and removed[6] == 0,
              "armor removal clears the selected item's published marker")
    end
end

local FirstAid = require("menu.rules.first_aid")
local function duplicate_aid_use(id, expected)
    local selected, other = item(id, 0, 0), item(id, 1, 0)
    selected.uses_remaining, other.uses_remaining = 2, 3
    local user = { equipment = { selected, other },
        skills = { [E.RunnerSkill.BIOTECH] = 1 } }
    local patient = { runner_facts = { lifecycle = {
        active = true, downed = false, dead = false,
    } }, attributes = { body = 3 }, physical = 5, stun = 5 }
    check(FirstAid.use(user, selected, patient, function() return 1 end) ==
          expected and selected.uses_remaining == 1 and
          other.uses_remaining == 3,
          "first aid consumes the selected duplicate: " .. id)
end
duplicate_aid_use("medkit", E.MenuMessage.FIRST_AID_USED)
duplicate_aid_use("stim_patch", E.MenuMessage.SLAP_PATCH_USED)
duplicate_aid_use("trauma_patch", E.MenuMessage.SLAP_PATCH_USED)

local Items = require("items")
game = { actors = {}, modules = { items = Items, combat = require("combat"), magic = {} } }
local dispatch = require("actor.actions").classify_item_dispatch
for _, expected in ipairs({ { "warhawk", "item_spawn_requested" },
                            { "frag", "item_effect" },
                            { "medkit", "item_gated" } }) do
    local item = Items.by_id[expected[1]]
    local kind = item.kind
    item.kind = "unclassified"
    local result = dispatch(
        { action_delay = -1,
          actor_facts = { behavior = { in_target_band = false } } },
        { source_projection_active = true, can_start_item_action = true,
          action_line_clear = function() return true end,
          action_item_id = expected[1], field_sequence_active = true,
          ammunition_remaining = 1 },
        { world_x = 0, world_y = 0, facing_degrees = 0 })
    item.kind = kind
    check(result == expected[2],
          "item dispatch uses profile: " .. expected[1])
end
local debug_runner = {
    equipment = {},
    attributes = setmetatable({}, { __index = function() return 0 end }),
    skills = {},
    rounds = 0,
    runner_facts = { lifecycle = {} },
}
game.party = function() return { [0] = debug_runner } end
game.active_slot = function() return 0 end
game.commit_party = function() end
local definition = require("data.items").by_id.warhawk
definition.kind = nil
require("debug_console").max_runner({ weapon = "warhawk", armor = "light_combat_armor" })
definition.kind = E.ItemKind.FIREARM
assert(debug_runner.equipped_weapon_id == "warhawk" and
       debug_runner.equipped_armor_id == "light_combat_armor", "profile loadout")

print("inventory rules tests: " .. checks .. "/" .. checks .. " passed")
