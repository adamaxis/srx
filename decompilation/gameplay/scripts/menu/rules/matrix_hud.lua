local D, M = require("data.matrix_hud"), {}
function M.tile_rows(selected_slot, refresh_stage)
    selected_slot = math.max(0, math.min(4, math.floor(selected_slot or 0))); local stage = math.max(0, math.min(12, math.floor(refresh_stage or 0)))
    local markers, marker_flips, refresh = {}, {}, {}
    for slot = 0, 4 do local selected = slot == selected_slot; local row = selected and D.marker_selected or D.marker_empty; local flips = selected and D.marker_selected_flip_x or D.marker_empty_flip_x; for piece, tile in ipairs(row) do markers[#markers + 1] = tile; marker_flips[#marker_flips + 1] = flips[piece] end end
    for _, tile in ipairs(D.refresh_label) do refresh[#refresh + 1] = tile end; refresh[#refresh + 1] = D.refresh_cap
    for cell = 0, 5 do local threshold = 2 * cell + 2; refresh[#refresh + 1] = stage >= threshold and D.refresh_full or stage == threshold - 1 and D.refresh_half or D.refresh_empty end
    refresh[#refresh + 1] = D.refresh_cap; return markers, marker_flips, refresh
end
function M.condition_meter(condition)
    local meter = D.condition_meter
    local value = math.max(0, math.floor(condition or 0))
    local filled = math.min(meter.height, value * meter.rows_per_condition)
    local edge_height = value >= meter.full_condition and meter.edge_frame.full_height or meter.edge_frame.damaged_height
    return { x = meter.x, y = meter.y, width = meter.width, height = meter.height, filled_rows = filled, empty_color = meter.empty_color, edge_x = meter.edge_frame.x, edge_y = meter.edge_frame.y, edge_width = meter.edge_frame.width, edge_height = edge_height }
end
return M
