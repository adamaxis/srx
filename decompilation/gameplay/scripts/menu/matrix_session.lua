-- Matrix session state is Lua-owned. The source map and node records are
-- imported offline from the ROM into data/matrix_systems.lua.
local Systems = require("data.matrix_systems")
local E = require("enums")
local MatrixText = require("menu.rules.matrix_text")
local RunRegistry = require("run_registry")
local Rules = require("menu.rules.matrix")
local Movement = require("menu.rules.matrix_move")
local FILE_CLASSES = require("data.matrix_file_classes")
local HUD = require("data.matrix_hud_labels")
local NODE_MENU = require("data.matrix_node_menu")
local WORLD_EFFECT_MODES = require("data.matrix_world_effect_modes")
local NODE_APPROACH = require("data.matrix_node_approach")
local WORLD_EFFECT_REACTION_DELTAS = WORLD_EFFECT_MODES.reaction_deltas
local WORLD_ENTRY = require("data.matrix_entry_profiles")

local M = { active = nil }
local world_effect_animation

local function source_links(source)
    local links = {}
    for index, target in ipairs(source or {}) do
        links[index - 1] = target
    end
    return links
end

local function typed_node(source)
    if not source then return nil end
    local file_class = FILE_CLASSES[source.file_class_id]
    if file_class then file_class = file_class:match("^%s*(.-)%s*$") end
    return {
        function_id = source.function_id,
        fn = source.function_id,
        file_class_id = source.file_class_id,
        file_class = file_class,
        -- Keep imported class identity for topology, while the action rules
        -- use this resolved display category for objective matching.
        class = source.file_class_id,
        x = source.x,
        y = source.y,
        colour = source.security_color,
        security = source.security,
        links = source_links(source.links),
        ic_condition = source.ic_condition,
        ic_reaction = source.ic_reaction,
        ic_rating = source.ic_rating,
        ic_rating2 = source.ic_rating2,
        ic_code = source.ic_combo_id,
    }
end

local matrix_security_colors = {
    [0] = "unvisited", "blue", "green", "orange", "red",
}
local valid_matrix_security_colors = {
    unvisited = true, blue = true, green = true, orange = true, red = true,
}

local function new_cell_grid()
    local rows = {}
    for y = 0, Rules.H - 1 do rows[y] = {} end
    return rows
end

local function new_map_cell_knowledge()
    return {
        analysis_level = 0,
        security_color = "unvisited",
        revealed = false,
    }
end

local function map_cell_knowledge(map_knowledge, x, y)
    local row = map_knowledge.cells[y]
    if type(row) ~= "table" then
        row = {}
        map_knowledge.cells[y] = row
    end
    local facts = row[x]
    if type(facts) ~= "table" then
        facts = new_map_cell_knowledge()
        row[x] = facts
    end
    return facts
end

local function ensure_state_map_knowledge(state)
    if type(state.map_knowledge) ~= "table" then
        state.map_knowledge = {
            system_id = state.system_id,
            cells = new_cell_grid(),
        }
    end
    return state.map_knowledge
end

local function copy_map_knowledge(system_id, source)
    local knowledge = { system_id = system_id, cells = new_cell_grid() }
    if type(source) ~= "table" or source.system_id ~= system_id or
       type(source.cells) ~= "table" then
        return knowledge
    end
    -- 0x53290 clears the 14x10 discovery grid on a system change. Keep each
    -- cell as named facts across same-system entry.
    for y = 0, Rules.H - 1 do
        local source_row = source.cells[y]
        if type(source_row) == "table" then
            for x = 0, Rules.W - 1 do
                local source_facts = source_row[x]
                if type(source_facts) == "table" then
                    local facts = new_map_cell_knowledge()
                    local level = source_facts.analysis_level
                    if type(level) == "number" and level % 1 == 0 and
                       level >= 0 and level <= 7 then
                        facts.analysis_level = level
                    end
                    if valid_matrix_security_colors[
                        source_facts.security_color] then
                        facts.security_color = source_facts.security_color
                    end
                    facts.revealed = source_facts.revealed == true
                    if facts.analysis_level > 0 or facts.revealed or
                       facts.security_color ~= "unvisited" then
                        knowledge.cells[y][x] = facts
                    end
                end
            end
        end
    end
    return knowledge
end

local function copy_map_knowledge_for_host(knowledge)
    if type(knowledge) ~= "table" or
       type(knowledge.system_id) ~= "number" or
       type(knowledge.cells) ~= "table" then
        return nil
    end
    return copy_map_knowledge(knowledge.system_id, knowledge)
end

local function map_from_source(source)
    local rows = {}
    for y = 0, Rules.H - 1 do
        local row = {}
        rows[y] = row
        for x = 0, Rules.W - 1 do
            row[x] = source.map[y * Rules.W + x + 1] or 0
        end
    end
    return rows
end

local function remember_node_security_color(state, node_id)
    local node = state.nodes[node_id]
    if node then
        local knowledge = state.map_knowledge
        if knowledge then
            local facts = map_cell_knowledge(knowledge, node.x, node.y)
            if facts.security_color == "unvisited" then
                facts.security_color =
                    matrix_security_colors[node.colour] or "unvisited"
            end
        end
    end
end

