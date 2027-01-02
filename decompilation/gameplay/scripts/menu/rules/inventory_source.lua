-- Adapt the packed source inventory representation at the shared model edge.
local M = {}
local ItemCatalog = require("items")
local Items = ItemCatalog.catalog
local Layout = require("data.inventory").layouts.player

local function inventory_rules()
    return require("menu.rules.inventory")
end

function M.vid_phone_supply_offer(service_id, archetype_status)
    local offer = require("data.vid_phone_supply_offers")[service_id]
    local item = offer and ItemCatalog.by_id[offer.item]
    return item == nil and { 0 } or
        archetype_status > (offer.maximum_archetype_status or archetype_status) and
        { 2 } or { 1, item.source_inventory_code, offer.phase, offer.price }
end

local function cell(slot)
    return { column = slot % Layout.columns, row = slot // Layout.columns }
end

local function source_item(code, phase, purchased, slot)
    local definition = Items[code]
    return definition, definition and {
        id = definition.id, source_inventory_code = code,
        source_phase = phase, newly_purchased_firearm = purchased ~= 0,
        cell = cell(slot),
    }
end

local function source_runner(item, rounds, weapon, weapon_slot, armor)
    return { items = { item }, rounds = rounds, equipped_weapon_id = weapon,
        equipped_weapon_cell = weapon_slot >= 0 and cell(weapon_slot) or nil,
        equipped_armor_id = armor }
end

local function equipment_result(status, runner, item, phase, include_item_code)
    local weapon = ItemCatalog.by_id[runner.equipped_weapon_id]
    local armor = ItemCatalog.by_id[runner.equipped_armor_id]
    local result = {
        status,
        runner.equipped_weapon_cell and
            runner.equipped_weapon_cell.row * Layout.columns +
                runner.equipped_weapon_cell.column or -1,
        weapon and weapon.source_inventory_code or 0,
        runner.rounds,
        armor and armor.armor and armor.armor.equipment_index or 0,
    }
    if include_item_code then
        result[#result + 1] = item and item.source_inventory_code or 0
    end
    result[#result + 1] = phase or 0
    result[#result + 1] = item and item.newly_purchased_firearm and 1 or 0
    return result
end

function M.first_empty_slot(items, dimensions)
    if type(items) ~= "table" then return nil end
    local layout = dimensions or Layout
    for slot = 1, layout.rows * layout.columns do
        if items[slot] == 0 then return slot end
    end
end

function M.add_item(items, phases, item_code, phase, dimensions)
    local slot = M.first_empty_slot(items, dimensions)
    if slot == nil or type(phases) ~= "table" then return false end
    items[slot], phases[slot] = item_code, phase
    return true
end

function M.consume_source_item(item_code, selected_slot, ...)
    local values = { ... }
    local definition, selected = source_item(
        item_code, values[selected_slot + 9], values[selected_slot + 17],
        selected_slot)
    if selected_slot < 0 then
        for slot = 7, 0, -1 do -- ROM 0x2177E..0x21796
            if values[slot + 1] == item_code then
                selected_slot = slot
                break
            end
        end
    end
    if #values ~= 16 or definition == nil or selected_slot < 0 or
       selected_slot >= 8 or values[selected_slot + 1] ~= item_code then
        return { 0, 0, 0 }
    end
    selected.uses_remaining = values[selected_slot + 9]
    if inventory_rules().consume_uses(
        { selected }, selected.id, 1, selected) ~=
       "consumed" then return { 0, 0, 0 } end
    return { selected_slot + 1,
             selected.uses_remaining > 0 and item_code or 0,
             selected.uses_remaining }
end

function M.purchase_item(item_code, phase, funds, price, funds_available, ...)
    local values = { ... }
    if #values ~= 24 then return { 0 } end
    local definition, selected = source_item(item_code, phase, 0, 0)
    local inventory = inventory_rules()
    local slot = M.first_empty_slot(values, Layout)
    if slot == nil then return { 3 } end
    local runner = { dimensions = Layout, equipment = {} }
    local stock = inventory.offer_container({ selected })
    local purchase = inventory.purchase_item(
        stock, stock.items[1], runner,
        funds_available ~= 0 and funds or nil, price, cell(slot - 1))
    if purchase.status ~= "purchased" then
        return { purchase.status == "insufficient" and 2 or 0 }
    end
    local item = inventory.at_cell(runner, cell(slot - 1))
    values[slot], values[slot + 8], values[slot + 16] =
        item.source_inventory_code, item.source_phase,
        item.newly_purchased_firearm and 1 or 0
    return { 1, purchase.funds, table.unpack(values) }
end

function M.transfer_source_item(selected_slot, selected_code, destination_slot,
                                source_equipped_slot, source_equipped_code,
                                source_rounds, source_armor, preview, discard, ...)
    local values = { ... }
    if #values ~= 48 or selected_slot < 0 or selected_slot >= 8 or
       source_equipped_slot < -1 or source_equipped_slot >= 8 or
       destination_slot < -1 or destination_slot >= 8 or
       values[selected_slot + 1] ~= selected_code or
       (destination_slot >= 0 and values[destination_slot + 25] ~= 0) then
        return { 0 }
    end
    local definition, selected = source_item(
        selected_code, values[selected_slot + 9],
        values[selected_slot + 17], selected_slot)
    local equipped_definition = source_equipped_slot >= 0 and
        values[source_equipped_slot + 1] == source_equipped_code and
        Items[source_equipped_code] or nil
    local armor_definition = ItemCatalog.by_armor_equipment_index[source_armor]
    local source = source_runner(
        selected, source_rounds,
        equipped_definition and equipped_definition.id, source_equipped_slot,
        armor_definition and armor_definition.id)
    local destination = { stock = "depletes" }
    local Inventory = inventory_rules()
    local received
    if destination_slot < 0 then
        if not Inventory.remove_item(source, selected, discard ~= 0, preview ~= 0) then
            return { 0 }
        end
        if preview ~= 0 then
            return { 1 }
        end
    else
        if not Inventory.transfer(source, selected, destination,
                                  cell(destination_slot)) then
            return { 0 }
        end
        received = Inventory.at_cell(destination, cell(destination_slot))
    end
    local received_item = received and Items[received.source_inventory_code]
    local phase = received and received_item.use_profile == "armor" and 0 or
        received and received.source_phase or 0
    return equipment_result(1, source, received, phase, true)
end

function M.inspect_source_item(item_code, pending_medical, field_profile, phase)
    local item = Items[item_code]
    if not item then return { 0, 0 } end
    local rules = inventory_rules()
    local profile = field_profile ~= nil and
        (item.use_effect_profile == field_profile and
            (item.value_property == "rating" and (phase or 0) or 1) or -1) or
        ({ medkit = 1, stim_patch = 2, trauma_patch = 3 })[
            item.use_effect_profile] or item.weapon and 4 or
        item.throwable_action and 5 or 0
    return { rules.classify({ id = item.id }, pending_medical) or 0,
        rules.has_flag({ id = item.id }, "tradeable") and 1 or 0,
        rules.has_flag({ id = item.id }, "sellable") and 1 or 0,
        profile }
end

function M.toggle_source_equipment(selected_slot, item_code, equipped_slot,
                                   equipped_code, rounds, armor, phase, purchase)
    if selected_slot < 0 or selected_slot >= 8 then
        return { 0 }
    end
    local item, selected = source_item(item_code, phase, purchase, selected_slot)
    if not item then return { 0 } end
    selected.armor_marker_id = item.use_profile == "armor" and
        phase ~= 0 and item.id or nil
    local old_item = Items[equipped_code]
    local equipped_armor = ItemCatalog.by_armor_equipment_index[armor]
    local runner = source_runner(
        selected, rounds, old_item and old_item.weapon and old_item.id,
        equipped_slot, equipped_armor and equipped_armor.id)
    local old_capacity = old_item and old_item.weapon and
        old_item.weapon.magazine_capacity or 0
    local new_capacity = item.weapon and item.weapon.magazine_capacity or 0
    local status = inventory_rules().toggle_equipment(
        runner, selected, old_capacity, new_capacity)
    if item.use_profile == "armor" then
        selected.source_phase = selected.armor_marker_id and
            item.armor.equipment_index or 0
    end
    return equipment_result(
        ({ invalid = 6, rejected = 5, armor_unequipped = 4,
           armor_equipped = 3, unequipped = 2, equipped = 1 })[status] or 0,
        runner, selected, selected.source_phase)
end

return M
