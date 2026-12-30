package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums")
local Approach = require("data.matrix_node_approach")
local EntryProfiles = require("data.matrix_entry_profiles")
local MatrixSession = require("menu.matrix_session")
local MatrixNodeAction = require("menu.screens.matrix_node_action")
local Mode = E.MatrixWorldEffectMode
local cases = {
    { system_id = 0, node_id = 1, expected_mode = Mode.MODE_02 }, -- IC combo 0x02
    { system_id = 0, node_id = 3, expected_mode = Mode.MODE_06 }, -- IC combo 0x05
    { system_id = 3, node_id = 3, expected_mode = Mode.MODE_07 }, -- IC combo 0x06
    { system_id = 2, node_id = 1, expected_mode = Mode.MODE_03 }, -- IC combo 0x17
    { system_id = 5, node_id = 8, expected_mode = Mode.MODE_08 }, -- IC combo 0x04
}
local seen_modes = {}
local function advance_entry(state, label)
    local phase_before = state.world_entry.phase
    assert(MatrixSession.advance_world_entry(state), label)
    if phase_before == "motion" and state.world_entry.phase == "motion" then
        MatrixSession.advance_world_effect_frame(state)
    end
end
local function assert_entry_fields(view, expected, label)
    for _, k in ipairs({ "camera_x", "camera_y", "screen_x", "screen_y", "horizontal_samples", "vertical_samples", "scale_step_x", "scale_step_y" }) do
        assert(view["world_entry_" .. k] == expected[k], label .. " " .. k)
    end
end
local function assert_effect_snapshot(state, label)
    local node = MatrixSession.current_node(state)
    local view = MatrixSession.traversal_view(state)
    local selector = assert(Approach.ic_combos[node.ic_code], label .. " IC combo has no ROM selector")
    assert(view.world_effect_mode == selector.normal_mode, label .. " selector chooses the ROM effect mode")
    local mode = assert(Approach.effect_modes[view.world_effect_mode],
                        label .. " selected effect mode has no ROM frame list")
    local frame = assert(mode.frames[view.world_effect_phase + 1],
        label .. " selected phase is covered by the ROM frame list")
    assert(view.world_model_id == node.function_id, label .. " world model id follows the current ROM node")
    assert(view.world_effect_sprite_frame_address == frame.address and
           view.world_effect_sprite_list_address == frame.sprite_list_address and
           view.world_effect_sprite_record_count == #frame.sprite_records,
        label .. " snapshot points at the selected ROM sprite records")
    assert(#view.world_effect_sprite_records == #frame.sprite_records,
        label .. " snapshot publishes every selected ROM sprite record")
    for index, record in ipairs(frame.sprite_records) do
        local published = view.world_effect_sprite_records[index]
        assert(published.address == record.address and
               published.x_offset == record.x_offset and
               published.y_offset == record.y_offset and
               published.sprite_byte == record.sprite_byte and
               published.pattern_offset == record.pattern_offset, label .. " publishes ROM sprite record " .. index)
    end
end

for _, case in ipairs(cases) do
    local label = string.format("system %d node %d", case.system_id, case.node_id)
    local started, state = MatrixSession.begin(case.system_id, false, case.node_id, nil, true, 4)
    assert(started and state, label .. " loads from the ROM-derived catalog")
    local node = MatrixSession.current_node(state)
    assert(node and Approach.ic_combos[node.ic_code], label .. " has an IC combo")
    assert(MatrixSession.begin_world_entry(state, true), label .. " begins entry")
    assert(state.world_effect_animation.mode == case.expected_mode, label .. " covers its expected ROM effect family")
    seen_modes[state.world_effect_animation.mode] = true
    assert_effect_snapshot(state, label .. " initial")
    -- Drive the actual setup -> motion progression; compare every resulting
    -- effect phase to the extracted list selected by the live node record.
    for tick = 1, 8 do
        advance_entry(state, label .. " advances entry")
        assert_effect_snapshot(state, label .. " tick " .. tick)
    end
    while state.world_entry.phase == "setup" do
        assert(MatrixSession.advance_world_entry(state), label .. " completes ROM setup")
    end
    for frame_index = 1, 4 do
        local expected = Approach.qa_compact_entry.frames[frame_index]
        while state.world_entry.sequence_vblanks < expected.vblank do
            advance_entry(state, label .. " advances to ROM frame " .. frame_index)
        end
        local view = MatrixSession.traversal_view(state)
        assert(view.world_entry_published_frame == frame_index and view.world_entry_sequence_vblanks == expected.vblank, label)
        assert_entry_fields(view, expected, label .. " frame " .. frame_index)
    end
    MatrixSession.finish(state)
end

-- Cyber-info returns to the blue SAN; its known full model must survive the deck modal.
do
    local ok, san = MatrixSession.begin(0, false, 0)
    assert(ok, "cyber-info SAN fixture starts")
    local function full_san()
        local view = MatrixSession.traversal_view(san)
        assert(view.model_canvas_x == 104 and view.model_canvas_y == 48 and
               view.model_canvas_width == 112 and view.model_canvas_height == 64,
               "ROM blue SAN keeps its full 112x64 canvas at 104,48")
    end
    full_san()
    assert(MatrixSession.begin_world_entry(san), "cyber-info return begins SAN entry")
    while san.world_entry.phase ~= "settled" do MatrixSession.advance_world_entry(san) end
    full_san()
    MatrixSession.finish(san)
end
local distinct_modes = 0
for _ in pairs(seen_modes) do distinct_modes = distinct_modes + 1 end
assert(distinct_modes >= 4, "fixtures exercise at least four ROM IC effect modes")

