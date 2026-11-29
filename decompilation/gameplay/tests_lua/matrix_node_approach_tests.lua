package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path

local E = require("enums")
local Approach = require("data.matrix_node_approach")
local MatrixSystems = require("data.matrix_systems")

local rom_path = os.getenv("SRX_MATRIX_ROM") or "Shadow Run (U) [!].bin"
local rom_file = assert(io.open(rom_path, "rb"), "cannot open US ROM: " .. rom_path)
local rom = rom_file:read("*a")
rom_file:close()

local function byte_at(address)
    local value = rom:byte(address + 1)
    assert(value ~= nil, string.format("ROM address 0x%X is outside the image", address))
    return value
end

local function u16_at(address)
    return string.unpack(">I2", rom, address + 1)
end

local function u32_at(address)
    return string.unpack(">I4", rom, address + 1)
end

local function s16_at(address)
    local value = u16_at(address)
    return value >= 0x8000 and value - 0x10000 or value
end

local function assert_raw(address, bytes, label)
    assert(type(bytes) == "table", label .. " has no encoded ROM bytes")
    for index, expected in ipairs(bytes) do
        local actual = byte_at(address + index - 1)
        assert(actual == expected,
            string.format("%s byte %d at ROM 0x%X: Lua=%02X ROM=%02X",
                label, index, address + index - 1, expected, actual))
    end
end

-- ROM 0x19B40 indexes two bytes per node IC combo in the table at 0xE31A7.
assert_raw(Approach.selector_table_address, Approach.selector_table_bytes,
    "selector table")
for combo_id = 0, 0x1A do
    local combo = assert(Approach.ic_combos[combo_id],
        string.format("missing IC combo 0x%02X", combo_id))
    assert(combo.rom_address == Approach.selector_table_address + combo_id * 2)
    assert_raw(combo.rom_address, combo.bytes,
        string.format("IC combo 0x%02X selector", combo_id))
    assert(combo.bytes[1] == combo.normal_mode and combo.bytes[2] == combo.alternate_mode,
        string.format("IC combo 0x%02X decoded selectors", combo_id))
end

-- 0x1A908 takes the selected mode's six-byte cadence/count/list descriptor.
assert_raw(Approach.mode_pointer_table_address, Approach.mode_pointer_table_bytes,
    "effect-mode pointer table")
for mode_id = 0, 8 do
    local mode = assert(Approach.effect_modes[mode_id],
        string.format("missing effect mode 0x%02X", mode_id))
    local pointer_entry = Approach.mode_pointer_table_address + mode_id * 4
    assert(u32_at(pointer_entry) == mode.descriptor_address,
        string.format("effect mode 0x%02X descriptor pointer", mode_id))
    assert_raw(pointer_entry, mode.pointer_entry_bytes,
        string.format("effect mode 0x%02X pointer bytes", mode_id))
    assert_raw(mode.descriptor_address, mode.descriptor_bytes,
        string.format("effect mode 0x%02X descriptor", mode_id))
    assert(mode.cadence == byte_at(mode.descriptor_address) and
           mode.frame_count == byte_at(mode.descriptor_address + 1),
           string.format("effect mode 0x%02X cadence/frame count", mode_id))
    assert(u32_at(mode.descriptor_address + 2) == mode.frame_pointer_table_address,
        string.format("effect mode 0x%02X sprite-list pointer", mode_id))
    assert_raw(mode.frame_pointer_table_address, mode.frame_pointer_bytes,
        string.format("effect mode 0x%02X frame-pointer list", mode_id))
    assert(#mode.frames == mode.frame_count,
        string.format("effect mode 0x%02X table frame count", mode_id))

    for frame_index, frame in ipairs(mode.frames) do
        local pointer_entry_address = mode.frame_pointer_table_address + (frame_index - 1) * 4
        assert(frame.pointer_entry_address == pointer_entry_address)
        assert_raw(pointer_entry_address, frame.pointer_entry_bytes,
            string.format("mode 0x%02X frame %d pointer", mode_id, frame_index))
        assert(u32_at(pointer_entry_address) == frame.address,
            string.format("mode 0x%02X frame %d address", mode_id, frame_index))
        assert_raw(frame.address, frame.header_bytes,
            string.format("mode 0x%02X frame %d header", mode_id, frame_index))

        local sprite_address = frame.sprite_list_address
        for record_index, record in ipairs(frame.sprite_records) do
            assert(record.address == sprite_address)
            assert_raw(record.address, record.bytes,
                string.format("mode 0x%02X frame %d sprite %d",
                    mode_id, frame_index, record_index))
            assert(record.x_offset == s16_at(record.address) and
                   record.y_offset == s16_at(record.address + 2),
                   string.format("mode 0x%02X frame %d sprite offsets",
                       mode_id, frame_index))
            assert(record.sprite_byte == (u16_at(record.address + 4) & 0xFF) and
                   record.pattern_offset == u16_at(record.address + 6),
                   string.format("mode 0x%02X frame %d sprite pattern fields",
                       mode_id, frame_index))
            sprite_address = sprite_address + 8
        end
        assert(frame.terminator_address == sprite_address)
        assert(u16_at(frame.terminator_address) == 0x8000,
            string.format("mode 0x%02X frame %d source terminator", mode_id, frame_index))
        assert_raw(frame.terminator_address, frame.terminator_bytes,
            string.format("mode 0x%02X frame %d terminator", mode_id, frame_index))
    end
