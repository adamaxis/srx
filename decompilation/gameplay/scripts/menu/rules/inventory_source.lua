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

function M.add_item(items, phases, item_code, phase, dimensions)
    if type(items) ~= "table" then return nil end
    for slot = 1, dimensions.rows * dimensions.columns do
        if items[slot] == 0 then
            if phases == nil then return slot end
            items[slot], phases[slot] = item_code, phase
            return true
        end
    end
    return false
end

function M.purchase_item(item_code, phase, funds, price, funds_available, ...)
    local values = { ... }
    if #values ~= 24 then return { 0 } end
    local definition, selected = source_item(item_code, phase, 0, 0)
    local inventory = inventory_rules()
    local slot = inventory.add_source_item(values, nil, nil, nil, Layout)
    if not slot then return { 3 } end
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
    local armor_definition = source_armor > 0 and
        ItemCatalog.by_armor_equipment_index[source_armor] or nil
    local source = {
        dimensions = Layout,
        stock = "depletes",
        equipment = { selected },
        rounds = source_rounds,
        equipped_weapon_id = equipped_definition and equipped_definition.id,
        equipped_weapon_cell = source_equipped_slot >= 0 and
            cell(source_equipped_slot) or nil,
        equipped_armor_id = armor_definition and armor_definition.id or nil,
    }
    local destination = { dimensions = Layout, stock = "depletes", items = {} }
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
    local source_weapon = source.equipped_weapon_id and
        ItemCatalog.by_id[source.equipped_weapon_id]
    local source_armor = source.equipped_armor_id and
        ItemCatalog.by_id[source.equipped_armor_id]
    local received_item = received and Items[received.source_inventory_code]
    return {
        1,
        source.equipped_weapon_cell and
            source.equipped_weapon_cell.row * Layout.columns +
                source.equipped_weapon_cell.column or -1,
        source_weapon and source_weapon.source_inventory_code or 0,
        source.rounds,
        source_armor and source_armor.armor and
            source_armor.armor.equipment_index or 0,
        received and received.source_inventory_code or 0,
        received and received_item.use_profile == "armor" and 0 or
            received and received.source_phase or 0,
        received and received.newly_purchased_firearm and 1 or 0,
    }
end

function M.inspect_source_item(item_code, pending_medical)
    local item = Items[item_code]
    if not item then return { 0, 0 } end
    local rules = inventory_rules()
    return { ({ first_aid = 1, automatic_use = 2,
        weapon_or_gear = 3, armor = 4 })[
            rules.classify({ id = item.id }, pending_medical)] or 0,
        rules.can_trade({ id = item.id }) and 1 or 0 }
end

function M.toggle_source_equipment(selected_slot, item_code, equipped_slot,
                                   equipped_code, rounds, armor, phase, purchase,
                                   meter_delta)
    if selected_slot < 0 or selected_slot >= 8 then
        return { 0 }
    end
    local item, selected = source_item(item_code, phase, purchase, selected_slot)
    if not item then return { 0 } end
    selected.armor_marker_id = item.use_profile == "armor" and
        phase ~= 0 and item.id or nil
    local old_item = Items[equipped_code]
    local equipped_armor = armor > 0 and
        ItemCatalog.by_armor_equipment_index[armor] or nil
    local runner = {
        dimensions = Layout,
        items = { selected },
        rounds = rounds,
        equipped_weapon_id = old_item and old_item.id,
        equipped_weapon_cell = equipped_slot >= 0 and
            cell(equipped_slot) or nil,
        equipped_armor_id = equipped_armor and equipped_armor.id or nil,
    }
    local old_capacity = old_item and old_item.weapon and
        old_item.weapon.magazine_capacity or 0
    local new_capacity = item.weapon and item.weapon.magazine_capacity or 0
    local Inventory = inventory_rules()
    local status
    if meter_delta == nil then
        status = Inventory.toggle_equipment(
            runner, selected, old_capacity, new_capacity)
    elseif item.weapon ~= nil then
        local rounds = math.max(0, math.min(item.weapon.magazine_capacity,
            runner.rounds + meter_delta))
        status = rounds == runner.rounds and "no_change" or "equipped"
        runner.rounds = rounds
    elseif item.use_profile == "equip" and
           item.throwable_animation_resource ~= nil then
        selected.source_phase = math.max(0, math.min(255,
            selected.source_phase + meter_delta))
        status = selected.source_phase == phase and "no_change" or
            selected.source_phase == 0 and "unequipped" or "equipped"
        if status == "unequipped" then
            Inventory.remove_item(runner, selected, false, false, true)
        end
    else
        status = "no_change"
    end
    local code = runner.equipped_weapon_id and
        ItemCatalog.by_id[runner.equipped_weapon_id].source_inventory_code or 0
    local armor_item = runner.equipped_armor_id and
        ItemCatalog.by_id[runner.equipped_armor_id]
    local source_armor = armor_item and armor_item.armor and
        armor_item.armor.equipment_index or 0
    if item.use_profile == "armor" then
        selected.source_phase = selected.armor_marker_id and
            item.armor.equipment_index or 0
    end
    return {
        ({ invalid = 6, rejected = 5, armor_unequipped = 4,
           armor_equipped = 3, unequipped = 2, equipped = 1 })[status] or 0,
        runner.equipped_weapon_cell and
            runner.equipped_weapon_cell.row * Layout.columns +
                runner.equipped_weapon_cell.column or -1,
        code,
        runner.rounds,
        source_armor,
        selected.source_phase,
        selected.newly_purchased_firearm and 1 or 0,
    }
end

return M