function M.begin(system_id, field_alarm, initial_node_id,
                 initial_node_ic_condition,
                 initial_world_effect_gate_negative,
                 initial_node_analysis_level, initial_map_knowledge,
                 initial_previous_node_id, initial_crashed_ic_nodes)
    local source = Systems[system_id]
    if type(source) ~= "table" then return false end

    local map = map_from_source(source)
    local nodes = {}
    for index, source_node in pairs(source.nodes) do
        local node = typed_node(source_node)
        nodes[index] = node
    end
    local entry_node = nodes[0]
    if not entry_node then return false end
    if initial_node_id ~= nil and
       (type(initial_node_id) ~= "number" or
        initial_node_id % 1 ~= 0 or nodes[initial_node_id] == nil) then
        return false
    end
    if initial_node_ic_condition ~= nil and
       (type(initial_node_ic_condition) ~= "number" or
        initial_node_ic_condition % 1 ~= 0 or
        initial_node_ic_condition < 0 or
        initial_node_ic_condition > 0x7F) then
        return false
    end
    if initial_world_effect_gate_negative ~= nil and
       type(initial_world_effect_gate_negative) ~= "boolean" then
        return false
    end
    if initial_node_analysis_level ~= nil and
       (type(initial_node_analysis_level) ~= "number" or
        initial_node_analysis_level % 1 ~= 0 or
        initial_node_analysis_level < 0 or
        initial_node_analysis_level > 4) then
        return false
    end
    if initial_previous_node_id ~= nil and
       (type(initial_previous_node_id) ~= "number" or
        initial_previous_node_id % 1 ~= 0 or
        nodes[initial_previous_node_id] == nil) then
        return false
    end
    local selected_node_id = initial_node_id or 0
    local selected_node = nodes[selected_node_id]
    local map_knowledge = copy_map_knowledge(
        system_id, initial_map_knowledge)
    if initial_node_ic_condition ~= nil then
        selected_node.ic_condition = initial_node_ic_condition
    end
    -- FF1100 +0x0F keeps a crashed node's IC condition at 0 for the rest of
    -- the system session (0x1AE84 then hands that node to 0x54662).
    if type(initial_crashed_ic_nodes) == "table" then
        for _, index in ipairs(initial_crashed_ic_nodes) do
            if nodes[index] then nodes[index].ic_condition = 0 end
        end
    end

    local state = {
        system_id = system_id,
        map = map,
        nodes = nodes,
        current_node = selected_node_id,
        -- FFF0D4 selects one of the five loaded Matrix program slots. The
        -- world service moves this cursor horizontally before the A/B/C
        -- program action service runs.
        selected_program_slot = 0,
        previous_node = initial_previous_node_id or -1,
        link_cursor = 0,
        phase = "node",
        -- ROM 0x1817E clears FFF0B7 before entering the Matrix loop. This
        -- byte is the signed attack/balanced/defense mode consumed by the
        -- Matrix pool rules, so a newly opened system starts balanced.
        mode = E.MatrixModeResult.BALANCED,
        alert = Rules.initial_alert(field_alarm),
        attempts = 0,
        overload_armed = true,
        -- 0x19B40 tests the sign of FFDF84 independently from FFF0A0.
        -- Traversal entry receives the value cleared by 0x174E4; direct
        -- Matrix entry can supply the current host world fact.
        world_effect_gate_negative =
            initial_world_effect_gate_negative == true,
        -- Discovery is an authoritative per-cell model. Reveal state,
        -- analysis knowledge, and remembered security color stay independent.
        map_knowledge = map_knowledge,
    }
    -- A test or recovered caller may provide an explicit current-node seed.
    if initial_node_analysis_level ~= nil then map_cell_knowledge(map_knowledge, selected_node.x, selected_node.y).analysis_level = initial_node_analysis_level elseif M.current_node_analysis_level(state) == E.MatrixNodeKnowledge.UNKNOWN then M.reveal_node_without_ic(state) end
    Rules.reveal(map, map_knowledge.cells,
                 selected_node.x, selected_node.y)
    remember_node_security_color(state, selected_node_id)
    M.active = state
    return true, state
end

-- [C] ROM 0xE034 starts each system visit outside the active run; 0xE110
-- activates only the assigned system when its completion has not been recorded.
function M.activate_run_for_system(system_id, run)
    if type(system_id) ~= "number" or system_id % 1 ~= 0 or
       system_id < 0 or system_id > 24 or type(run) ~= "table" or
       type(run.target_system_id) ~= "number" or
       run.target_system_id % 1 ~= 0 or run.target_system_id < 0 or
       run.target_system_id > 24 then
        return false
    end

    -- [C] ROM 0xE110 activates a run only in its assigned system and only
    -- before its completion has been recorded.
    local next_status = system_id == run.target_system_id and
                        not run.completion_recorded and
                            E.MatrixRunStatus.ACTIVE or
                        E.MatrixRunStatus.INACTIVE
    if run.status == next_status then return false end
    run.status = next_status
    return true
end

-- The accepted run offer owns named objective facts in the Lua save state.
-- The host supplies field/world facts; this projection keeps one gameplay
-- state while node rules update a temporary typed view.
function M.world_state(game)
    local world = game.matrix_world_state()
    local run = RunRegistry.active_matrix_run_state()
    if run ~= nil then world.run = run end
    return world
end

-- Persist named per-cell discovery facts across Matrix sessions. Packed source
-- storage is decoded at import and does not become gameplay state.
function M.commit_map_knowledge(game, state)
    state = state or M.active
    if type(state) ~= "table" or
       type(state.map_knowledge) ~= "table" or
       type(game) ~= "table" or
       type(game.commit_matrix_world_state) ~= "function" then
        return false
    end
    local knowledge = copy_map_knowledge_for_host(state.map_knowledge)
    if not knowledge then return false end
    game.commit_matrix_world_state({
        map_knowledge = knowledge,
    })
    return true
end

function M.commit_world_state(game, world)
    if world.run ~= nil and
       RunRegistry.active_matrix_run_state() ~= nil then
        assert(RunRegistry.commit_active_matrix_run_state(world.run),
            "active Matrix objective state failed validation")
        world.run = nil
    end
    game.commit_matrix_world_state(world)
end

function M.is_online(state)
    return state ~= nil or M.active ~= nil
end

function M.current_state()
    return M.active
end

function M.system_id(state)
    state = state or M.active
    return state and state.system_id or nil
end

function M.current_node(state)
    state = state or M.active
    if not state then return nil end
    return state.nodes[state.current_node]
end

