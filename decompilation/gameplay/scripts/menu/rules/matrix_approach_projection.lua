local Profiles = require("data.matrix_entry_profiles"); local ApproachArt = require("data.matrix_approach_art"); local M = {}

local round = function(value) return math.floor(value + 0.5) end

local function sample_for(profile, elapsed, captured)
    if (captured or profile == Profiles.primary) and type(profile.projection_track) == "table" then
        local track, index = profile.projection_track, math.min(elapsed + 1, #profile.projection_track.x)
        return { x = track.x[index], y = track.y[index], width = track.width[index], height = track.height[index] }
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
    if not entry or not profile.projection_track and (node.function_id ~= profile.model_id or node.colour ~= profile.palette_theme) then return profile.default_canvas end
    if not entry.is_hop and entry.sequence_vblanks >= profile.duration_vblanks and profile.settled_palette_canvases and profile.settled_palette_canvases[node.colour] then return profile.settled_palette_canvases[node.colour] end
    local calibrated = not entry.is_hop and node.function_id == profile.model_id and node.colour == profile.palette_theme
    local sample = sample_for(profile, entry.sequence_vblanks or 0, not calibrated or profile == Profiles.primary)
    local art_frame = profile == Profiles.compact and node.function_id == ApproachArt.world_model_id and entry.sequence_vblanks < profile.duration_vblanks and ApproachArt.render_index_by_vblank[math.min(entry.sequence_vblanks + 1, #ApproachArt.render_index_by_vblank)] or nil
    if not sample then if calibrated then return nil end; return profile.default_canvas end
    if not calibrated and not (profile == Profiles.primary and not entry.is_hop) then sample.approach_sprite_frame = art_frame; return sample end
    if sample.width <= 0 or sample.height <= 0 then return nil end
    local source = profile.source_green_bounds
    if not source then return profile.default_canvas end
    local canvas = profile.source_canvas or { width = 96, height = 80 }
    local scale_x, scale_y = sample.width / source.width, sample.height / source.height
    return { x = sample.x - round(source.x * scale_x), y = sample.y - round(source.y * scale_y), width = round(canvas.width * scale_x), height = round(canvas.height * scale_y), approach_sprite_frame = art_frame }
end

return M
