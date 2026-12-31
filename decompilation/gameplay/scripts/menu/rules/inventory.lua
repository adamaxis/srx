-- Runner equipment rules over named item identities and item-specific facts.
-- The host translates source item records into this positioned equipment list.
local E = require("enums")
local Items = require("items").by_id
local Accessories = require("data.accessories")
local Data = require("data.inventory")
local B = E.ItemBranch
local PLAYER = Data.layouts.player
local SHOP_OFFERS = Data.layouts.shop_offers
local M = { COLUMNS = PLAYER.columns, ROWS = PLAYER.rows }
M.PLAYER = PLAYER

function M.cell(column, row)
    if column < 0 or column >= PLAYER.columns or
       row < 0 or row >= PLAYER.rows then return nil end
    return { column = column, row = row }
end

function M.same_cell(left, right)
    return left ~= nil and right ~= nil and
           left.column == right.column and left.row == right.row
end

function M.capacity(container)
    container = container.dimensions or container
    return container.rows * container.columns
end

function M.container(runner)
    return M.indexed_container(PLAYER, 0, runner.equipment or {})
end

function M.indexed_container(layout, count, items)
    local placed = items or {}
    for index = 0, count - 1 do
        placed[index + 1] = {
            cell = {
                column = index % layout.columns,
                row = index // layout.columns,
            },
        }
    end
    return {
        dimensions = layout,
        options = layout.options,
        items = placed,
    }
end

