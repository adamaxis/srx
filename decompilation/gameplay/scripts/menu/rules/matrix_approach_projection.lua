local Profiles = require("data.matrix_entry_profiles")
local M = {}
local round = function(value) return math.floor(value + 0.5) end
local function sample_for(profile, elapsed)
    if type(profile.projection_track) == "string" then
        local index = 0
        for row in profile.projection_track:gmatch("[^;]+") do
            if index == elapsed then
                local frame, x, y, width, height = row:match("(%d+),(%d+),(%d+),(%d+),(%d+)")
                return { vblank = tonumber(frame), x = tonumber(x), y = tonumber(y), width = tonumber(width), height = tonumber(height) }
            end
            index = index + 1
        end
        return nil
    end
    local samples = profile.projection_samples
    if type(samples) ~= "table" then return nil end
    local selected
    for _, sample in ipairs(samples) do
        if sample.vblank > elapsed then break end
        selected = sample
    end
    return selected
end
function M.for_entry(node, profile, entry)
    if type(node) ~= "table" then return nil end
    profile = profile or Profiles[node.function_id == 0 and "primary" or "compact"]
    if not entry then return profile.default_canvas end
    if node.function_id ~= profile.model_id or node.colour ~= profile.palette_theme then return profile.default_canvas end
    local sample = sample_for(profile, entry.sequence_vblanks or 0)
    if not sample then return profile.default_canvas end
    if sample.width <= 0 or sample.height <= 0 then if profile.projection_track then return nil else return profile.default_canvas end end
    local source = profile.source_green_bounds
    if not source then return profile.default_canvas end
    local canvas = profile.source_canvas or { width = 96, height = 80 }
    local scale_x, scale_y = sample.width / source.width, sample.height / source.height
    return { x = sample.x - round(source.x * scale_x), y = sample.y - round(source.y * scale_y),
             width = round(canvas.width * scale_x), height = round(canvas.height * scale_y) }
end

return M