-- Enter through the production node-action lifecycle. ROM 0x54662 begins
-- only after the setup loop and selected world-entry stream return.
local started, handoff_state = MatrixSession.begin(2, false, 1, nil, true, 0)
assert(started and handoff_state, "handoff uses a ROM catalog node")
local screen = MatrixNodeAction.new({ matrix_state = handoff_state, traversal_view = true })
local context = { game = {
        world_effect_gate_negative = function() return true end,
        deck_record = function() return { active = {}, ratings = {} } end,
        deck_slots = function() return {} end,
}, redraw = function() end }
MatrixNodeAction.enter(screen, context)
assert(screen.world_entry_pending, "node-action waits for world entry")
local compact_entry = Approach.qa_compact_entry
assert(handoff_state.world_entry.profile_id == "compact" and
       compact_entry.duration_vblanks == 239, "ROM compact stream selects 239 motion ticks")
for tick = 1, compact_entry.duration_vblanks + EntryProfiles.setup_vblanks do
    assert(not MatrixSession.traversal_view(handoff_state).ic_visible, "IC stays hidden until the ROM node arrival")
    assert(MatrixSession.traversal_view(handoff_state).display_black == (tick <= 54),
           "jack-in stays black for exactly the 54 setup VBlanks (rom_r0 2..55)")
    MatrixNodeAction.input(screen, 0, context)
end
local final_view = MatrixSession.traversal_view(handoff_state)
local final_source_frame = compact_entry.frames[#compact_entry.frames]
assert(not screen.world_entry_pending and handoff_state.world_entry.phase == "settled" and
       handoff_state.world_entry.sequence_vblanks == compact_entry.duration_vblanks and
       MatrixSession.current_node_analysis_level(handoff_state) == E.MatrixNodeKnowledge.UNKNOWN and
       final_view.ic_visible and final_view.palette_theme == 0 and
       final_view.ice_label == " Ice Unknown  " and
       final_view.world_entry_published_frame == final_source_frame.index,
       "0x54662 handoff follows the completed ROM entry stream")
assert_entry_fields(final_view, final_source_frame, "handoff final")
-- A link commit retains the raw 79-tick setup alongside the captured display timeline.
assert(MatrixSession.select_node_action(handoff_state, "leave_node"), "hop opens link select")
MatrixNodeAction.input(screen, E.Pad.A, context)
assert(screen.world_entry_pending and handoff_state.world_entry.phase == "setup", "link commit starts hop entry")
for tick = 1, EntryProfiles.hop_service_vblanks + EntryProfiles.setup_vblanks do
    local view = MatrixSession.traversal_view(handoff_state)
    assert(view.display_black == (tick >= 37 and tick <= 73) and view.world_entry_setup_vblanks == math.max(0, tick - 19),
           "GPGX hop holds map through 36 and black through 73 at tick " .. tick)
    MatrixNodeAction.input(screen, 0, context)
end
assert(handoff_state.world_entry.phase == "motion", "hop setup ends after 79 VBlanks")

context.game.party = function()
    return { [0] = { attributes = { quickness = 6, intelligence = 6 }, skills = { computer = 6 } } }
end
context.game.active_slot = function() return 0 end
context.game.roll_successes = function() return 6 end
local cleared_started, cleared_state = MatrixSession.begin(0, false, 0, nil, true, 4)
assert(cleared_started, "cleared CPU arrival fixture starts at SAN")
cleared_state.nodes[4].ic_condition = 0
local cleared_screen = MatrixNodeAction.new({ matrix_state = cleared_state, traversal_view = true })
MatrixNodeAction.enter(cleared_screen, context)
while cleared_screen.world_entry_pending do MatrixNodeAction.input(cleared_screen, 0, context) end
while cleared_screen.arrival_view_frames do MatrixNodeAction.input(cleared_screen, 0, context) end
MatrixNodeAction.input(cleared_screen, E.Pad.A, context)
assert(cleared_state.phase == "link_select", "SAN opens its system link through pad input")
MatrixNodeAction.input(cleared_screen, E.Pad.C, context)
while cleared_screen.world_entry_pending do MatrixNodeAction.input(cleared_screen, 0, context) end
local hop_tail = EntryProfiles.hop_timeline
assert(cleared_state.current_node == 4 and not MatrixSession.current_node_has_live_ic(cleared_state) and
       cleared_screen.arrival_view_frames == hop_tail.dive_frames + hop_tail.wipe_frames,
       "pad travel to cleared CPU starts the no-IC dive and wipe")
for _ = 1, hop_tail.dive_frames do MatrixNodeAction.input(cleared_screen, 0, context) end
assert(cleared_screen.matrix_traversal_view and cleared_screen.matrix_traversal_view.display_black and
       cleared_screen.matrix_traversal_view.persona_pose == E.MatrixPersonaPose.DIVE,
       "cleared-node arrival redraws its wipe after the full dive")
for _ = 1, hop_tail.wipe_frames - 1 do MatrixNodeAction.input(cleared_screen, 0, context) end
assert(cleared_screen.matrix_traversal_view and cleared_screen.matrix_traversal_view.display_black,
       "cleared-node arrival keeps its final ROM wipe frame visible")
MatrixNodeAction.input(cleared_screen, 0, context)
assert(not cleared_screen.matrix_traversal_view and #cleared_screen.labels > 0,
       "cleared-node menu appears after the ROM arrival wipe")

print("matrix_node_approach_logic_tests: 5 IC routes follow ROM sprite frames; node entry reaches 0x54662")
