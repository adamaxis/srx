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

return M
