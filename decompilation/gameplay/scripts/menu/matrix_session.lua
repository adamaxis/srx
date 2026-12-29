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
local MatrixApproachProjection = require("menu.rules.matrix_approach_projection")
local MatrixEntryTimeline = require("menu.rules.matrix_entry_timeline")
local MatrixIcVisuals = require("menu.rules.matrix_ic_visuals")
local MatrixIcExit = require("menu.rules.matrix_ic_exit")
local MatrixIcAttackFeedback = require("menu.rules.matrix_ic_attack_feedback"); local MatrixNodePulse = require("menu.rules.matrix_node_pulse"); local MatrixHud = require("menu.rules.matrix_hud"); local ProgramAnimation = require("menu.rules.matrix_program_animation"); local MatrixPrograms = require("menu.rules.matrix_programs")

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
        initial_ic_condition = source.ic_condition,
        initial_ic_reaction = source.ic_reaction,
        initial_ic_rating = source.ic_rating,
        initial_ic_rating2 = source.ic_rating2,
        initial_ic_code = source.ic_combo_id,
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
    -- Same-system discovery persists; system changes clear it (ROM 0x53290).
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

local function is_unsigned_integer(value, maximum)
    return type(value) == "number" and value % 1 == 0 and value >= 0 and value <= maximum
end

function M.begin(system_id, field_alarm, initial_node_id,
                 initial_node_ic_condition,
                 initial_world_effect_gate_negative,
                 initial_node_analysis_level, initial_map_knowledge,
                 initial_previous_node_id, initial_crashed_ic_nodes,
                 initial_node_ic_combo_id, initial_node_ic_rating)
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
    if initial_node_ic_condition ~= nil and not is_unsigned_integer(initial_node_ic_condition, 0x7F) then return false end
    if initial_node_ic_combo_id ~= nil and not is_unsigned_integer(initial_node_ic_combo_id, E.MatrixIcComboId.COMBO_1A) then return false end
    if initial_node_ic_rating ~= nil and not is_unsigned_integer(initial_node_ic_rating, 0xFF) then return false end
    if initial_world_effect_gate_negative ~= nil and
       type(initial_world_effect_gate_negative) ~= "boolean" then
        return false
    end
    if initial_node_analysis_level ~= nil and not is_unsigned_integer(initial_node_analysis_level, 4) then return false end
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
        selected_node.initial_ic_condition = initial_node_ic_condition
    end
    if initial_node_ic_combo_id ~= nil then
        selected_node.ic_code = initial_node_ic_combo_id
        selected_node.initial_ic_code = initial_node_ic_combo_id
    end
    if initial_node_ic_rating ~= nil then
        selected_node.ic_rating = initial_node_ic_rating
        selected_node.initial_ic_rating = initial_node_ic_rating
    end
    -- Crashed IC stays down for this system visit (ROM 0x1AE84).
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
        ic_visual = { arrived_at = 0 },
        -- The footer selection moves before program dispatch (ROM 0x1C754).
        selected_program_slot = 0,
        previous_node = initial_previous_node_id or -1,
        link_cursor = 0,
        phase = "node",
        -- New sessions start in balanced mode (ROM 0x1817E).
        mode = E.MatrixModeResult.BALANCED,
        alert = Rules.initial_alert(field_alarm),
        attempts = 0,
        overload_armed = true,
        -- The host world-activity gate is independent of alert (ROM 0x19B40).
        world_effect_gate_negative =
            initial_world_effect_gate_negative == true,
        map_knowledge = map_knowledge,
    }
    if initial_node_analysis_level ~= nil then map_cell_knowledge(map_knowledge, selected_node.x, selected_node.y).analysis_level = initial_node_analysis_level elseif M.current_node_analysis_level(state) == E.MatrixNodeKnowledge.UNKNOWN then M.reveal_node_without_ic(state) end
    Rules.reveal(map, map_knowledge.cells,
                 selected_node.x, selected_node.y)
    remember_node_security_color(state, selected_node_id)
    M.active = state
    return true, state
