-- Shared grid and cursor policy for item containers.
local M = {}

M.PLAYER = { rows = 4, columns = 2, options = { empty_selectable = true } }
M.SHOP_OFFERS = { rows = 1, columns = 8, options = { empty_selectable = false } }

function M.container(layout, items)
    local options = {}
    for name, value in pairs(layout.options) do options[name] = value end
    return {
        dimensions = { rows = layout.rows, columns = layout.columns },
        options = options,
        items = items or {},
    }
end

function M.capacity(container)
    return container.dimensions.rows * container.dimensions.columns
end

function M.cell(container, column, row)
    local dimensions = container.dimensions or container
    if column < 0 or column >= dimensions.columns or
       row < 0 or row >= dimensions.rows then
        return nil
    end
    return { column = column, row = row }
end

function M.same_cell(left, right)
    return left ~= nil and right ~= nil and
        left.column == right.column and left.row == right.row
end

function M.at(container, cell)
    for _, item in ipairs(container.items) do
        if M.same_cell(item.cell, cell) then return item end
    end
end

function M.set(container, cell, item)
    if cell == nil then return false end
    local found
    for index, current in ipairs(container.items) do
        if M.same_cell(current.cell, cell) then
            found = index
            break
        end
    end
    if item == nil then
        if found then table.remove(container.items, found) end
        return true
    end
    item.cell = { column = cell.column, row = cell.row }
    if found then
        container.items[found] = item
        return true
    end
    local columns = container.dimensions.columns
    local key = cell.row * columns + cell.column
    local insert_at = #container.items + 1
    for index, current in ipairs(container.items) do
        local current_key = current.cell.row * columns +
            current.cell.column
        if current_key > key then
            insert_at = index
            break
        end
    end
    table.insert(container.items, insert_at, item)
    return true
end

function M.first_empty(container)
    for row = 0, container.dimensions.rows - 1 do
        for column = 0, container.dimensions.columns - 1 do
            local cell = M.cell(container, column, row)
            if M.at(container, cell) == nil then return cell end
        end
    end
end

local directions = {
    up = { 0, -1, "rows" }, down = { 0, 1, "rows" },
    left = { -1, 0, "columns" }, right = { 1, 0, "columns" },
}

function M.move_cursor(container, position, direction)
    local move = directions[direction]
    if not move then return position end
    local column, row = position.column, position.row
    local dimensions = container.dimensions
    local length = dimensions[move[3]]
    for step = 1, length do
        local next_column = column + move[1] * step
        local next_row = row + move[2] * step
        if container.options.wrap then
            next_column = next_column % dimensions.columns
            next_row = next_row % dimensions.rows
        elseif next_column < 0 or next_column >= dimensions.columns or
               next_row < 0 or next_row >= dimensions.rows then
            return position
        end
        local cell = M.cell(container, next_column, next_row)
        if container.options.empty_selectable or M.at(container, cell) then
            return cell
        end
    end
    return position
end

return M