function M.current_node_has_live_ic(state)
    return Rules.has_live_ic(M.current_node(state))
end

function M.alert(state)
    state = state or M.active
    return state and state.alert or Rules.NONE
end

function M.previous_node(state)
    state = state or M.active
    return state and state.previous_node or -1
end

function M.retreat(state)
    state = state or M.active
    if not state or state.phase ~= "node" or state.previous_node < 0 then
        return false
    end
    state.current_node, state.previous_node = state.previous_node,
                                              state.current_node
    local node = state.nodes[state.current_node]
    Rules.reveal(state.map, state.map_knowledge.cells, node.x, node.y)
    remember_node_security_color(state, state.current_node)
    state.phase = "node"
    state.pending_action = nil
    return true
end

-- Project the coordinate grid into the presenter's row-major draw list.
-- Discovery stays semantic; only this view model contains tile selections.
function M.map_visual_cells(state)
    state = state or M.active
    if not state then return {} end
    local cells = {}
    for y = 0, Rules.H - 1 do
        for x = 0, Rules.W - 1 do
            local facts = state.map_knowledge.cells[y][x]
            local known = facts ~= nil and facts.revealed == true
            local kind = known and state.map[y][x] or 0
            local security_color = known and facts.security_color or
                                   "unvisited"
            local palette_word, tile_family =
                Rules.cell_style(security_color)
            local tile_table = tile_family == "warm" and
                               Rules.TILE_B or Rules.TILE_A
            local source_tiles = tile_table[kind] or tile_table[0]
            local words = {}
            for tile = 1, 4 do
                words[tile] = palette_word | source_tiles[tile]
            end
            cells[y * Rules.W + x + 1] = { tiles = words }
        end
    end
    return cells
end

function M.map_labels()
    local labels = {}
    for index, label in ipairs(Rules.MAP_LABELS) do
        labels[index] = label
    end
    return labels
end

local NODE_NAMES = {
    [0] = { "System Access", "Node" }, { "CPU" },
    { "Sub-Processor", "Unit" }, { "I/O Port" },
    { "Datastore" }, { "Slave", "Module" },
}
local NODE_FUNCTION_LABELS = HUD.node_functions

function M.set_current_node_analysis_level(state, level)
    if type(state) ~= "table" or type(level) ~= "number" or
       level % 1 ~= 0 or level < 0 or level > 4 then
        return false
    end
    local node = M.current_node(state)
    if not node then return false end
    local map_knowledge = ensure_state_map_knowledge(state)
    map_cell_knowledge(map_knowledge, node.x, node.y).analysis_level = level
    if node.function_id == 1 then
        -- ROM 0x54676 calls 0x532A8 when the selected node is the CPU, which
        -- reveals every Matrix map cell.
        for y = 0, Rules.H - 1 do
            for x = 0, Rules.W - 1 do
                map_cell_knowledge(map_knowledge, x, y).revealed = true
            end
        end
    end
    return true
end

-- ROM 0x19D50 merges Analyze's result into the node's analysis level instead
-- of replacing the level that node entry published at 0x54662.
function M.merge_current_node_analysis_level(state, level)
    if type(state) ~= "table" or type(level) ~= "number" or
       level % 1 ~= 0 or level < 0 or level > 4 then
        return false
    end
    local node = M.current_node(state)
    if not node then return false end
    local map_knowledge = ensure_state_map_knowledge(state)
    local facts = map_cell_knowledge(map_knowledge, node.x, node.y)
    facts.analysis_level = facts.analysis_level | level
    return true
end

function M.current_node_analysis_level(state)
    state = state or M.active
    local node = M.current_node(state)
    if not node or type(state.map_knowledge) ~= "table" or
       type(state.map_knowledge.cells) ~= "table" then
        return 0
    end
    local row = state.map_knowledge.cells[node.y]
    local facts = row and row[node.x]
    return facts and facts.analysis_level or 0
end

function M.current_node_discovered(state)
    return M.current_node_analysis_level(state) > 0
end; function M.reveal_node_without_ic(state, game) if M.current_node_has_live_ic(state) then return false end; if not M.set_current_node_analysis_level(state, E.MatrixNodeKnowledge.FULL) then return false end; if game then M.commit_map_knowledge(game, state) end; return true end

function M.begin_world_entry(state, world_effect_gate_negative, is_hop)
    if type(state) ~= "table" or state.phase ~= "node" then
        return false
    end
    if world_effect_gate_negative ~= nil and
       type(world_effect_gate_negative) ~= "boolean" then
        return false
    end
    if world_effect_gate_negative ~= nil then
        state.world_effect_gate_negative = world_effect_gate_negative
    end
    local node = M.current_node(state)
    if not node then return false end
    -- ROM 0x2679E selects the short stream only when the selected node's
    -- first FF1100 byte is zero; every nonzero node uses the compact stream.
    local profile_id = node.function_id == 0 and "primary" or "compact"
    local profile = WORLD_ENTRY[profile_id]
    if type(profile) ~= "table" then return false end
    local source_frames = profile_id == "compact" and
        NODE_APPROACH.qa_compact_entry.frames or nil
    local first_source_frame = source_frames and source_frames[1] or nil
    state.world_entry = {
        profile_id = profile_id,
        phase = "setup",
        -- A hop starts negative: it counts through the post-commit service.
        setup_vblanks = is_hop and -WORLD_ENTRY.hop_service_vblanks or 0,
        sequence_vblanks = 0,
        published_frame = 0,
        source_frames = source_frames,
        camera_x = first_source_frame and first_source_frame.camera_x or 0,
        camera_y = first_source_frame and first_source_frame.camera_y or 0,
        screen_x = first_source_frame and first_source_frame.screen_x or 0,
        screen_y = first_source_frame and first_source_frame.screen_y or 0,
        horizontal_samples = 0,
        vertical_samples = 0,
        scale_step_x = 0,
        scale_step_y = 0,
    }
    -- Capture the effect mode (0x1ADE6) now; 0x54662 raises the rank later.
    state.world_effect_animation = nil
    world_effect_animation(state, node, M.current_node_discovered(state))
    state.analyze_runner_idle = false
    return true
