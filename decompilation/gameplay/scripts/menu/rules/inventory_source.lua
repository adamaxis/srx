-- Adapt the packed source inventory representation at the shared model edge.
local M = {}

function M.first_empty_slot(items, dimensions)
    if type(items) ~= "table" then return nil end
    for slot = 1, dimensions.rows * dimensions.columns do
        if items[slot] == 0 then return slot end
    end
end

function M.set_item(items, phases, slot, item_code, phase)
    if type(items) ~= "table" or type(phases) ~= "table" or
       slot == nil or items[slot] ~= 0 then return false end
    items[slot] = item_code
    phases[slot] = phase
    return true
end

function M.consume(item_code, ...)
    local values = { ... }
    if #values ~= 16 then return {} end
    for index = 8, 1, -1 do
        if values[index] == item_code then
            local quantity = values[index + 8]
            local remaining = quantity > 1 and quantity - 1 or 0
            return { index, remaining > 0 and item_code or 0, remaining }
        end
    end
    return { 0, 0, 0 }
end

function M.discard(catalog, remove_item, layout, preview, slot, equipped_slot,
                   equipped_code, rounds, armor_index, ...)
    local values = { ... }
    local capacity = layout.rows * layout.columns
    if #values ~= capacity * 2 or slot < 0 or slot >= capacity or
       equipped_slot < -1 or equipped_slot >= capacity then return { 0 } end
    local definition = catalog[values[slot + 1]]
    if definition == nil then return { 0 } end
    local item = {
        id = definition.id,
        cell = { column = slot % layout.columns,
                 row = slot // layout.columns },
    }
    local equipped = equipped_slot == slot
    local armor = armor_index > 0 and catalog[armor_index + 0x2B]
    local runner = {
        equipment = { item },
        rounds = rounds,
        equipped_weapon_id = equipped and item.id,
        equipped_weapon_cell = equipped and item.cell,
        equipped_armor_id = armor and armor.id,
    }
    if not remove_item(runner, item, true) then return { 0 } end
    if preview ~= 0 then return { 1 } end
    values[slot + 1] = 0
    values[slot + capacity + 1] = 0
    values[#values + 1] = equipped and -1 or equipped_slot
    values[#values + 1] = equipped and 0 or equipped_code
    values[#values + 1] = runner.rounds
    values[#values + 1] = armor and armor.id == item.id and
        runner.equipped_armor_id == nil and 0 or armor_index
    return { 1, table.unpack(values) }
end

return M