end

function M.activate_run_for_system(system_id, run)
    if type(system_id) ~= "number" or system_id % 1 ~= 0 or
       system_id < 0 or system_id > 24 or type(run) ~= "table" or
       type(run.target_system_id) ~= "number" or
       run.target_system_id % 1 ~= 0 or run.target_system_id < 0 or
       run.target_system_id > 24 then
        return false
    end

    -- Only an incomplete run in its assigned system becomes active (ROM 0xE110).
    local next_status = system_id == run.target_system_id and
                        not run.completion_recorded and
                            E.MatrixRunStatus.ACTIVE or
                        E.MatrixRunStatus.INACTIVE
    if run.status == next_status then return false end
    run.status = next_status
    return true
end

-- Project named saved objectives onto the temporary node-rule view.
function M.world_state(game)
    local world = game.matrix_world_state()
    local run = RunRegistry.active_matrix_run_state()
    if run ~= nil then world.run = run end
    return world
end

-- Persist named discovery facts; packed storage is only an import format.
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

local function restore_node_ic(state, node)
    if (node.ic_condition or 0) <= 0 and
       (node.initial_ic_condition or 0) > 0 then
        node.ic_condition = node.initial_ic_condition
        node.ic_reaction = node.initial_ic_reaction
        node.ic_rating = node.initial_ic_rating
        node.ic_rating2 = node.initial_ic_rating2
        node.ic_code = node.initial_ic_code
        state.ic_scheduler = nil
        state.ic_exit = nil
    end
end

local function arrive_node(state, target, previous)
    local node = state.nodes[target]
    if not node then return false end
    restore_node_ic(state, node)
    state.current_node, state.previous_node = target, previous
    state.ic_visual = { arrived_at = state.realtime_frame or 0 }
    state.phase = "node"
    state.pending_action = nil
    state.link_cursor, state.goto_cursor = 0, nil
    Rules.reveal(state.map, state.map_knowledge.cells, node.x, node.y)
    remember_node_security_color(state, target)
    return true
end

function M.retreat(state)
    state = state or M.active
    if not state or state.phase ~= "node" or state.previous_node < 0 then
        return false
    end
    local target = state.previous_node
    local node = state.nodes[target]
    restore_node_ic(state, node)
    state.current_node, state.previous_node = target, state.current_node
    Rules.reveal(state.map, state.map_knowledge.cells, node.x, node.y)
    remember_node_security_color(state, target)
    state.phase = "node"
    state.pending_action = nil
    return true
end

-- Project semantic discovery into a row-major tile draw list.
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
        -- CPU entry reveals the whole map (ROM 0x54676).
        for y = 0, Rules.H - 1 do
            for x = 0, Rules.W - 1 do
                map_cell_knowledge(map_knowledge, x, y).revealed = true
            end
        end
    end
    return true
end

-- Analyze merges knowledge bits without discarding earlier analysis (ROM 0x19D50).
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
end; function M.reveal_node_without_ic(state, game) if state.ic_exit or M.current_node_has_live_ic(state) then return false end; if not M.set_current_node_analysis_level(state, E.MatrixNodeKnowledge.FULL) then return false end; if game then M.commit_map_knowledge(game, state) end; return true end