end

function M.advance_world_entry(state)
    if type(state) ~= "table" or type(state.world_entry) ~= "table" then
        return false
    end
    local entry = state.world_entry
    local profile = WORLD_ENTRY[entry.profile_id]
    if type(profile) ~= "table" or entry.phase == "settled" then
        return false
    end
    if entry.phase == "setup" then
        entry.setup_vblanks = entry.setup_vblanks + 1
        if entry.setup_vblanks >= WORLD_ENTRY.setup_vblanks then
            entry.setup_vblanks = WORLD_ENTRY.setup_vblanks
            entry.phase = "motion"
        end
        return true
    end

    entry.sequence_vblanks = math.min(
        profile.duration_vblanks, entry.sequence_vblanks + 1)
    if type(entry.source_frames) == "table" then
        while entry.published_frame < #entry.source_frames and
              entry.source_frames[entry.published_frame + 1].vblank <=
                  entry.sequence_vblanks do
            entry.published_frame = entry.published_frame + 1
            local source_frame = entry.source_frames[entry.published_frame]
            entry.camera_x = source_frame.camera_x
            entry.camera_y = source_frame.camera_y
            -- 0x268E6 places the first local-(0,0) packet at camera minus
            -- the Genesis 128-pixel SAT bias. Scale-step values are the
            -- frame's increments to FFE1A2/FFE1A4, not output pixel sizes.
            entry.screen_x = source_frame.screen_x
            entry.screen_y = source_frame.screen_y
            entry.horizontal_samples = source_frame.horizontal_samples
            entry.vertical_samples = source_frame.vertical_samples
            entry.scale_step_x = source_frame.scale_step_x
            entry.scale_step_y = source_frame.scale_step_y
        end
    else
        while entry.published_frame < #profile.published_at_vblank and
              profile.published_at_vblank[entry.published_frame + 1] <=
                  entry.sequence_vblanks do
            entry.published_frame = entry.published_frame + 1
        end
    end
    if entry.sequence_vblanks >= profile.duration_vblanks then
        entry.phase = "settled"
        entry.published_frame = #profile.published_at_vblank
    end
    return true
end