function M.offer_container(count)
    return M.indexed_container(SHOP_OFFERS,
        type(count) == "number" and count or #(count or {}))
end

function M.at_cell(runner, cell)
    for _, item in ipairs(runner.items or runner.equipment or {}) do
        if M.same_cell(item.cell, cell) then return item end
    end
end

function M.items(record)
    return type(record.inventory) == "table" and record.inventory or
        type(record.equipment) == "table" and record.equipment or {}
end

function M.at_slot(record, slot)
    return M.find_item(record, nil, false, nil,
        function(item) return item.slot == slot end)
end

function M.find_item(record, item_id, reverse, maximum_slot, accept)
    local items = M.items(record)
    for offset = 0, #items - 1 do
        local item = items[reverse and #items - offset or offset + 1]
        if (item_id == nil or item.id == item_id) and
           (accept == nil or accept(item)) and
           (maximum_slot == nil or item.slot <= maximum_slot) then
            return item
        end
    end
end

function M.set_cell(runner, cell, item)
    if cell == nil or M.cell(cell.column, cell.row) == nil then return false end
    local equipment = runner.equipment or {}
    runner.equipment = equipment
    local cell_order = cell.row * M.COLUMNS + cell.column
    if item ~= nil then item.cell = M.cell(cell.column, cell.row) end
    for current, existing in ipairs(equipment) do
        if M.same_cell(existing.cell, cell) then
            if item == nil then
                table.remove(equipment, current)
            else
                equipment[current] = item
            end
            return true
        elseif item ~= nil and
               existing.cell.row * M.COLUMNS + existing.cell.column > cell_order then
            table.insert(equipment, current, item)
            return true
        end
    end
    if item ~= nil then
        table.insert(equipment, item)
    end
    return true
end

function M.free_cell(runner)
    for slot = 0, M.ROWS * M.COLUMNS - 1 do
        local cell = M.cell(slot % M.COLUMNS, slot // M.COLUMNS)
        if M.at_cell(runner, cell) == nil then return cell end
    end
end

function M.first_empty_slot(items, dimensions)
    if type(items) ~= "table" then return nil end
    for slot = 1, M.capacity(dimensions or PLAYER) do
        if items[slot] == 0 then return slot end
    end
end

function M.set_source_item(items, phases, slot, item_code, phase)
    if type(items) ~= "table" or type(phases) ~= "table" or
       slot == nil or items[slot] ~= 0 then return false end
    items[slot] = item_code
    phases[slot] = phase
    return true
end

function M.move_cursor(container, position, direction)
    local move = Data.directions[direction]
    if not move then return position end
    local dimensions = container.dimensions
    for step = 1, dimensions[move[3]] do
        local column = position.column + move[1] * step
        local row = position.row + move[2] * step
        if container.options.wrap then
            column = column % dimensions.columns
            row = row % dimensions.rows
        elseif column < 0 or column >= dimensions.columns or
               row < 0 or row >= dimensions.rows then
            return position
        end
        local cell = { column = column, row = row }
        if container.options.empty_selectable or
           M.at_cell(container, cell) ~= nil then
            return cell
        end
    end
    return position
end

function M.selected(runner, column, row)
    return M.at_cell(runner, M.cell(column, row))
end

local function definition(item)
    return item and Items[item.id] or nil
end

function M.classify(item, pending_medical)
    local data = definition(item)
    if data == nil then return nil end
    if pending_medical and Data.first_aid_kinds[data.kind] then
        return B.FIRST_AID
    end
    if Data.automatic_use_kinds[data.kind] then return B.AUTOMATIC_USE end
    if data.kind == "armor" then return B.ARMOR end
    return B.WEAPON_OR_GEAR
end

local function is_firearm(item_id)
    local data = Items[item_id]
    return data ~= nil and data.kind == "firearm"
end

local function clear_equipped_weapon(runner)
    runner.equipped_weapon_id = nil
    runner.equipped_weapon_cell = nil
    runner.equipped_weapon_state = E.WeaponSelectionState.EMPTY
end

function M.mark_newly_purchased(item)
    if not is_firearm(item and item.id) then return false end
    item.newly_purchased_firearm = true
    return true
end

function M.purchase_item(runner, item, funds, price)
    if type(runner) ~= "table" or type(item) ~= "table" or
       Items[item.id] == nil or type(funds) ~= "number" or
       type(price) ~= "number" then return { status = "service_unavailable" } end
    local cell = M.free_cell(runner)
    if cell == nil then return { status = "inventory_full" } end
    if funds < price then return { status = "insufficient" } end
    M.mark_newly_purchased(item)
    M.set_cell(runner, cell, item)
    return { status = "purchased", funds = funds - price }
end

function M.attach_accessory(runner, cell, accessory_id, funds, shop)
    local firearm = M.at_cell(runner, cell)
    if firearm == nil then
        return { status = "firearm_unavailable", cost = 0 }
    end
    local purchase = Accessories.purchase(
        accessory_id, firearm.id, firearm.accessories or 0, funds, shop)
    if purchase.status == "purchased" then
        firearm.accessories = purchase.phase
    end
    return purchase
end

local function percent(rounds, capacity)
    local amount = rounds * 100
    if capacity <= 0 then return 0 end
    local value = amount // capacity
    if amount % capacity ~= 0 then value = value + 1 end
    return value
end

local function scale(percent_value, capacity)
    if capacity <= 0 then return 0 end
    local amount = percent_value * capacity
    local value = amount // 100
    if amount % 100 >= 50 then value = value + 1 end
    return value
end
M.percent, M.scale = percent, scale

function M.toggle_equipment(runner, selected, old_capacity, new_capacity)
    local item = selected and M.at_cell(runner, selected.cell)
    if item == nil or item.id ~= selected.id then return "invalid" end
    local branch = M.classify(item)
    if branch == B.ARMOR then
        -- ROM 0x121A4/0x121A8 clears the global armor and only the selected
        -- cell marker; 0x121B4/0x121B8 equips and marks that selected cell [C].
        if runner.equipped_armor_id ~= nil then
            runner.equipped_armor_id = nil
            item.armor_marker_id = nil
            return "armor_unequipped"
        end
        runner.equipped_armor_id = item.id
        item.armor_marker_id = item.id
        return "armor_equipped"
    end
    if branch ~= B.WEAPON_OR_GEAR then return "rejected" end

    local old_rounds = runner.rounds
    local current_firearm = runner.equipped_weapon_cell ~= nil and
                            is_firearm(runner.equipped_weapon_id)
    local carried_rounds = current_firearm and
        percent(old_rounds, old_capacity) or old_rounds
    if M.same_cell(runner.equipped_weapon_cell, item.cell) then
        runner.rounds = carried_rounds
        clear_equipped_weapon(runner)
        runner.selected_spell_id = nil
        return "unequipped"
    end

    if is_firearm(item.id) and item.newly_purchased_firearm then
        runner.rounds = new_capacity
        item.newly_purchased_firearm = nil
    else
        runner.rounds = is_firearm(item.id) and
            scale(carried_rounds, new_capacity) or carried_rounds
    end
    runner.equipped_weapon_id = item.id
    runner.equipped_weapon_cell = {
        column = item.cell.column, row = item.cell.row,
    }
    runner.equipped_weapon_state = nil
    runner.selected_spell_id = nil
    return "equipped"
end

function M.can_discard(item)
    local data = definition(item)
    local totem_cell = M.cell(M.COLUMNS - 1, M.ROWS - 1)
    return not (item and data and data.kind == "totem" and
                M.same_cell(item.cell, totem_cell))
end

function M.can_trade(item)
    local data = definition(item)
    return data ~= nil and Data.tradeable_kinds[data.kind] == true
end

local function remove(runner, item, discard)
    if M.same_cell(runner.equipped_weapon_cell, item.cell) and
       runner.equipped_weapon_id == item.id then
        clear_equipped_weapon(runner)
        if discard then runner.rounds = 0 end
    end
    if runner.equipped_armor_id == item.id then
        runner.equipped_armor_id = nil
    end
    M.set_cell(runner, item.cell, nil)
end

function M.remove_item(runner, selected, discard)
    local item = selected and M.at_cell(runner, selected.cell)
    if item == nil or item.id ~= selected.id or
       (discard and not M.can_discard(item)) then
        return false
    end
    remove(runner, item, discard == true)
    return true
end

function M.consume_uses(items, item_id, remaining)
    local changed = false
    for index = #items, 1, -1 do
        local item = items[index]
        if item.id == item_id then
            local uses = item.uses_remaining or 0
            local consumed = math.min(remaining, uses)
            item.uses_remaining = uses - consumed
            remaining = remaining - consumed
            changed = true
            if item.uses_remaining == 0 then table.remove(items, index) end
            if remaining == 0 then
                return "consumed", changed
            end
        end
    end
    return "exhausted", changed
end

function M.set_ammo(runner, rounds, clips)
    runner.rounds = rounds
    runner.clips = clips
end

function M.set_force(runner, force)
    runner.force = force
end

function M.select_spell(runner, pending, force)
    runner.rounds = pending and pending.rounds or runner.rounds
    runner.selected_spell_id = pending and pending.id or runner.selected_spell_id
    clear_equipped_weapon(runner)
    runner.force = force
end

function M.reload(runner, capacity, clip_size)
    local rounds = runner.rounds + clip_size
    if capacity ~= 0 and rounds > capacity then rounds = capacity end
    M.set_ammo(runner, rounds & 0xFF, (runner.clips - 1) & 0xFF)
end

function M.transfer_clips(source, destination, quantity)
    source.clips = source.clips - quantity
    destination.clips = (destination.clips + quantity) & 0xFF
end

-- ROM 0x11FFA adds clips, 0x12014 skips zero totals, 0x12024..0x1203A writes quotient plus flagged remainder.
function M.distribute_clips(party)
    local count, total = 0, 0
    for slot = 0, 2 do
        local runner = party[slot]
        if runner and runner.runner_facts.lifecycle.active then
            count = count + 1
            total = (total + runner.clips) & 0xFF
        end
    end
    if count < 2 then return false, false end
    if total == 0 then return true, false end
    local quotient, remainder = total // count, total % count
    for slot = 0, 2 do
        local runner = party[slot]
        if runner then
            local bonus = runner.runner_facts.clip_distribution_remainder and remainder or 0
            M.set_ammo(runner, runner.rounds, (quotient + bonus) & 0xFF)
        end
    end
    return true, true
end

function M.next_recipient(active, source, after)
    for step = 1, 3 do
        local candidate = (after + step) % 3
        if candidate ~= source and active[candidate] then return candidate end
    end
end

function M.transfer(source, selected, destination, destination_cell)
    local item = selected and M.at_cell(source, selected.cell)
    if item == nil or item.id ~= selected.id or
       destination_cell == nil or M.at_cell(destination, destination_cell) ~= nil or
       not M.can_trade(item) then
        return false
    end

    remove(source, item, false)
    return M.set_cell(destination, destination_cell, item)
end

return M
