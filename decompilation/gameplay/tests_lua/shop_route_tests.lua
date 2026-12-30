-- ROM-backed shop input through the shared menu route layer.
-- 0x56AC0 sends B through the A branch at 0x56D6C -> 0x56CF4;
-- 0x56DC4 acts only on the action panel. Down/Up switch the panels through
-- 0x58CDE. C calls 0xD4C8 and restarts 0x56AC0; result 1 re-enters its direct
-- selector at 0x56C2C. Start, not B, returns from the field service loop.

local E = require("enums")
local Accessories = require("data.accessories")
local Shop = require("shop")
local ShopInput = require("menu.screens.shop")
require("menu.field_init")

game = {}

local shop_ids = {}
for shop_id in pairs(Shop.catalog) do
    shop_ids[#shop_ids + 1] = shop_id
end
table.sort(shop_ids)

local checks = 0
local failures = 0
local function check(condition, label)
    checks = checks + 1
    if not condition then
        failures = failures + 1
        io.write("FAIL ", label, "\n")
    end
end

check(#shop_ids == 9,
      "the source shop catalog contains nine menus, including the three " ..
      "site labels for the shared hospital ROM service (0xCA16 -> 0x56AC0)")

local ares_accessories = Shop.catalog.ares_weapon_emporium.groups[4]
local expected_accessories = {
    {E.Accessory.SMARTGUN, "smartgun_system", 800},
    {E.Accessory.SILENCER, "silencer", 500},
    {E.Accessory.SOUND_SUPPRESSOR, "sound_suppressor", 1500},
    {E.Accessory.LASER_SIGHT, "laser_sight", 500},
    {E.Accessory.GAS_VENT_2, "gas_vent_2", 900},
    {E.Accessory.GAS_VENT_3, "gas_vent_3", 1400},
}
check(#ares_accessories.equipment_upgrade_offers == #expected_accessories,
      "Ares lists all six ROM weapon accessories")
for index, expected in ipairs(expected_accessories) do
    local offer = ares_accessories.equipment_upgrade_offers[index]
    check(offer.category == expected[1] and
          offer.base_cost == expected[3] and
          offer.selected_name_key ==
              "shop.weapon_accessory." .. expected[2] and
          offer.base_cost == Accessories.by_id[expected[1]]:base_price(1),
          "Ares accessory stock and price " .. expected[2])
end
Shop.open_menu("ares_weapon_emporium")
for _ = 1, 3 do
    Shop.advance_menu(E.Pad.RIGHT, E.MenuBPolicy.ROM)
end
Shop.advance_menu(E.Pad.A, E.MenuBPolicy.ROM)
Shop.advance_menu(E.Pad.DOWN, E.MenuBPolicy.ROM)
local accessory_selected = Shop.advance_menu(E.Pad.A, E.MenuBPolicy.ROM)
check(accessory_selected.open and
      accessory_selected.event == "weapon_accessory_selected" and
      accessory_selected.selected_action == 4 and
      accessory_selected.action_cursor == 0,
      "Ares accessory selection opens its firearm selector")

local function accessory_transaction(accessory_id, firearm_id, funds)
    Shop.open_menu("ares_weapon_emporium")
    local menu = game.shop_menu
    menu.action_panel = 1
    menu.selected_action = 3
    menu.action_cursor = accessory_id
    local runner = {equipment = {{id = firearm_id,
        cell = {column = 0, row = 0}, accessories = 0}}}
    local party = {runner}
    local committed = 0
    local ctx = {game = {
        party = function() return party end,
        active_slot = function() return 1 end,
        nuyen = function() return funds end,
        set_nuyen = function(value) funds = value end,
        commit_party = function() committed = committed + 1 end,
    }}
    ShopInput.input(menu, E.Pad.A, ctx)
    menu.action_cursor = 0
    local result = ShopInput.input(menu, E.Pad.A, ctx)
    return result.event, runner.equipment[1].accessories, funds, committed
end

local installed, fitted, balance, commits = accessory_transaction(
    E.Accessory.SMARTGUN, "streetline", 1000)
check(installed == "weapon_accessory_selected" and fitted == 1 and
      balance == 200 and commits == 1,
      "Ares charges 800 nuyen and saves a Smartgun on the owned firearm")
local rejected, unchanged, poor_balance, no_commit = accessory_transaction(
    E.Accessory.SMARTGUN, "streetline", 799)
check(rejected == "offer_unavailable" and unchanged == 0 and
      poor_balance == 799 and no_commit == 0,
      "Ares rejects an accessory purchase without enough nuyen")
local incompatible, unchanged_bits, same_balance, no_install =
    accessory_transaction(E.Accessory.SILENCER, "roomsweeper", 2000)
check(incompatible == "offer_unavailable" and unchanged_bits == 0 and
      same_balance == 2000 and no_install == 0,
      "Ares rejects accessories that do not fit the selected firearm")

Shop.open_menu("ares_weapon_emporium")
for _ = 1, 3 do Shop.advance_menu(E.Pad.RIGHT, E.MenuBPolicy.ROM) end
Shop.advance_menu(E.Pad.DOWN, E.MenuBPolicy.ROM)
for _ = 1, 8 do Shop.advance_menu(E.Pad.RIGHT, E.MenuBPolicy.ROM) end
check(game.shop_menu.action_cursor == #expected_accessories - 1,
      "Ares accessory cursor stops on the sixth ROM offer")
local empty_accessory_slot = Shop.advance_menu(E.Pad.RIGHT, E.MenuBPolicy.ROM)
check(empty_accessory_slot.event == "no_change" and
      empty_accessory_slot.action_cursor == #expected_accessories - 1,
      "Ares cannot move its accessory cursor into empty slots")

for selected_tab = 0, 5 do
    Shop.open_menu("ares_weapon_emporium")
    for _ = 1, selected_tab do
        Shop.advance_menu(E.Pad.RIGHT, E.MenuBPolicy.ROM)
    end
    local result = Shop.advance_menu(E.Pad.A, E.MenuBPolicy.ROM)
    check(result.open and result.event == "tab_selected" and
          result.action_panel == 0 and
          result.action_cursor == selected_tab and
          result.selected_action == selected_tab,
          "A latches Ares source tab " .. selected_tab ..
          " and stays on the tab row (ROM 0x56D64 -> 0x587DA)")
    local entered = Shop.advance_menu(E.Pad.DOWN, E.MenuBPolicy.ROM)
    check(entered.open and entered.event == "panel_changed" and
          entered.action_panel == 1 and entered.action_cursor == 0 and
          entered.selected_action == selected_tab,
          "Down enters the latched Ares tab " .. selected_tab .. " list")
    Shop.advance_menu(E.Pad.RIGHT, E.MenuBPolicy.ROM)
    local returned = Shop.advance_menu(E.Pad.UP, E.MenuBPolicy.ROM)
    check(returned.open and returned.event == "panel_changed" and
          returned.action_panel == 0 and
          returned.action_cursor == selected_tab and
          returned.selected_action == selected_tab,
          "Up returns to the Ares tab " .. selected_tab ..
          " the player came from")
    local reentered = Shop.advance_menu(E.Pad.DOWN, E.MenuBPolicy.ROM)
    check(reentered.action_panel == 1 and reentered.action_cursor == 0 and
          reentered.selected_action == selected_tab,
          "Down reenters the first item of Ares tab " .. selected_tab)
end

Shop.open_menu("ares_weapon_emporium")
local start_result = Shop.advance_menu(E.Pad.START, E.MenuBPolicy.ROM)
check(not start_result.open and start_result.event == "returned_to_field",
      "ROM Start exits the shop while C remains the runner-change button")

local function open(shop_id)
    local state = Shop.open_menu(shop_id)
    check(state.open and state.shop_id == shop_id,
          shop_id .. " opens its Lua menu state")
    return state
end

local function rom_root_action(shop_id)
    local direct_selector = Shop.catalog[shop_id].menu_result == 1
    local result = Shop.advance_menu(E.Pad.A, E.MenuBPolicy.ROM)
    check(result.open and
          result.event == (direct_selector
              and "equipment_upgrade_selected" or "tab_selected") and
          (direct_selector or (result.action_panel == 0 and
                               result.action_cursor == 0)),
          shop_id .. " ROM A selects the highlighted tab")
    Shop.open_menu(shop_id)
    result = Shop.advance_menu(E.Pad.B, E.MenuBPolicy.ROM)
    check(result.open and
          result.event == (direct_selector
              and "equipment_upgrade_selected" or "tab_selected"),
          shop_id .. " ROM B follows the A tab-confirm branch")
end

local function action_panel_event(shop_id)
    local group = Shop.catalog[shop_id].groups[1]
    if #group.progression_offers > 0 then
        return "progression_selected"
    end
    if #group.offers > 0 then
        return "purchase_selected"
    end
    if #group.equipment_upgrade_offers > 0 then
        return "equipment_upgrade_selected"
    end
    if #group.cyberdeck_rating_upgrade_offers > 0 then
        return "cyberdeck_rating_upgrade_selected"
    end
    return "source_action_boundary"
end

for _, shop_id in ipairs(shop_ids) do
    local direct_selector = Shop.catalog[shop_id].menu_result == 1

    open(shop_id)
    rom_root_action(shop_id)

    Shop.open_menu(shop_id)
    local down = Shop.advance_menu(E.Pad.DOWN, E.MenuBPolicy.ROM)
    if direct_selector then
        check(down.open and down.event == "no_change" and
              down.action_panel == 1,
              shop_id .. " ROM Down keeps its direct selector")
    else
        check(down.open and down.event == "panel_changed" and
              down.action_panel == 1,
              shop_id .. " ROM Down opens its action panel")
        local up = Shop.advance_menu(E.Pad.UP, E.MenuBPolicy.ROM)
        check(up.open and up.event == "panel_changed" and
              up.action_panel == 0,
              shop_id .. " ROM Up returns to the category panel")
        Shop.advance_menu(E.Pad.DOWN, E.MenuBPolicy.ROM)
    end

    local rom_action = Shop.advance_menu(E.Pad.B, E.MenuBPolicy.ROM)
    check(rom_action.open and rom_action.event == action_panel_event(shop_id),
          shop_id .. " ROM B reaches its selected action in one update")

    Shop.open_menu(shop_id)
    local cancelled = Shop.advance_menu(
        E.Pad.B, E.MenuBPolicy.ALWAYS_CANCEL)
    check(not cancelled.open and cancelled.event == "returned_to_field" and
          game.shop_menu == nil,
          shop_id .. " ALWAYS_CANCEL closes a root before its handler")

    Shop.open_menu(shop_id)
    if not direct_selector then
        Shop.advance_menu(E.Pad.DOWN, E.MenuBPolicy.ROM)
    end
    cancelled = Shop.advance_menu(E.Pad.B, E.MenuBPolicy.ALWAYS_CANCEL)
    check(not cancelled.open and cancelled.event == "returned_to_field" and
          game.shop_menu == nil,
          shop_id .. " ALWAYS_CANCEL closes its action panel before its handler")

    Shop.open_menu(shop_id)
    cancelled = Shop.advance_menu(
        E.Pad.B, E.MenuBPolicy.ALWAYS_CANCEL, true)
    check(not cancelled.open and cancelled.event == "returned_to_field" and
          game.shop_menu == nil,
          shop_id .. " ALWAYS_CANCEL preempts its transaction prompt")

    Shop.open_menu(shop_id)
    local transaction_rom = Shop.advance_menu(
        E.Pad.B, E.MenuBPolicy.ROM, true)
    check(transaction_rom.open and transaction_rom.event == "no_change",
          shop_id .. " ROM policy leaves transaction B to its host service")

    Shop.open_menu(shop_id)
    local c = Shop.advance_menu(E.Pad.C, E.MenuBPolicy.ROM)
    check(c.open and c.event == "active_runner_change_requested" and
          c.action_cursor == 0 and c.selected_action == 0 and
          c.action_panel == (direct_selector and 1 or 0),
          shop_id .. " C changes runner and restores its source panel")
end

local microtronics = Shop.catalog.microtronics
local upgrade_groups = microtronics.groups
local expected_upgrade_stats = {"memory_megapulses", "storage_megapulses",
    "load_io_speed", "response", "mpcp_repair", "body", "evasion", "masking", "sensors"}
local stat_offers = upgrade_groups[5].cyberdeck_stat_upgrade_offers
local rating_offers = upgrade_groups[6].cyberdeck_rating_upgrade_offers
check(#stat_offers == 4 and #rating_offers == 5,
      "MicroTronics exposes nine ROM upgrade entries")
for index, stat in ipairs(expected_upgrade_stats) do
    local offer = index <= 4 and stat_offers[index] or rating_offers[index - 4]
    check(offer.stat == stat,
          "MicroTronics icon stock order " .. index)
end

io.write("shop_route_tests: ", checks - failures, "/", checks, " passed; shops=",
         #shop_ids, "\n")
if failures > 0 then os.exit(1) end