local function model_canvas_for_entry(state, entry)
    local node = M.current_node(state)
    local profile = entry and WORLD_ENTRY[entry.profile_id]
    if not node or not profile or node.function_id ~= profile.model_id or
       node.colour ~= profile.palette_theme or
       type(profile.projection_samples) ~= "table" then
        return nil
    end

    local samples = profile.projection_samples
    local elapsed = entry.sequence_vblanks or 0
    if elapsed < samples[1].vblank then return nil end
    local before, after = samples[#samples], samples[#samples]
    for index = 2, #samples do
        if elapsed <= samples[index].vblank then
            before, after = samples[index - 1], samples[index]
            break
        end
    end
    local span = after.vblank - before.vblank
    local amount = span > 0 and
                   (elapsed - before.vblank) / span or 0
    local function interpolate(key)
        local value = before[key] + (after[key] - before[key]) * amount
        return math.floor(value + 0.5)
    end
    local x, y = interpolate("x"), interpolate("y")
    local width, height = interpolate("width"), interpolate("height")
    local source = profile.source_green_bounds
    if width <= 0 or height <= 0 or not source then return nil end

    -- Convert the independently measured green-pixel extent into the named
    -- source image canvas. The source bounds are counted from the extracted
    -- 96x80 model; the host still draws that image directly with nearest
    -- neighbor sampling and does not reconstruct Genesis tile output.
    local scale_x = width / source.width
    local scale_y = height / source.height
    local round = function(value) return math.floor(value + 0.5) end
    local canvas = profile.source_canvas or { width = 96, height = 80 }
    return {
        x = x - round(source.x * scale_x),
        y = y - round(source.y * scale_y),
        width = round(canvas.width * scale_x),
        height = round(canvas.height * scale_y),
    }
end

world_effect_animation = function(state, node, node_discovered)
    -- 0x19B40 selects the current node's IC type through E31A7; 0x1A908
    -- installs that mode record, or the 1AA10 fallback for an unseen node.
    -- The ROM stores this selection in FFE0BC; later alert/rank changes do
    -- not select a new mode until 0x1A908 runs again.
    local mode = Rules.ic_type(
        node, state.alert or Rules.NONE,
        state.world_effect_gate_negative == true, node_discovered)
    local animation = state.world_effect_animation
    if type(animation) ~= "table" then
        local record = mode == Rules.UNSEEN and WORLD_EFFECT_MODES.default or
                       WORLD_EFFECT_MODES[mode]
        animation = {
            mode = mode,
            phase = 0,
            frame_countdown = 0,
            cadence = record and record.cadence or 0,
            phase_count = mode == 0 and 4 or
                          record and record.phase_count or 0,
        }
        state.world_effect_animation = animation
    end
    return animation
end

-- 0x1ADE6 services 0x1AA40 while the world-sequence entry is active. It then
-- enters the blocking 0x54662 node-action loop, which does not service this
-- animation. Count only those sequence frames; keep the action-screen phase
-- fixed until the next world entry.
function M.advance_world_effect_frame(state)
    if type(state) ~= "table" or state.phase ~= "node" or
       type(state.world_entry) ~= "table" or
       state.world_entry.phase ~= "motion" then
        return false
    end
    local node = M.current_node(state)
    if not node then return false end
    local animation = world_effect_animation(
        state, node, M.current_node_discovered(state))
    if animation.cadence <= 0 or animation.phase_count <= 0 then
        return false
    end
    local reaction_delta
    if animation.mode ~= 0 then
        reaction_delta = WORLD_EFFECT_REACTION_DELTAS[node.ic_reaction]
        if type(reaction_delta) ~= "number" then return false end
    end
    -- 0x1AA40 decrements the source byte first. A fresh record starts at zero,
    -- so its first world-sequence service advances phase immediately.
    animation.frame_countdown = (animation.frame_countdown - 1) & 0xFF
    if animation.frame_countdown < 0x80 then return false end
    if animation.mode == 0 then
        -- While the world sequence is active, mode zero uses the special
        -- 0x1AA68 branch: raw cadence, four phases, and a terminal phase 3.
        animation.frame_countdown = animation.cadence
        animation.phase = math.min(animation.phase + 1, 3)
        return true
    end

    local next_countdown = (animation.cadence + reaction_delta) & 0xFF
    if next_countdown >= 0x80 then next_countdown = 0 end
    animation.frame_countdown = next_countdown
    animation.phase = (animation.phase + 1) % animation.phase_count
    return true
end

function M.selected_program_slot(state)
    state = state or M.active
    return state and state.selected_program_slot or 0
end

-- ROM 0x199D6 reads the held C bit first, then A; C assigns attack mode,
-- A assigns balanced mode, and the remaining confirmation path assigns
-- defense mode (B). Preserve the source priority if multiple buttons arrive
-- in the same controller word.
function M.program_mode_from_buttons(events)
    events = type(events) == "number" and events or 0
    if events & E.Pad.C ~= 0 then return E.MatrixModeResult.ATTACK end
    if events & E.Pad.A ~= 0 then return E.MatrixModeResult.BALANCED end
    return E.MatrixModeResult.DEFENSE
end

function M.step_program_slot(state, right, active, slots)
    if type(state) ~= "table" or state.phase ~= "node" then return false end
    local current = state.selected_program_slot or 0
    local phases = {}
    if type(slots) == "table" then
        for slot = 0, 4 do
            phases[slot] = type(slots[slot]) == "table" and
                           (slots[slot].phase or 0) or 0
        end
    end
    local next_slot = (current + (right and 1 or -1)) % 5
    if type(active) == "table" and type(slots) == "table" then
        next_slot = Rules.cycle_slot(current, right and 1 or -1,
                                     active, phases)
        for slot = 0, 4 do
            local visual = slots[slot]
            if type(visual) == "table" and
               phases[slot] ~= visual.phase then
                visual.phase = phases[slot]
            end
        end
    end
    state.selected_program_slot = next_slot
    return true, next_slot ~= current
end

-- ROM 0x1BE82 starts the Analyze success transition. The profile timer is
-- FFE00C=0x3C; 0x1BEBA decrements it before choosing the ring phase. Behavior
-- A begins at paired phase zero and 0x1C3FA advances it to raised phase one
-- after five source calls.
function M.begin_analyze_transition(state, slot, result_state)
    if type(state) ~= "table" or type(slot) ~= "number" or
       slot % 1 ~= 0 or slot < 0 or slot > 4 or
       (result_state ~= 6 and result_state ~= 10) then
        return false
    end
    state.analyze_transition = {
        remaining = 0x3C,
        elapsed = 0,
        ring_phase = 0,
        runner_phase = 0,
        slot = slot,
        result_state = result_state,
    }
    return true
end

function M.advance_analyze_transition(state)
    local transition = type(state) == "table" and
                       state.analyze_transition or nil
    if type(transition) ~= "table" then return false end
    transition.remaining = transition.remaining - 1
    transition.elapsed = transition.elapsed + 1
    if transition.elapsed >= 5 then transition.runner_phase = 1 end
    if transition.remaining < 0 then
        state.analyze_transition = nil
        state.analyze_runner_idle = true
        return true, transition
    end
    -- The source NEG/LSR/AND sequence is a logical shift of the 16-bit
    -- countdown after it has been decremented.
    transition.ring_phase = ((-transition.remaining) >> 1) & 3
    return true
end

function M.program_status_label(status)
    if type(status) ~= "number" or status % 1 ~= 0 then return "" end
    return HUD.program_states[status] or ""
end

-- ROM 0x19788 advances only the first incomplete visual slot. FFF0ED is the
-- six-step footer state; FFF0F2 supplies that slot's delay between steps, and
-- completion publishes FFF0E8 as Ready. The 0x18694 return path seeds the
-- countdown from FFF0F2, while 0x19788 decrements it before advancing status.
function M.advance_program_loading(state, slots)
    if type(state) ~= "table" or type(slots) ~= "table" then
        return false
    end

    local loading = state.program_loading
    if type(loading) ~= "table" then
        local first_pending
        for slot = 0, 4 do
            local visual = slots[slot]
            if type(visual) == "table" and (visual.status or 0) ~= 6 then
                first_pending = visual
                break
            end
        end
        if not first_pending then return false end
        loading = { progress_delay = first_pending.timer or 0 }
        state.program_loading = loading
    end
    loading.progress_delay = (loading.progress_delay or -1) - 1
    if loading.progress_delay >= 0 then return false end

    local selected
    for slot = 0, 4 do
        local visual = slots[slot]
        if type(visual) == "table" and (visual.status or 0) ~= 6 then
            selected = slot
            break
        end
    end
    if selected == nil then
        state.program_loading = nil
        return false
    end

    local visual = slots[selected]
    visual.status = (visual.status or 0) + 1
    loading.progress_delay = visual.timer or 0
    if visual.status >= 6 then
        visual.status = 6
        visual.phase = 1
        local pending = false
        for slot = 0, 4 do
            local other = slots[slot]
            if type(other) == "table" and (other.status or 0) ~= 6 then
                pending = true
                break
            end
        end
        if not pending then state.program_loading = nil end
    end
    return true
end

function M.file_class_name(class_id)
    local label = FILE_CLASSES[class_id]
    if label == nil then return nil end
    -- These strings are padded to fixed ROM cells for direct rendering. Run
    -- Info places the same source label in a host message, so discard only
    -- the cell padding while preserving the authored spelling.
    return label:match("^%s*(.-)%s*$")
end
local ACTIONS = {
    [0] = { { id = "enter_system", label = "Enter System" } },
    [1] = {
        { id = "go_to_node", label = "Go To Node" },
        { id = "cancel_alert", label = "Cancel Alert" },
        { id = "crash_system", label = "Crash System" },
    },
    [2] = { { id = "leave_node", label = "Leave Node" } },
    [3] = {
        { id = "leave_node", label = "Leave Node" },
        { id = "lockout", label = "Lockout" },
    },
    [4] = {
        { id = "leave_node", label = "Leave Node" },
        { id = "transfer_data", label = "Transfer Data" },
        { id = "erase", label = "Erase" },
    },
    [5] = {
        { id = "leave_node", label = "Leave Node" },
        { id = "turn_off_node", label = "Turn Off Node" },
    },
}

function M.node_actions(state)
    local node = M.current_node(state)
    return node and ACTIONS[node.function_id] or {}
end

function M.node_name(state, node_id)
    state = state or M.active
    local node = state and state.nodes[node_id]
    if not node then return "Unknown Node" end
    return table.concat(NODE_NAMES[node.function_id] or { "Unknown Node" }, " ")
end

function M.node_summary(state)
    local status = M.node_status(state)
    if not status then return "" end
    return status.file_class_label .. "|" .. status.alert_band_label ..
           tostring(status.action_difficulty)
end

function M.node_status(state)
    local node = M.current_node(state)
    if not node then return nil end
    local analysis_level = M.current_node_analysis_level(state)
    -- ROM 0x546F2 keeps function values 0 and 1, then subtracts one from
    -- values 2..5 before indexing the five 0x38-byte layout records at
    -- 0x166330. The same +5 color byte selects the 0x166448 palette table.
    local background_profile = node.function_id < 2 and node.function_id or
                               node.function_id - 1
    return {
        analysis_level = analysis_level,
        file_class_label = analysis_level >= 3 and
                           (FILE_CLASSES[node.file_class_id] or "") or "",
        alert_band_label = HUD.security_bands[
            analysis_level > 0 and node.colour or 0] or HUD.security_bands[0],
        action_difficulty = analysis_level >= 2 and node.security or -1,
        background_profile = background_profile,
        palette_theme = node.colour,
        -- ROM 0x17858 indexes the E2EDA records with the current node's first
        -- FF1100 byte, exposed by the Lua topology as function_id.
        world_model_id = node.function_id,
        -- 0x54802 draws the whole 0x1664D8 stream (title plus options);
        -- 0x54816 adds the divider and 0x549F6 colours the ALERT footer.
        menu_rows = NODE_MENU.streams[node.function_id] or {},
        divider_text = NODE_MENU.divider,
        alert_footer_color = M.alert_footer_color(state),
    }
end

function M.alert_footer_color(state)
    local alert = state and state.alert or Rules.NONE
    if alert < 0 then return E.MatrixAlertFooterColor.NO_ALERT end
    if alert == 0 then return E.MatrixAlertFooterColor.PASSIVE_ALERT end
    return E.MatrixAlertFooterColor.ACTIVE_ALERT
end

function M.traversal_view(state, active_program_label,
                          active_program_status_label,
                          program_attack_frame)
    local node = M.current_node(state)
    local status = M.node_status(state)
    if not node or not status then return nil end
    local ic_scheduler = state.ic_scheduler or {}
    local ic_action_phase = ic_scheduler.action_phase or
                            E.MatrixIcActionPhase.IDLE
    local ic_action_phase_frame = ic_scheduler.action_phase_frame or 0
    local persona_dump = state.persona_dump
    local persona_dump_phase = persona_dump and persona_dump.phase or
                               E.MatrixIcDumpPhase.NONE
    local persona_dump_frame = persona_dump and persona_dump.frame or 0
    local ic_projectile_x, ic_projectile_y = 0, 0
    if ic_action_phase == E.MatrixIcActionPhase.PROJECTILE then
        local position = E.MatrixIcVisualPosition
        local projectile_frames = E.MatrixIcPhaseFrames.PROJECTILE
        local frame = math.min(ic_action_phase_frame,
                               projectile_frames - 1)
        local travel = position.PROJECTILE_END_Y -
                       position.PROJECTILE_START_Y
        ic_projectile_x = position.PROJECTILE_X
        ic_projectile_y = position.PROJECTILE_START_Y +
                          (travel * frame) // (projectile_frames - 1)
    end
    local effect_animation = world_effect_animation(
        state, node, M.current_node_discovered(state))
    local entry = state.world_entry
    local entry_profile = entry and WORLD_ENTRY[entry.profile_id] or nil
    local entry_phase = entry and entry.phase == "setup" and 0 or
                        entry and entry.phase == "motion" and 1 or 2
    local model_canvas = model_canvas_for_entry(state, entry)
    local effect_mode_frames = NODE_APPROACH.effect_modes[effect_animation.mode]
    local effect_frame = effect_mode_frames and
        effect_mode_frames.frames[effect_animation.phase + 1] or nil
    local attack_frame = program_attack_frame or
                         E.MatrixProgramTiming.INACTIVE_FRAME
    local attack_arm_raised =
        attack_frame >= E.MatrixProgramAnimation.ARM_START_FRAME and
        attack_frame < E.MatrixProgramTiming.RESULT_FRAMES
    local attack_beam_step = E.MatrixProgramAnimation.NO_BEAM
    if attack_frame >= E.MatrixProgramAnimation.BEAM_START_FRAME and
       attack_frame < E.MatrixProgramTiming.RESULT_FRAMES then
        attack_beam_step = math.min(
            (attack_frame - E.MatrixProgramAnimation.BEAM_START_FRAME) //
                E.MatrixProgramAnimation.BEAM_STEP_FRAMES,
            E.MatrixProgramAnimation.BEAM_STEP_COUNT - 1)
    end

    local ice_label, ice_rating_label, ice_rating_column = "", "", 0
    local second_ice_label, second_ice_rating_label = "", ""
    local second_ice_rating_column = 0
    if node.ic_code < 0 then
        ice_label = HUD.ic_visibility[0]
    elseif node.ic_condition <= 0 then
        ice_label = HUD.ic_visibility[2]
    elseif status.analysis_level <= 0 then
        -- 0x17A5E emits "Ice Unknown" until node analysis has discovered IC,
        -- even if another combat path can infer its type.
        ice_label = HUD.ic_visibility[1]
    else
        local combo = Rules.IC_TABLE[node.ic_code]
        local alert = state.alert or Rules.NONE
        local alert_bonus = alert < 0 and 0 or alert == 0 and 1 or 2
        local first_type = combo and combo[1]
        local second_type = combo and combo[2]
        if type(first_type) == "number" and first_type >= 0 and
           first_type <= 8 then
            ice_label = HUD.ic_types[first_type]
            ice_rating_column = HUD.ic_rating_columns[first_type]
            ice_rating_label = status.analysis_level >= 2 and
                tostring(node.ic_rating + alert_bonus) or "?"
        else
            ice_label = HUD.ic_visibility[0]
        end
        if type(second_type) == "number" and second_type >= 0 and
           second_type <= 8 then
            second_ice_label = HUD.ic_types[second_type]
            second_ice_rating_column = HUD.ic_rating_columns[second_type]
            second_ice_rating_label = status.analysis_level >= 2 and
                tostring(node.ic_rating2 + alert_bonus) or "?"
        end
    end

    return {
        world_model_id = status.world_model_id,
        -- ROM 0x19DF2 leaves D0 at zero when 0x17C3C reports no node
        -- analysis. Otherwise it selects the active node's security-color row.
        -- Row zero is the neutral gray model palette at 0xE2D52.
        palette_theme = status.analysis_level > 0 and
                        status.palette_theme or 0,
        world_effect_mode = effect_animation.mode,
        world_effect_phase = effect_animation.phase,
        world_effect_sprite_frame_address = effect_frame and
                                             effect_frame.address or 0,
        world_effect_sprite_list_address = effect_frame and
                                           effect_frame.sprite_list_address or 0,
        world_effect_sprite_record_count = effect_frame and
                                           #effect_frame.sprite_records or 0,
        world_effect_sprite_records = effect_frame and
                                      effect_frame.sprite_records or {},
        ic_action_phase = ic_action_phase,
        ic_action_phase_frame = ic_action_phase_frame,
        ic_projectile_x = ic_projectile_x,
        ic_projectile_y = ic_projectile_y,
        persona_condition = state.persona_condition or 10,
        persona_dump_phase = persona_dump_phase,
        persona_dump_frame = persona_dump_frame,
        action_mode = state.mode or E.MatrixModeResult.BALANCED,
        world_entry_phase = entry_phase,
        display_black = entry ~= nil and entry.phase == "setup" and
            (entry.setup_vblanks or 0) < WORLD_ENTRY.setup_black_vblanks,
        world_entry_setup_vblanks = entry and
                                    math.max(0, entry.setup_vblanks) or 0,
        world_entry_sequence_vblanks = entry and
                                       entry.sequence_vblanks or 0,
        world_entry_sequence_duration = entry_profile and
                                        entry_profile.duration_vblanks or 0,
        world_entry_published_frame = entry and entry.published_frame or 0,
        world_entry_camera_x = entry and entry.camera_x or 0,
        world_entry_camera_y = entry and entry.camera_y or 0,
        world_entry_screen_x = entry and entry.screen_x or 0,
        world_entry_screen_y = entry and entry.screen_y or 0,
        world_entry_horizontal_samples = entry and
                                        entry.horizontal_samples or 0,
        world_entry_vertical_samples = entry and
                                      entry.vertical_samples or 0,
        world_entry_scale_step_x = entry and entry.scale_step_x or 0,
        world_entry_scale_step_y = entry and entry.scale_step_y or 0,
        analyze_effect_phase = state.analyze_transition and
                               state.analyze_transition.ring_phase or -1,
        analyze_runner_phase = state.analyze_transition and
                               state.analyze_transition.runner_phase or
                               state.analyze_runner_idle and 2 or -1,
        model_canvas_x = model_canvas and model_canvas.x or 0,
        model_canvas_y = model_canvas and model_canvas.y or 0,
        model_canvas_width = model_canvas and model_canvas.width or 0,
        model_canvas_height = model_canvas and model_canvas.height or 0,
        analysis_level = status.analysis_level,
        function_label = NODE_FUNCTION_LABELS[node.function_id],
        file_class_label = status.file_class_label,
        alert_band_label = status.alert_band_label,
        action_difficulty = status.action_difficulty,
        action_difficulty_label = status.action_difficulty >= 0 and
                                  tostring(status.action_difficulty) or "",
        ice_label = ice_label,
        ice_rating_label = ice_rating_label,
        ice_rating_column = ice_rating_column,
        second_ice_label = second_ice_label,
        second_ice_rating_label = second_ice_rating_label,
        second_ice_rating_column = second_ice_rating_column,
        alert_label = HUD.alert_states[(state.alert or -1) + 1] or "",
        active_program_label = active_program_label or "",
        active_program_status_label = active_program_status_label or "",
        program_attack_frame = attack_frame,
        program_attack_arm_raised = attack_arm_raised,
        program_attack_beam_step = attack_beam_step,
        program_refresh_stage = state.program_refresh and
            state.program_refresh.stage or E.MatrixProgramRefresh.NONE,
    }
end

function M.node_cursor_text(state)
    if not state then return "" end
    local target
    if state.phase == "link_select" then
        local node = M.current_node(state)
        target = node and node.links and node.links[state.link_cursor]
        return "Link " .. tostring(state.link_cursor + 1) .. "|" ..
               "Destination: " .. M.node_name(state, target)
    end
    if state.phase == "goto" then
        target = state.goto_cursor
        return "Go To Node|Destination: " .. M.node_name(state, target)
    end
    return M.node_summary(state)
end

-- Plane-A name-table address -> screen pixels (64-cell plane at $C000).
local function vram_to_xy(vram)
    local offset = vram - 0xC000
    return (offset % 0x80) // 2 * 8, offset // 0x80 * 8
end

local function split_rows(text)
    local rows = {}
    for row in (text .. "|"):gmatch("(.-)|") do rows[#rows + 1] = row end
    return rows
end

function M.message_id_for_text(text)
    for id, value in pairs(MatrixText.TEXT_BY_ID) do
        if value == text then return id end
    end
    return nil
end

-- Node-window text for a Matrix message id, as {x, y, rows} segments at
-- the ROM addresses in data/matrix_node_menu.lua; nil when unmapped.
function M.message_window_text(message_id, dots)
    local key
    for name, id in pairs(E.MatrixMessageId) do
        if id == message_id then key = name; break end
    end
    local layout = key and NODE_MENU.messages[key]
    if not layout then return nil end
    local segments = {}
    for _, entry in ipairs(layout) do
        local x, y = vram_to_xy(entry.vram)
        local text = entry.text or MatrixText.resolve(message_id) or ""
        segments[#segments + 1] = { x = x, y = y, rows = split_rows(text) }
    end
    if dots and dots > 0 then
        local x, y = vram_to_xy(NODE_MENU.search_dot_vram)
        segments[#segments + 1] = { x = x, y = y,
            rows = { string.rep(".", dots) } }
    end
    return segments
end

-- Map cells {x, y} for the 0x53704/0x53864 sprites: persona (SAT 0x15FBFA)
-- on the current node, "?" cursor (SAT 0x15FC04) on the destination.
function M.map_sprite_cells(state)
    if not state then return nil, nil end
    local function cell_of(index)
        local node = index and index >= 0 and state.nodes[index]
        return node and { node.x, node.y } or nil
    end
    local target
    if state.phase == "link_select" then
        local node = M.current_node(state)
        target = node and node.links and node.links[state.link_cursor]
    elseif state.phase == "goto" then
        target = state.goto_cursor
    end
    return cell_of(state.current_node), cell_of(target)
end

function M.node_text(state, selected_row)
    local node = M.current_node(state)
    if not node then return "" end
    local lines = {}
    local file_class = FILE_CLASSES[node.file_class_id]
    if file_class then lines[#lines + 1] = file_class end
    for _, line in ipairs(NODE_NAMES[node.function_id] or { "Unknown Node" }) do
        lines[#lines + 1] = line
    end
    local status = M.node_status(state)
    lines[#lines + 1] = status.alert_band_label ..
                         tostring(status.action_difficulty)
    lines[#lines + 1] = ""
    for index, action in ipairs(M.node_actions(state)) do
        lines[#lines + 1] =
            (index - 1 == selected_row and "> " or "  ") .. action.label
    end
    return table.concat(lines, "\n")
end

function M.select_node_action(state, action_id)
    local node = M.current_node(state)
    if not node or state.phase ~= "node" then return false end
    local available = false
    for _, action in ipairs(M.node_actions(state)) do
        if action.id == action_id then available = true; break end
    end
    if not available then return false end
    if action_id == "enter_system" or action_id == "leave_node" then
        state.phase = "link_select"
        state.pending_action = action_id
        state.link_cursor = 0
        return true
    end
    if action_id == "go_to_node" then
        state.phase = "goto"
        state.goto_cursor = 0
        state.pending_action = action_id
        return true
    end
    return false
end

function M.step_link(state, right)
    if not state or state.phase ~= "link_select" then return false end
    local node = M.current_node(state)
    if not node then return false end
    state.link_cursor = right
                         and Movement.link_right(node.links, state.link_cursor)
                         or Movement.link_left(node.links, state.link_cursor)
    return true
end

function M.step_goto(state, right)
    if not state or state.phase ~= "goto" then return false end
    state.goto_cursor = right
        and Movement.goto_right(state.nodes, state.current_node,
                                state.goto_cursor)
        or Movement.goto_left(state.nodes, state.current_node,
                              state.goto_cursor)
    return true
end

local function enter_node(state, target, previous)
    local next_node = state.nodes[target]
    if not next_node then return false end
    state.current_node, state.previous_node = target, previous
    state.phase = "node"
    state.pending_action = nil
    state.link_cursor, state.goto_cursor = 0, nil
    Rules.reveal(state.map, state.map_knowledge.cells,
                 next_node.x, next_node.y)
    remember_node_security_color(state, target)
    return true
end

-- ROM 0x53704 confirms a highlighted link; 0x53864 confirms a CPU Go To
-- Node target. Keep cursor movement and confirmation separate so input can
-- be routed through the Lua screen without an implicit move on menu choice.
function M.commit_node_selection(state)
    if not state then return false end
    if state.phase == "link_select" then
        local node = M.current_node(state)
        if not node then return false end
        local target, previous = Movement.follow(
            state.current_node, node.links, state.link_cursor)
        if target == nil or target < 0 then return false end
        return enter_node(state, target, previous)
    end
    if state.phase == "goto" then
        local target, previous = Movement.goto_commit(
            state.nodes, state.current_node, state.goto_cursor)
        return enter_node(state, target, previous)
    end
    return false
end

function M.cancel_node_selection(state)
    if not state or (state.phase ~= "link_select" and
                     state.phase ~= "goto") then
        return false
    end
    state.phase = "node"
    state.pending_action = nil
    state.link_cursor, state.goto_cursor = 0, nil
    return true
end

function M.finish(state)
    if state == nil or M.active == state then M.active = nil end
end

return M