function M.begin_world_entry(state, world_effect_gate_negative, is_hop)
    if type(state) ~= "table" or state.phase ~= "node" then return false end
    if world_effect_gate_negative ~= nil and type(world_effect_gate_negative) ~= "boolean" then return false end
    if world_effect_gate_negative ~= nil then state.world_effect_gate_negative = world_effect_gate_negative end
    state.attempts = 0 -- ROM 0x54662 clears accumulated node-action attempts.
    local node = M.current_node(state); if not node then return false end
    local profile_id = node.function_id == 0 and "primary" or "compact"
    if type(WORLD_ENTRY[profile_id]) ~= "table" then return false end
    local source_frames = profile_id == "compact" and NODE_APPROACH.qa_compact_entry.frames or nil
    state.world_entry = MatrixEntryTimeline.new(profile_id, source_frames, is_hop, state.realtime_frame)
    local arrival = is_hop and WORLD_ENTRY.hop_timeline.arrival_frame or WORLD_ENTRY.setup_vblanks + WORLD_ENTRY[profile_id].duration_vblanks
    state.ic_visual = { arrived_at = state.world_entry.started_frame + arrival }
    M.reveal_node_without_ic(state)
    state.world_effect_animation = nil
    world_effect_animation(state, node, M.current_node_discovered(state))
    state.analyze_runner_idle = false
    return true
end

function M.advance_world_entry(state)
    local entry = type(state) == "table" and state.world_entry
    local profile = entry and WORLD_ENTRY[entry.profile_id]
    return type(profile) == "table" and MatrixEntryTimeline.advance(entry, profile) or false
end