end

local default = Approach.default_selector
assert_raw(default.rom_address, default.bytes, "negative-selector default descriptor")
assert(default.cadence == byte_at(default.rom_address) and
       default.frame_count == byte_at(default.rom_address + 1) and
       default.frame_pointer_table_address == u32_at(default.rom_address + 2),
       "negative-selector default descriptor fields")

-- QA route: System 2/node 2 has function_id 2, so 0x267C8 uses stream 0x14C186.
local qa = Approach.qa_compact_entry
local node = assert(MatrixSystems[qa.system_id].nodes[qa.node_index],
    "QA system/node absent from ROM-derived catalog")
assert(node.function_id == qa.world_model_id and
       qa.world_model_id == E.MatrixWorldModelId.MODEL_02,
       "QA System 2/node 2 selects the compact world-model route")
local qa_ic = assert(Approach.ic_combos[node.ic_combo_id],
    "QA node IC combo absent from selector map")
assert(qa_ic.normal_mode == E.MatrixWorldEffectMode.MODE_06,
    "QA node IC combo selects effect mode 6")

local frame_header = byte_at(qa.stream_address)
local expected_frames = frame_header + 1 -- 0x267EC and the DBF at 0x268E0.
assert(expected_frames == qa.rendered_frame_count)
local command_cursor = qa.stream_address + 1
local delay_cursor = qa.delay_address
local rendered_frames, camera_commands = 0, 0
local delays = {}
local elapsed_vblanks = 0
local camera_x, camera_y = 0x11E, 0xE4
local horizontal_samples, vertical_samples = 0, 0
local previous_horizontal_samples, previous_vertical_samples = 0, 0
assert(#qa.frames == expected_frames, "compact entry frame-state count")
while rendered_frames < expected_frames do
    local first = byte_at(command_cursor)
    if first >= 0x80 then
        camera_commands = camera_commands + 1 -- 0x26814 consumes one correction byte.
        camera_x = camera_x - ((first >> 4) & 0x07)
        camera_y = camera_y - (first & 0x07)
        command_cursor = command_cursor + 1
        elapsed_vblanks = elapsed_vblanks + 1 -- 0x26838 resumes with D5=0.
    else
        local second = byte_at(command_cursor + 1)
        horizontal_samples = horizontal_samples + (first >> 4)
        command_cursor = command_cursor + 2
        if second == 0 then
            local delay = byte_at(delay_cursor) -- 0x2684A consumes this delay.
            delays[#delays + 1] = delay
            delay_cursor = delay_cursor + 1
            elapsed_vblanks = elapsed_vblanks + delay + 1
        else
            elapsed_vblanks = elapsed_vblanks + 3 -- 0x267F0 + 0x2685E.
            vertical_samples = vertical_samples + (second & 0x0F)
            rendered_frames = rendered_frames + 1
            local frame = assert(qa.frames[rendered_frames],
                "decoded compact frame " .. rendered_frames)
            assert(frame.index == rendered_frames and
                   frame.vblank == elapsed_vblanks and
                   frame.camera_x == camera_x and frame.camera_y == camera_y and
                   frame.screen_x == camera_x - 0x80 and
                   frame.screen_y == camera_y - 0x80 and
                   frame.horizontal_samples == horizontal_samples and
                   frame.vertical_samples == vertical_samples and
                   frame.scale_step_x ==
                       horizontal_samples - previous_horizontal_samples and
                   frame.scale_step_y ==
                       vertical_samples - previous_vertical_samples,
                   "ROM compact frame-state values at frame " .. rendered_frames)
            previous_horizontal_samples = horizontal_samples
            previous_vertical_samples = vertical_samples
        end
    end
end

assert(command_cursor == qa.stream_end_address, "compact entry command-stream end")
assert_raw(qa.stream_address, qa.stream_bytes, "compact entry command stream")
assert_raw(qa.delay_address, qa.delay_bytes, "compact entry delay table")
assert(rendered_frames == 56 and camera_commands == 11,
    "compact route renders 56 states and uses 11 camera corrections")
assert(#delays == #qa.delay_values, "compact route delay count")
local extra_waits = 0
for index, delay in ipairs(delays) do
    assert(delay == qa.delay_values[index], "compact route delay value " .. index)
    extra_waits = extra_waits + delay + 1 -- delay DBF plus its final VBlank.
end
local duration_vblanks = rendered_frames * 3 + camera_commands + extra_waits
assert(duration_vblanks == 239 and duration_vblanks == qa.duration_vblanks,
    "QA System 2/node 2 compact approach lasts exactly 239 VBlanks")
assert(elapsed_vblanks == duration_vblanks and
       qa.frames[#qa.frames].camera_x == 0x10C and
       qa.frames[#qa.frames].camera_y == 0x0CF and
       qa.frames[#qa.frames].horizontal_samples == 84 and
       qa.frames[#qa.frames].vertical_samples == 410,
       "compact entry ends on ROM camera and resampler inputs")

print("matrix_node_approach_tests: 27 selectors, 9 modes, QA entry 239 VBlanks passed")
