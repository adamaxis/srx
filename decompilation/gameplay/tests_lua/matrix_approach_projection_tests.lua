package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local Session = require("menu.matrix_session")
local Screen = require("menu.screens.matrix_node_action")
local Capture = dofile("decompilation/gameplay/tests_lua/fixtures/matrix_approach_capture.lua")
local PrimaryCapture = dofile("decompilation/gameplay/tests_lua/fixtures/matrix_primary_approach_capture.lua"); local Projection = require("menu.rules.matrix_approach_projection"); local ApproachArt = require("data.matrix_approach_art"); local EntryProfiles = require("data.matrix_entry_profiles"); assert(#ApproachArt.render_index_by_vblank == #Capture.render_index, "ROM approach art track covers every captured VBlank")
local record, slots = { active = {}, ratings = {}, persona_condition = 10 }, {}
local party = { [0] = { attributes = { intelligence = 6 }, skills = { computer = 6 } } }
local game = setmetatable({ deck_record = function() return record end, deck_slots = function() return slots end,
    party = function() return party end, active_slot = function() return 0 end,
    roll_successes = function() return 10 end, source_random_bound = function() return 9 end, matrix_alert_random_bound = function() return 9 end,
}, { __index = function() return function() end end })
local function hop(beaten)
local ok, state = Session.begin(0, false, 0)
if beaten then state.nodes[4].ic_condition = 0 end -- t_rehop: the earlier fight already crashed this IC.
assert(ok, "ROM System 0 starts at SAN")
local screen, ctx = Screen.new({ matrix_state = state }), { game = game, redraw = function() end }
Screen.enter(screen, ctx)
screen.traversal_view = true
Screen.input(screen, E.Pad.A, ctx)
assert(state.phase == "link_select", "SAN Enter System opens real map input")
local held_map = { title = screen.title, text = screen.text, labels = screen.labels, row = screen.row, matrix_map_cells = screen.matrix_map_cells, matrix_map_labels = screen.matrix_map_labels, matrix_map_persona_cell = screen.matrix_map_persona_cell, matrix_map_cursor_cell = screen.matrix_map_cursor_cell }
Screen.input(screen, E.Pad.A, ctx)
assert(state.current_node == 4 and state.world_entry, "pad A commits SAN to CPU")
return screen, state, ctx, held_map
end
local screen, state, ctx, held_map = hop(false); local arrival_flash_palette_lead = { 0x0EEE, 0x0AAA, 0x0888, 0x0666, 0x0444, 0x0222, 0 }
for frame = 1, 450 do
    local view = Session.traversal_view(state)
    assert(view.display_black == (frame >= 37 and frame <= 73), "ROM map/black/world boundary f" .. frame)
    assert(view.hud_visible == (frame >= 120), "ROM HUD visibility f" .. frame)
    assert(view.ic_visible == (frame >= 384), "ROM IC appearance f" .. frame)
    if frame >= 384 then assert(view.ic_asset_mode == -1 and view.ic_asset_frame == ({1,2,3,4,5,0})[((frame - 384) // 11) % 6 + 1], "pad-driven IC spin/bob frame " .. frame) end
    assert(view.model_flash == ((frame >= 384 and frame <= 390) and E.MatrixNodeFlash.WHITE or E.MatrixNodeFlash.NONE) and (frame < 384 or frame > 390 or view.model_pulse_window[1] == arrival_flash_palette_lead[frame - 383]), "ROM seven-frame entry flash and palette shift f" .. frame)
    assert(view.persona_pose == (frame >= 384 and E.MatrixPersonaPose.COMBAT_BACK or E.MatrixPersonaPose.FLY), "ROM fly/combat pose f" .. frame)
    if frame == 74 or frame == 103 or frame == 104 then assert(view.persona_asset_frame == (frame < 104 and E.MatrixPersonaAsset.FLY or E.MatrixPersonaAsset.FLY_WIDE), "ROM flight pose changes at f104") end
    assert((screen.matrix_map_cells ~= nil) == (frame <= 36), "ROM post-confirm map hold f" .. frame)
    if frame <= 36 then for key, value in pairs(held_map) do assert(screen[key] == value, "ROM retained map " .. key .. " f" .. frame) end else assert(screen.matrix_map_labels == nil and screen.matrix_map_cursor_cell == nil and screen.matrix_map_persona_cell == nil, "ROM map sprites cleared after f36") end
    if frame < 138 then assert(view.model_canvas_width == 0, "node absent before f138") end
    if frame >= 138 and frame <= 377 then
        local index = frame - Capture.first_frame + 1
        local render = Capture.render_index[index] + 1
        assert(ApproachArt.render_index_by_vblank[index] == Capture.render_index[index], "ROM approach art track VBlank " .. index)
        local expected_art = view.world_model_id == ApproachArt.world_model_id and frame < 377 and ApproachArt.render_index_by_vblank[index] or -1
        assert(view.model_approach_sprite_frame == expected_art, "ROM approach art frame " .. frame .. " expected " .. expected_art .. " got " .. tostring(view.model_approach_sprite_frame))
        assert(math.abs(view.model_canvas_x - Capture.node_x[index]) <= 1 and
               math.abs(view.model_canvas_y - Capture.node_y[index]) <= 1,
               "ROM per-frame node origin f" .. frame)
        assert(math.abs(view.model_canvas_width - Capture.width[render]) <= 2 and
               math.abs(view.model_canvas_height - Capture.height[render]) <= 2,
               "ROM per-frame node size f" .. frame)
    end
    Screen.input(screen, 0, ctx)
end
Session.finish(state)
screen, state, ctx = hop(true)
for frame = 1, 568 do
    local view = Session.traversal_view(state)
    assert(not view.ic_visible and view.palette_theme == state.nodes[4].colour, "beaten approach stays coloured without IC f" .. frame)
    if frame >= 384 and frame < 538 then
        assert(view.persona_pose == E.MatrixPersonaPose.DIVE and screen.matrix_traversal_view, "beaten node dives before menu f" .. frame)
        if frame >= 384 and frame <= 391 then assert(view.persona_asset_frame == ({13,13,13,13,14,15,16,17})[frame - 383], "GPGX dive pose at f" .. frame) end
    elseif frame >= 538 and frame < 568 then
        assert(view.model_canvas_width == 0 and view.display_black, "ROM node disappears for wipe at f538")
    end
    if frame == 568 then assert(not screen.matrix_traversal_view and #screen.labels > 0, "beaten node opens menu after dive/wipe") end
    Screen.input(screen, 0, ctx)
end
Session.finish(state)
local primary_node, green4_node, source, canvas = { function_id = EntryProfiles.primary.model_id, colour = E.MatrixNodePaletteTheme.BLUE }, { function_id = EntryProfiles.primary.model_id, colour = E.MatrixNodePaletteTheme.GREEN_4 }, EntryProfiles.primary.source_green_bounds, EntryProfiles.primary.source_canvas
assert(not Projection.for_entry(primary_node, EntryProfiles.primary, { is_hop = false, sequence_vblanks = 0 }), "primary node mask remains absent until the ROM stream publishes its first sample")
for sequence_vblank = 1, #PrimaryCapture.node_x do
    local sample = { x = PrimaryCapture.node_x[sequence_vblank], y = PrimaryCapture.node_y[sequence_vblank], width = PrimaryCapture.width[sequence_vblank], height = PrimaryCapture.height[sequence_vblank] }; local scale_x, scale_y = sample.width / source.width, sample.height / source.height
    local projected = Projection.for_entry(primary_node, EntryProfiles.primary, { is_hop = false, sequence_vblanks = sequence_vblank }); assert(projected, "primary ROM node appears during entry stream vblank " .. sequence_vblank)
    local green4_projected = Projection.for_entry(green4_node, EntryProfiles.primary, { is_hop = false, sequence_vblanks = sequence_vblank })
    assert(projected.x == sample.x - math.floor(source.x * scale_x + 0.5) and projected.y == sample.y - math.floor(source.y * scale_y + 0.5) and
           projected.width == math.floor(canvas.width * scale_x + 0.5) and projected.height == math.floor(canvas.height * scale_y + 0.5),
           "primary node frame-indexed ROM projection vblank " .. sequence_vblank)
    assert(sequence_vblank == #PrimaryCapture.node_x and green4_projected.x == 106 and green4_projected.y == 48 and green4_projected.width == 110 and green4_projected.height == 62 or sequence_vblank < #PrimaryCapture.node_x and green4_projected.x == projected.x and green4_projected.y == projected.y and green4_projected.width == projected.width and green4_projected.height == projected.height, "Green-4 primary model follows captured canvas through settle vblank " .. sequence_vblank)
end; print("matrix_approach_projection_tests: SAN->CPU and primary frames match independent ROM tracks")