world_effect_animation = function(state, node, node_discovered)
    -- Keep legacy entry-record selection stable until the next entry (ROM 0x1A908).
    local mode = Rules.ic_type(node, state.alert or Rules.NONE,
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

-- Legacy entry-record phases advance only during the motion stream (ROM 0x1ADE6).
function M.advance_world_effect_frame(state)
    local animation = type(state) == "table" and state.world_effect_animation
    local failure_frame = animation and animation.failed_program_frame
    if failure_frame then
        failure_frame = failure_frame + 1
        animation.failed_program_frame = failure_frame
        if failure_frame == E.MatrixProgramFailure.UNLOAD_FRAME then
            return true, animation.failed_program_slot
        elseif failure_frame >= E.MatrixProgramFailure.FINISH_FRAME then
            state.world_effect_animation = nil
            return true
        end
    end
    if type(state) ~= "table" or state.phase ~= "node" or
       not failure_frame and (type(state.world_entry) ~= "table" or state.world_entry.phase ~= "motion") then
        return false
    end
    local node = M.current_node(state)
    local animation = node and world_effect_animation(
        state, node, M.current_node_discovered(state))
    if not animation or animation.cadence <= 0 or animation.phase_count <= 0 then
        return false
    end
    local reaction_delta
    if animation.mode ~= 0 then
        reaction_delta = WORLD_EFFECT_REACTION_DELTAS[node.ic_reaction]
        if type(reaction_delta) ~= "number" then return false end
    end
    -- A zero countdown advances on its first service (ROM 0x1AA40).
    animation.frame_countdown = (animation.frame_countdown - 1) & 0xFF
    if animation.frame_countdown < 0x80 then return false end
    if animation.mode == 0 then
        -- Legacy mode zero uses raw cadence and stops at phase three (ROM 0x1AA68).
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

function M.advance_ic_visuals(state)
    local node, visual = M.current_node(state), state.ic_visual
    if not node or not visual then return false end
    local scheduler, live = state.ic_scheduler, M.current_node_has_live_ic(state)
    if live then visual.resolved_type = Rules.ic_type(node, state.alert, true, true) end
    if scheduler and (scheduler.actions_started or 0) > 0 and MatrixIcVisuals.uses_human_portrait(visual.resolved_type) then visual.human_portrait = true end
    return (state.realtime_frame or 0) >= visual.arrived_at and live
end

function M.begin_ic_exit(state, bypass)
    if M.current_node_has_live_ic(state) or state.ic_exit then return false end
    state.ic_exit = MatrixIcExit.new(state.realtime_frame or 0, bypass)
    return true
end
function M.advance_ic_exit(state, game)
    if not state.ic_exit then return false end
    if MatrixIcExit.advance(state.ic_exit, state.realtime_frame or 0, game and (game.source_random_bound or game.matrix_alert_random_bound)) then
        state.ic_exit = nil
        if state.world_entry then state.world_entry.ic_exit_completed = true end
        M.reveal_node_without_ic(state, game)
    end
    return true
end

function M.selected_program_slot(state)
    state = state or M.active
    return state and state.selected_program_slot or 0
end

-- Held confirmation priority is A, B, then C/default (ROM 0x199D6).
function M.program_mode_from_buttons(events)
    events = type(events) == "number" and events or 0
    if events & E.Pad.A ~= 0 then return E.MatrixModeResult.ATTACK end
    if events & E.Pad.B ~= 0 then return E.MatrixModeResult.BALANCED end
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

-- Analyze starts paired, raises after five calls and lasts sixty ticks (ROM 0x1BE82).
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
    transition.ring_phase = ((-transition.remaining) >> 1) & 3
    return true
end

function M.program_status_label(status)
    if type(status) ~= "number" or status % 1 ~= 0 then return "" end
    return HUD.program_states[status] or ""
end

-- Only the first incomplete footer slot advances per loading tick (ROM 0x19788).
local function first_loading_slot(slots)
    for slot = 0, 4 do
        local visual = slots[slot]
        if type(visual) == "table" and (visual.status or 0) ~= 6 then return visual end
    end
end
function M.advance_program_loading(state, slots)
    if type(state) ~= "table" or type(slots) ~= "table" then return false end
    local loading, visual = state.program_loading, first_loading_slot(slots)
    if type(loading) ~= "table" then
        if not visual then return false end
        loading = { progress_delay = visual.timer or 0 }
        state.program_loading = loading
    end
    loading.progress_delay = (loading.progress_delay or -1) - 1
    if loading.progress_delay >= 0 then return false end
    if not visual then state.program_loading = nil; return false end
    visual.status = (visual.status or 0) + 1
    loading.progress_delay = visual.timer or 0
    if visual.status >= 6 then
        visual.status, visual.phase = 6, 1
        if not first_loading_slot(slots) then state.program_loading = nil end
    end
    return true
end

function M.file_class_name(class_id)
    local label = FILE_CLASSES[class_id]
    if label == nil then return nil end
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
    local background_profile = node.function_id < 2 and node.function_id or
                               node.function_id - 1
    return {
        analysis_level = analysis_level,
        file_class_label = (analysis_level >= 3 and
                            (FILE_CLASSES[node.file_class_id] or HUD.unknown_file_class.text)) or
                           (M.current_node_has_live_ic(state) and HUD.unknown_file_class.text or ""),
        alert_band_label = HUD.security_bands[
            analysis_level > 0 and node.colour or 0] or HUD.security_bands[0],
        action_difficulty = analysis_level >= 2 and node.security or -1,
        background_profile = background_profile,
        palette_theme = node.colour,
        -- The current node function selects the HUD record (ROM 0x17858).
        world_model_id = node.function_id,
        -- The node window includes title, options, divider and alert footer (ROM 0x54802).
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
    local ic_scheduler = state.ic_scheduler or {}; local ic_action_phase = ic_scheduler.action_phase or E.MatrixIcActionPhase.IDLE
    local persona_dump = state.persona_dump
    local persona_dump_phase = persona_dump and persona_dump.phase or E.MatrixIcDumpPhase.NONE; local persona_dump_frame = persona_dump and persona_dump.frame or 0
    local persona_dump_palette_steps = (persona_dump_phase == E.MatrixIcDumpPhase.STATIC_NOISE or persona_dump_phase == E.MatrixIcDumpPhase.STATIC_HOLD) and MatrixPrograms.dump_palette_steps(persona_dump_frame) or 0
    local attack_feedback = MatrixIcAttackFeedback.view(ic_scheduler, state.persona_condition, state.initial_persona_condition, persona_dump_phase, persona_dump_frame); local plane_a_spark_frame, plane_a_spark_x, plane_a_spark_y = MatrixIcAttackFeedback.plane_a_spark(ic_scheduler)
    local marker_tiles, marker_flip_x, refresh_tiles = MatrixHud.tile_rows(M.selected_program_slot(state), state.program_refresh and state.program_refresh.stage or E.MatrixProgramRefresh.READY_STAGE)
    local condition_meter = MatrixHud.condition_meter(state.persona_condition or 10)
    local node_pulse = MatrixNodePulse.view(state.realtime_frame, node.security, status.analysis_level, status.palette_theme); local live_ic = M.current_node_has_live_ic(state)
    local effect_animation = world_effect_animation(state, node, M.current_node_discovered(state))
    local entry = state.world_entry; local entry_visual = MatrixEntryTimeline.view(entry, state.realtime_frame, live_ic)
    local model_pulse = MatrixNodePulse.view(entry_visual.pulse_frame >= 0 and entry_visual.pulse_frame + 1 or state.realtime_frame, node.security, status.analysis_level, status.palette_theme, entry_visual.pulse_frame < 0 and live_ic and state.ic_visual and state.ic_visual.arrived_at or nil)
    local model_palette_animation_active = live_ic and model_pulse.pulse_frame >= 0 or not live_ic and node_pulse.pulse_frame >= 0
    local exit_view = MatrixIcExit.view(state.ic_exit, state.realtime_frame or 0)
    local visual, ic_view = state.ic_visual, nil
    if visual and (state.realtime_frame or 0) >= visual.arrived_at then
        ic_view = MatrixIcVisuals.view(node, { frame = state.realtime_frame or 0, arrived_at = visual.arrived_at,
            crash_frame = state.ic_exit and not state.ic_exit.bypass and (state.realtime_frame - state.ic_exit.started_at) or nil, armed_at = visual.armed_at, human_portrait = visual.human_portrait, actions_started = state.ic_scheduler and state.ic_scheduler.actions_started or 0,
            knowledge = status.analysis_level, resolved_type = visual.resolved_type or Rules.ic_type(node, state.alert, true, true),
            dump_frame = persona_dump_phase ~= E.MatrixIcDumpPhase.NONE and persona_dump_frame or nil })
    end
    local ic_visible = entry_visual.ic_visible and M.current_node_has_live_ic(state)
    if ic_view and ic_view.supported then ic_visible = ic_visible and ic_view.visible end
    local entry_profile = entry and WORLD_ENTRY[entry.profile_id] or nil
    local entry_phase = entry and entry.phase == "setup" and 0 or
                        entry and entry.phase == "motion" and 1 or 2
    if state.ic_exit then
        ic_visible = ic_view and ic_view.visible or false
        entry_visual.persona_pose = exit_view.phase == E.MatrixIcExitPhase.EXPLOSION and E.MatrixPersonaPose.COMBAT_BACK or E.MatrixPersonaPose.DIVE
    end
    local model_canvas = MatrixApproachProjection.for_entry(
        M.current_node(state), entry_profile, entry)
    if not (state.ic_exit or entry_visual.node_visible) then model_canvas = nil end
    local effect_mode_frames = NODE_APPROACH.effect_modes[effect_animation.mode]
    local effect_frame = effect_mode_frames and
        effect_mode_frames.frames[effect_animation.phase + 1] or nil
    local attack_frame = program_attack_frame or
                         E.MatrixProgramTiming.INACTIVE_FRAME
    local dive_frame = state.ic_exit and exit_view.frame or
        entry and entry.is_hop and entry_visual.frame - WORLD_ENTRY.hop_timeline.arrival_frame or 0
    local program_view = ProgramAnimation.view(state, entry_visual.persona_pose, entry_visual.frame, dive_frame)
    if attack_feedback.persona_asset_frame ~= nil then
        program_view.pose, program_view.asset = attack_feedback.persona_pose, attack_feedback.persona_asset_frame
        program_view.x, program_view.y = attack_feedback.persona_x, attack_feedback.persona_y
    end
    local attack_beam_step = program_view.beam
    local ice_label, ice_rating_label, ice_rating_column = "", "", 0
    local second_ice_label, second_ice_rating_label = "", ""
    local second_ice_rating_column = 0
    if node.ic_code < 0 then
        ice_label = HUD.ic_visibility[0]
    elseif node.ic_condition <= 0 then
        ice_label = HUD.ic_visibility[2]
    elseif status.analysis_level <= 0 then
        -- The HUD stays unknown until analysis reveals the type (ROM 0x17A5E).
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
        -- Unknown nodes use the grey model palette (ROM 0x19DF2).
        palette_theme = node_pulse.palette_theme, model_palette_ramp = node_pulse.palette_ramp, model_pulse_window = model_pulse.pulse_window, model_palette_animation_active = model_palette_animation_active,
        world_effect_mode = effect_animation.mode,
        hud_visible = entry_visual.hud_visible and MatrixIcAttackFeedback.hud_visible(persona_dump_phase, persona_dump_frame),
        ic_visible = ic_visible, ic_exit_phase = exit_view.phase, ic_exit_frame = exit_view.frame,
        persona_derez_scanline = exit_view.scanline or -1,
        persona_derez_row_masks = exit_view.row_masks or {},
        deck_portrait_visible = ic_view and ic_view.deck_portrait_visible or false, deck_portrait_x = ic_view and ic_view.deck_portrait_x or 0, deck_portrait_y = ic_view and ic_view.deck_portrait_y or 0,
        ic_asset_mode = ic_view and ic_view.asset_mode or -1, ic_asset_frame = ic_view and ic_view.asset_frame or -1,
        ic_offset_x = ic_view and ic_view.x_offset or 0, ic_offset_y = ic_view and ic_view.y_offset or 0,
        persona_pose = program_view.pose,
        persona_asset_frame = program_view.asset, persona_x = program_view.x or 0, persona_y = program_view.y or 0,
        program_effect_frame = program_view.effect, program_effect_x = program_view.effect_x or 0, program_effect_y = program_view.effect_y or 0, program_animation_frame = program_view.frame,
        model_flash = entry and entry.is_hop and M.current_node_has_live_ic(state) and entry_visual.pulse_frame >= 0 and E.MatrixNodeFlash.WHITE or E.MatrixNodeFlash.NONE,
        world_effect_phase = effect_animation.phase,
        world_effect_sprite_frame_address = effect_frame and effect_frame.address or 0, world_effect_sprite_list_address = effect_frame and effect_frame.sprite_list_address or 0,
        world_effect_sprite_record_count = effect_frame and #effect_frame.sprite_records or 0, world_effect_sprite_records = effect_frame and effect_frame.sprite_records or {},
        ic_action_phase = ic_action_phase,
        ic_attack_effect_frame = attack_feedback.frame, ic_attack_effect_x = attack_feedback.x, ic_attack_effect_y = attack_feedback.y, ic_attack_effect_flip_x = attack_feedback.flip_x, plane_a_spark_frame = plane_a_spark_frame, plane_a_spark_x = plane_a_spark_x, plane_a_spark_y = plane_a_spark_y,
        persona_condition = state.persona_condition or 10,
        condition_meter_x = condition_meter.x, condition_meter_y = condition_meter.y, condition_meter_width = condition_meter.width, condition_meter_height = condition_meter.height, condition_meter_filled_rows = condition_meter.filled_rows, condition_meter_empty_color = condition_meter.empty_color,
        condition_meter_edge_x = condition_meter.edge_x, condition_meter_edge_y = condition_meter.edge_y, condition_meter_edge_width = condition_meter.edge_width, condition_meter_edge_height = condition_meter.edge_height,
        persona_dump_phase = persona_dump_phase,
        persona_dump_frame = persona_dump_frame, persona_dump_palette_steps = persona_dump_palette_steps,
        action_mode = state.mode or E.MatrixModeResult.BALANCED,
        world_entry_phase = entry_phase,
        display_black = state.ic_exit and exit_view.display_black == true or not state.ic_exit and entry_visual.display_black,
        world_entry_setup_vblanks = entry and math.max(0, entry.setup_vblanks) or 0, world_entry_sequence_vblanks = entry and entry.sequence_vblanks or 0,
        world_entry_sequence_duration = entry_profile and entry_profile.duration_vblanks or 0,
        world_entry_published_frame = entry and entry.published_frame or 0, world_entry_camera_x = entry and entry.camera_x or 0,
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
        model_canvas_height = model_canvas and model_canvas.height or 0, model_approach_sprite_frame = model_canvas and model_canvas.approach_sprite_frame or -1,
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
        program_attack_beam_step = attack_beam_step,
        program_refresh_stage = state.program_refresh and state.program_refresh.stage or E.MatrixProgramRefresh.READY_STAGE,
        deck_bar_marker_tiles = marker_tiles, deck_bar_marker_flip_x = marker_flip_x, refresh_tiles = refresh_tiles,
    }
end

local function node_target(state)
    local node = state.phase == "link_select" and M.current_node(state)
    return node and node.links and node.links[state.link_cursor] or
        state.phase == "goto" and state.goto_cursor
end

function M.node_cursor_text(state)
    if not state then return "" end
    local label = state.phase == "link_select" and
        "Link " .. tostring(state.link_cursor + 1) or
        state.phase == "goto" and "Go To Node"
    return label and label .. "|Destination: " ..
        M.node_name(state, node_target(state)) or M.node_summary(state)
end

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

-- Message segments use the authored positions in data/matrix_node_menu.lua.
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

-- Transfer Data confirm, ROM 0x54DD0: filename at $C614, meter stream at
-- $C696 with the size's ones digit at $C6B4, "Download File?" at $C79A,
-- Yes/No at $C8A6, and the 0xC376 cursor at $C8A2 (one row lower for No).
function M.transfer_confirm_window_text(name, size, choice)
    local meter = MatrixText.FILE_METER
    local digits = tostring(math.floor(size or 0))
    if #digits > 16 then digits = digits:sub(-16) end
    local function seg(vram, rows)
        local x, y = vram_to_xy(vram)
        return { x = x, y = y, rows = rows }
    end
    return {
        seg(0xC614, { name or "" }),
        seg(0xC696, { meter:sub(1, 16 - #digits) .. digits .. meter:sub(17) }),
        seg(0xC79A, { MatrixText.DOWNLOAD_FILE }),
        seg(0xC8A6, { "Yes", "", "No" }),
        seg(0xC8A2 + (choice or 0) * 0x100, { ">" }),
    }
end

-- Map sprites mark the current node and highlighted destination (ROM 0x53704).
function M.map_sprite_cells(state)
    if not state then return nil, nil end
    local function cell_of(index)
        local node = index and index >= 0 and state.nodes[index]
        return node and { node.x, node.y } or nil
    end
    return cell_of(state.current_node), cell_of(node_target(state))
end

function M.select_node_action(state, action_id)
    if not M.current_node(state) or state.phase ~= "node" then return false end
    local available = false
    for _, action in ipairs(M.node_actions(state)) do
        if action.id == action_id then available = true; break end
    end
    if not available then return false end
    if action_id == "enter_system" or action_id == "leave_node" then
        state.phase = "link_select"
        state.link_cursor = 0
    elseif action_id == "go_to_node" then
        state.phase = "goto"
        state.goto_cursor = 0
    else
        return false
    end
    state.pending_action = action_id
    return true
end

function M.step_link(state, right)
    local node = state and state.phase == "link_select" and
                 M.current_node(state)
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
    return arrive_node(state, target, previous)
end

-- Confirm navigation separately from highlighting a destination (ROM 0x53704).
function M.commit_node_selection(state)
    if not state then return false end
    local target, previous
    if state.phase == "link_select" then
        target, previous = node_target(state), state.current_node
    elseif state.phase == "goto" then
        target, previous = Movement.goto_commit(
            state.nodes, state.current_node, node_target(state))
    else
        return false
    end
    return enter_node(state, target, previous)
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
