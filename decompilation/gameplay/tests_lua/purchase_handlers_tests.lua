local DialogueTestEnv = dofile("decompilation/gameplay/tests_lua/dialogue_test_env.lua")

local E = require("enums")
local DialogueActions = require("dialogue_actions")
local Inventory = require("menu.rules.inventory")

local action_ids = {
    heavy_combat_armor = "building.purchase_heavy_combat_armor",
    power_focus_phase4 = "building.purchase_power_focus_phase4",
}
local registry = DialogueActions.new_default_registry()

local function copy_slots(values)
    local copy = {}
    for slot = 0, 7 do copy[slot] = values and values[slot] or 0 end
    return copy
end

local function new_game(character_class, funds, inventory, phases)
    local state = { unrelated_story_flag = true }
    local instance = {
        state = state,
        funds = funds,
        inventory = copy_slots(inventory),
        phases = copy_slots(phases),
    }
    local runner = DialogueTestEnv.inventory_runner(
        character_class, instance.inventory, instance.phases)
    instance.party_state = { runner }
    instance.commit_count = 0
    instance.party = function() return instance.party_state end
    instance.active_slot = function() return 1 end
    instance.nuyen = function() return instance.funds end
    instance.set_nuyen = function(value) instance.funds = value end
    instance.commit_party = function(party)
        instance.commit_count = instance.commit_count + 1
        instance.inventory, instance.phases = DialogueTestEnv.inventory_slots(
            party[1])
    end

    game = instance
    return instance
end

local function run(action_id)
    local ok, result, reason = registry:execute(action_id, {}, {})
    assert(ok, reason or ("purchase action failed: " .. action_id))
    return result
end

local function assert_slots_unchanged(state, inventory, phases, funds)
    assert(state.funds == funds, "rejected purchase changed nuyen")
    assert(state.commit_count == 0, "rejected purchase committed the party")
    for slot = 0, 7 do
        assert(state.inventory[slot] == inventory[slot],
            "rejected purchase changed item slot " .. slot)
        assert(state.phases[slot] == phases[slot],
            "rejected purchase changed phase slot " .. slot)
    end
    assert(state.state.unrelated_story_flag,
        "purchase changed an unrelated story flag")
end

assert(registry.operations[action_ids.heavy_combat_armor] ~= nil,
    "ROM command 0xEB purchase handler is not registered")
assert(registry.operations[action_ids.power_focus_phase4] ~= nil,
    "ROM command 0xEC purchase handler is not registered")

-- 0x24A1E has no class restriction. The lowest empty slot is used, and the
-- source clears its +8 phase byte when it writes item 0x32.
local state = new_game(E.RunnerClass.SAMURAI, 30000,
    { [0] = E.ItemId.AMERICAN_L36, [1] = E.ItemId.ARMOR_CLOTHING },
    { [0] = 7, [1] = 6 })
assert(run(action_ids.heavy_combat_armor) ==
       E.BuildingPurchaseResult.PURCHASED)
assert(state.funds == 0 and state.inventory[2] ==
       E.ItemId.HEAVY_COMBAT_ARMOR and state.phases[2] == 0,
       "0xEB did not charge 30,000 and write item 0x32/phase 0")
assert(state.commit_count == 1,
    "0xEB purchase did not commit the Lua inventory model")

local full_bag = {}
for slot = 0, 7 do full_bag[slot] = E.ItemId.MEDKIT end
-- Command 0xEC admits Mage/Shaman (class bytes 0/1), and writes phase 4.
state = new_game(E.RunnerClass.MAGE, 80000,
    { [0] = E.ItemId.AMERICAN_L36, [1] = E.ItemId.ARMOR_CLOTHING,
      [2] = E.ItemId.MEDKIT, [3] = E.ItemId.STIM_PATCH,
      [4] = E.ItemId.TRAUMA_PATCH })
assert(run(action_ids.power_focus_phase4) ==
       E.BuildingPurchaseResult.PURCHASED)
assert(state.funds == 0 and state.inventory[5] == E.ItemId.POWER_FOCUS and
       state.phases[5] == 4,
       "0xEC did not charge 80,000 and write item 0x18/phase 4")
assert(state.commit_count == 1 and
       state.party_state[1].equipment[6].sorcery_bonus == 4,
       "0xEC did not commit its named Power Focus rating")

local rejected = {
    { action_ids.heavy_combat_armor, E.RunnerClass.DECKER, 29999, nil,
      E.BuildingPurchaseResult.INSUFFICIENT_FUNDS },
    { action_ids.heavy_combat_armor, E.RunnerClass.MAGE, 0, full_bag,
      E.BuildingPurchaseResult.INVENTORY_FULL },
    { action_ids.power_focus_phase4, E.RunnerClass.SHAMAN, 79999, nil,
      E.BuildingPurchaseResult.INSUFFICIENT_FUNDS },
    { action_ids.power_focus_phase4, E.RunnerClass.SAMURAI, 80000, nil,
      E.BuildingPurchaseResult.CLASS_RESTRICTED },
    { action_ids.power_focus_phase4, E.RunnerClass.DECKER, 0, full_bag,
      E.BuildingPurchaseResult.CLASS_RESTRICTED },
    { action_ids.power_focus_phase4, E.RunnerClass.MAGE, 0, full_bag,
      E.BuildingPurchaseResult.INVENTORY_FULL },
}
for _, case in ipairs(rejected) do
    state = new_game(case[2], case[3], case[4])
    local before_inventory, before_phases = copy_slots(state.inventory),
        copy_slots(state.phases)
    assert(run(case[1]) == case[5], "purchase rejected with the exact rule")
    assert_slots_unchanged(state, before_inventory, before_phases, case[3])
end

local offer = { id = "model_101t" }
local stock = Inventory.offer_container({ offer })
local buyer = { equipment = {} }
local first = Inventory.purchase_item(stock, stock.items[1], buyer, 100, 25)
local second = Inventory.purchase_item(stock, stock.items[1], buyer, 75, 25)
assert(first.status == E.BuildingPurchaseResult.PURCHASED and
       second.status == E.BuildingPurchaseResult.PURCHASED and
       second.funds == 50 and stock.stock == "unlimited" and
       #stock.items == 1 and stock.items[1] == offer and
       offer.newly_purchased_firearm == nil and
       #buyer.equipment == 2 and buyer.equipment[1] ~= buyer.equipment[2] and
       buyer.equipment[1].cell.column == 0 and buyer.equipment[2].cell.column == 1 and
       buyer.equipment[1].newly_purchased_firearm and
       buyer.equipment[2].newly_purchased_firearm,
       "unlimited offer stays put while purchases copy into first free slots")
local sold = buyer.equipment[1]
assert(Inventory.remove_item(buyer, sold, false) and
       Inventory.at_cell(buyer, { column = 0, row = 0 }) == nil and
       #buyer.equipment == 1, "selling removes the item from its runner")
local full = { equipment = {} }
for slot = 0, 7 do
    Inventory.set_cell(full, { column = slot % 2, row = slot // 2 },
        { id = "medkit" })
end
local refused = Inventory.purchase_item(stock, stock.items[1], full, 100, 25)
assert(refused.status == E.BuildingPurchaseResult.INVENTORY_FULL and
       refused.funds == nil and #full.equipment == 8 and #stock.items == 1 and
       stock.items[1] == offer and offer.newly_purchased_firearm == nil,
       "full inventory refuses purchase without charging or depleting stock")

print("Purchase handler tests passed: ROM 0xEB/0xEC success, class, slot, funds, item and phase branches")
