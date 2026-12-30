local E = require("enums")
local P, R, T = E.Pad, E.MenuRegion, E.MenuTransition
local MatrixSession = require("menu.matrix_session")
local NodeActions = require("menu.rules.node_actions")
local MatrixText = require("menu.rules.matrix_text")
local MatrixRules = require("menu.rules.matrix")
local MatrixCombat = require("menu.rules.matrix_combat")
local MatrixIcScheduler = require("menu.rules.matrix_ic_scheduler")
local MatrixIcExit = require("menu.rules.matrix_ic_exit")
local DeckRules = require("menu.rules.deck")
local MatrixPrograms = require("menu.rules.matrix_programs")
local ProgramAnimation = require("menu.rules.matrix_program_animation")
local MatrixRunCatalog = require("data.matrix_run_catalog")
local EntryTimeline = require("menu.rules.matrix_entry_timeline")
local EntryProfiles = require("data.matrix_entry_profiles")
local M = { window = E.WindowPlane.OFF }
local CONFIRM = P.A | P.B | P.C
local MAP_VIEW_FIELDS = { "title", "text", "labels", "row", "matrix_map_cells", "matrix_map_labels", "matrix_map_persona_cell", "matrix_map_cursor_cell" }
local function roller(game) return function(dice, target) return game.roll_successes(dice, target) end end
-- Node options that pass the shared 0x55F44/0xDBA runner gate in 0x548A0.
local GATED_ACTIONS = { enter_system = true, leave_node = true, go_to_node = true, cancel_alert = true,
    crash_system = true, turn_off_node = true, erase = true, lockout = true, transfer_data = true }

local world_effect_gate_negative = MatrixRules.world_effect_gate_negative
local function set_window_text(st, segments)
    if not segments then return end
    local status = MatrixSession.node_status(st.matrix_state)
    if not status then return end
    status.window_text = segments
    st.matrix_node_status = status
end

local function refresh(st)
    st.matrix_node_status = nil
    st.matrix_traversal_view = nil
    st.matrix_map_cells, st.matrix_map_labels = nil, nil
    st.matrix_map_persona_cell, st.matrix_map_cursor_cell = nil, nil
    if st.shutdown then
        st.title, st.text, st.labels = "Matrix Message",
            MatrixText.resolve(E.MatrixMessageId.SHUTDOWN), {}
        return
    end
    if st.transfer and st.transfer.phase == "search" then
        st.title = "Matrix Message"
        st.text = MatrixText.resolve(E.MatrixMessageId.SEARCHING) .. "|" ..
                  string.rep(".", st.transfer.dots)
        st.labels = {}
        set_window_text(st, MatrixSession.message_window_text(
            E.MatrixMessageId.SEARCHING, st.transfer.dots))
        return
    elseif st.transfer and st.transfer.phase == "confirm" then
        local file = st.transfer.file
        local name = NodeActions.file_name(file.id) or
                     ("File " .. tostring(file.id))
        st.title = MatrixText.resolve(E.MatrixMessageId.DOWNLOAD_FILE)
        st.text = name .. "|" ..
                  MatrixText.resolve(E.MatrixMessageId.FILE_METER) .. " " ..
                  tostring(file.size)
        st.labels = { "Yes", "No" }
        st.row = st.transfer.choice
        set_window_text(st, MatrixSession.transfer_confirm_window_text(
            name, file.size, st.transfer.choice))
        return
    end
    if st.matrix_message then
        st.title, st.text, st.labels = "Matrix Message", st.matrix_message, {}
        set_window_text(st, MatrixSession.message_window_text(
            MatrixSession.message_id_for_text(st.matrix_message)))
        return
    end
    local state = st.matrix_state
    local node = MatrixSession.current_node(state)
    if not node then
        st.title, st.text, st.labels = "Matrix", "No active node", {}
        return
    end

    local entry_map = st.world_entry_pending and EntryTimeline.view(state.world_entry, state.realtime_frame).show_map
    if entry_map and st.entry_map then
        for _, key in ipairs(MAP_VIEW_FIELDS) do st[key] = st.entry_map[key] end
        return
    end
    st.entry_map = nil
    if state.phase == "link_select" or state.phase == "goto" then
        st.title = state.phase == "goto" and "Go To Node" or
                   (state.pending_action == "enter_system" and
                    "Enter System" or "Leave Node")
        st.text = MatrixSession.node_cursor_text(state)
        st.labels = { "Confirm Destination" }
        st.row = 0
        -- ROM 0x53704/0x53864: persona at current node, cursor at destination.
        st.matrix_map_cells = MatrixSession.map_visual_cells(state)
        st.matrix_map_labels = MatrixSession.map_labels()
        st.matrix_map_persona_cell, st.matrix_map_cursor_cell =
            MatrixSession.map_sprite_cells(state)
        return
    end
    st.title = MatrixSession.node_name(state, state.current_node)
    st.text = MatrixSession.node_summary(state)
    st.matrix_node_status = MatrixSession.node_status(state)
    local combat_screen = state.ic_exit or
        state.ic_scheduler and state.ic_scheduler.combat_started or
        MatrixSession.current_node_has_live_ic(state)
    if st.traversal_view and (st.world_entry_pending or st.arrival_view_frames or combat_screen) then
        st.matrix_traversal_view = MatrixSession.traversal_view(
            state, st.active_program_label,
            st.active_program_status_label,
            st.pending_combat_program and st.pending_combat_program.program == E.MatrixProgramId.ATTACK and
                st.pending_combat_program.frames or
                E.MatrixProgramTiming.INACTIVE_FRAME)
    end
    st.labels = {}
    if st.matrix_traversal_view or combat_screen then
        -- ROM 0x1AE84: node-menu options wait until the IC is gone.
        st.row = 0
        return
    end
    local actions = MatrixSession.node_actions(state)
    for index, action in ipairs(actions) do
        st.labels[index] = action.label
    end
    if #st.labels == 0 then
        st.row = 0
    elseif st.row >= #st.labels then
        st.row = #st.labels - 1
    end
end

local function repaint(st, ctx)   -- rebuild the view, then a full redraw
    refresh(st)
    ctx.redraw(R.FULL)
end

local function update_deck_view(st, ctx)
    local record = ctx.game.deck_record()
    local slots = ctx.game.deck_slots()
    if type(record) ~= "table" or type(slots) ~= "table" then return end
    if type(record.persona_condition) == "number" then st.matrix_state.initial_persona_condition = st.matrix_state.initial_persona_condition or record.persona_condition; st.matrix_state.persona_condition = record.persona_condition end
    st.program_ratings = record.ratings
    st.active_programs = record.active
    local slot_status = {}
    for slot = 0, 4 do
        local entry = slots[slot]
        slot_status[slot] = entry and entry.status or 0
    end
    st.program_slot_status = slot_status
    local selected = MatrixSession.selected_program_slot(st.matrix_state)
    local program = record.active and record.active[selected]
    local active_slot = slots[selected]
    local rating = program and record.ratings and record.ratings[program] or 0
    local name = program and program >= 0 and DeckRules.PROGRAM_NAMES[program]
    st.active_program_label = name and rating > 0
        and (name .. "-" .. tostring(rating)) or ""
    st.active_program_status_label = program and program >= 0 and active_slot
        and MatrixSession.program_status_label(active_slot.phase) or ""
end

local function commit_deck(st, ctx, record, slots)   -- store, refresh the footer, redraw
    ctx.game.deck_commit(record, slots)
    update_deck_view(st, ctx)
    repaint(st, ctx)
    return true
end

local ic_scheduler_for = MatrixIcScheduler.for_state

local function arm_encounter(state)
    if MatrixIcScheduler.start_encounter(ic_scheduler_for(state)) and state.ic_visual then
        state.ic_visual.armed_at = state.realtime_frame or 0
    end
end

local play_alert_sound = MatrixRules.play_alert_sound

local function new_combat_state(state, world, scheduler, smoke)
    return {
        alert = state.alert,
        mode = state.mode,
        smoke = smoke == nil and (state.smoke or 0) or smoke,
        mirrors = state.mirrors or 0,
        shield = scheduler and scheduler.shield or 0,
        karma_counter = world and world.karma_counter or 0,
        passive = world and world.passive_ic_counter or 0,
        overload_armed = state.overload_armed,
        trace_on = scheduler and scheduler.trace_on == true or false,
        trace_left = scheduler and scheduler.trace_left or 0,
    }
end
local function apply_failed_program_path(state, node, record, program_id, result_state, ctx, slot)
    local result = MatrixCombat.failed_program_path(node, program_id, result_state)
    if not result then return end
    local previous = state.alert
    state.alert = result.alert
    play_alert_sound(ctx, state.alert, previous)
    if result.permanent_loss and type(record.ratings) == "table" then
        record.ratings[program_id] = 0
    end
    local effect = state.world_effect_animation
    effect.mode, effect.phase, effect.frame_countdown = result.world_effect_mode, 0, 0
    effect.failed_program_frame, effect.failed_program_slot = 0, slot or state.selected_program_slot
end
local function resolve_combat_program(st, pending, ctx)
    local game = pending.game
    local world = pending.world
    local party = pending.party
    local combat_state = pending.combat_state
    local animation = st.matrix_state.program_animation
    local net, result_state = animation.planned_net or 0, animation.result_state or E.MatrixProgramStatus.LOADING
    if pending.program == E.MatrixProgramId.MEDIC then
        local medic = MatrixPrograms.medic(pending.deck, roller(game))
        pending.record.persona_condition, st.matrix_state.persona_condition = pending.deck.persona, pending.deck.persona
        if medic.fail then result_state = E.MatrixProgramStatus.FAILURE
        else DeckRules.load(pending.record, pending.slots, pending.slot, pending.program, true) end
    elseif animation.planned_net == nil then net, result_state = MatrixCombat.run_program(pending.deck, pending.decker, pending.node, combat_state, pending.program, roller(game)) end
    apply_failed_program_path(st.matrix_state, pending.node, pending.record,
                              pending.program, result_state, ctx, pending.slot)
    if net > 0 then
        if pending.program == MatrixCombat.PROGRAM.ATTACK then
            MatrixCombat.attack(pending.node, combat_state, net, party)
        elseif pending.program == MatrixCombat.PROGRAM.SLOW then
            MatrixCombat.slow(pending.deck, pending.node, combat_state, net,
                              party)
        else
            MatrixCombat.degrade(pending.node, net)
        end
    end
    if world then
        world.karma_counter = combat_state.karma_counter
        if net > 0 then world.passive_ic_counter = combat_state.passive end
        for member_index = 0, 2 do
            local member = party[member_index]
            if member and pending.party_karma[member_index] ~= member.karma then
                if type(game.commit_party) == "function" then
                    game.commit_party(party)
                end
                break
            end
        end
        MatrixSession.commit_world_state(game, world)
    end
    arm_encounter(st.matrix_state)
    pending.slots[pending.slot].phase = result_state
    MatrixSession.begin_ic_exit(st.matrix_state, false)
    st.pending_combat_program = nil
    commit_deck(st, ctx, pending.record, pending.slots)
end

local function advance_combat_program(st, ctx)
    local pending = st.pending_combat_program
    pending.frames = pending.frames + 1
    if pending.program == E.MatrixProgramId.ATTACK and pending.frames == E.MatrixProgramAnimation.PROJECTILE_START_FRAME then
        MatrixCombat.run_program(pending.deck, pending.decker, pending.node, pending.combat_state, pending.program, roller(pending.game), pending.game.source_random_bound, st.matrix_state.program_animation)
    end
    if pending.frames >= ProgramAnimation.profile(pending.program, st.matrix_state.mode) then
        resolve_combat_program(st, pending, ctx)
    else
        repaint(st, ctx)
    end
end

-- ROM 0x1C7D0 gates confirms to phases below 3; 0x1C754 starts ready programs.
local function ready_slot(st, events, ctx, program)
    local state, game = st.matrix_state, ctx.game
    if state.phase ~= "node" or (events & CONFIRM) == 0 or state.ic_scheduler and state.ic_scheduler.action_phase >= E.MatrixIcActionPhase.DAMAGE then return nil end
    local record, slots = game.deck_record(), game.deck_slots()
    if type(record) ~= "table" or type(record.active) ~= "table" or
       type(slots) ~= "table" then
        return nil
    end
    local slot_index = MatrixSession.selected_program_slot(state)
    local visual = slots[slot_index]
    if (program and record.active[slot_index] ~= program) or
       type(visual) ~= "table" or (visual.status or 0) < DeckRules.READY or
       not ((visual.phase or 0) == 1 or (visual.phase or 0) >= 6) then
        return nil
    end
    return record, slots, slot_index, visual
end
local decker_of, opposed_deck = MatrixCombat.decker_of, MatrixCombat.opposed_deck

local function start_combat_program(st, events, ctx)
    local record, slots, slot_index, visual = ready_slot(st, events, ctx)
    if not record then return false end
    local program = record.active[slot_index]
    if program and MatrixPrograms.DEFENSES[program] then
        local state = st.matrix_state
        ic_scheduler_for(state)
        state.mode = MatrixSession.program_mode_from_buttons(events)
        local started = MatrixPrograms.start_defense(state, program, record.ratings[program] or 0,
            ctx, record, slots, slot_index)
        ProgramAnimation.begin(state, program)
        visual.phase = started == false and E.MatrixProgramStatus.FAILURE or E.MatrixProgramStatus.RUNNING
        if program == MatrixPrograms.P.REBOUND then
            arm_encounter(state)
            apply_failed_program_path(state, MatrixSession.current_node(state), record, program,
                visual.phase, ctx)
        end
        return commit_deck(st, ctx, record, slots)
    end
    if program ~= MatrixCombat.PROGRAM.ATTACK and program ~= MatrixCombat.PROGRAM.SLOW and program ~= MatrixCombat.PROGRAM.DEGRADE and program ~= E.MatrixProgramId.MEDIC then return false end
    local state, game = st.matrix_state, ctx.game
    if state.program_refresh and not state.program_refresh.ready then return true end
    local party = game.party()
    local world
    if program == MatrixCombat.PROGRAM.ATTACK or
       program == MatrixCombat.PROGRAM.SLOW then
        world = MatrixSession.world_state(game)
        if type(world.karma_counter) ~= "number" then return false end
    end
    local party_karma = {}
    for member_index = 0, 2 do
        local member = party[member_index]
        if member then party_karma[member_index] = member.karma end
    end
    local runner = party[game.active_slot()]
    local node = MatrixSession.current_node(state)
    if not runner or not node then return false end

    state.mode = MatrixSession.program_mode_from_buttons(events)
    local decker, deck = decker_of(runner), opposed_deck(record)
    deck.persona = record.persona_condition or 0
    local combat_state = new_combat_state(state, world)
    st.pending_combat_program = {
        frames = 0, slot = slot_index,
        game = game,
        record = record,
        slots = slots,
        program = program,
        deck = deck,
        decker = decker,
        node = node,
        combat_state = combat_state,
        party = party,
        party_karma = party_karma,
        world = world,
    }
    state.program_refresh = MatrixRules.new_program_refresh(
        deck.response, decker.d81c)
    ProgramAnimation.begin(state, program)
    visual.phase = ProgramAnimation.profile(program).status
    return commit_deck(st, ctx, record, slots)
end

local function start_analyze(st, events, ctx)
    if not st.traversal_view or st.matrix_state.analyze_transition then
        return false
    end
    local record, slots, slot_index, visual =
        ready_slot(st, events, ctx, MatrixPrograms.P.ANALYZE)
    if not record then return false end
    local state, game = st.matrix_state, ctx.game
    state.mode = MatrixSession.program_mode_from_buttons(events)
    local party = game.party()
    local runner = party[game.active_slot()]
    local node = MatrixSession.current_node(state)
    if not runner or not node then return false end
    local persona = record.persona or {}
    local deck = {
        mpcp = record.mpcp or 0,
        response = record.response or 0,
        sensor = persona[3] or 0,
        ratings = record.ratings or {},
    }
    local decker = decker_of(runner)
    ProgramAnimation.begin(state, E.MatrixProgramId.ANALYZE)
    local result = MatrixPrograms.analyze(
        deck, decker, node, new_combat_state(state, nil, nil, 0),
        roller(game))
    if result.fail then
        apply_failed_program_path(state, node, record, MatrixPrograms.P.ANALYZE,
                                  E.MatrixProgramStatus.FAILURE, ctx, slot_index)
        visual.phase = E.MatrixProgramStatus.FAILURE
        DeckRules.unload(record, slots, slot_index)
        arm_encounter(state)
        return commit_deck(st, ctx, record, slots)
    end
    MatrixSession.merge_current_node_analysis_level(
        state, result.analysis_level)
    arm_encounter(state)
    MatrixSession.commit_map_knowledge(game, state)
    MatrixSession.begin_analyze_transition(
        state, slot_index, result.net > 0 and 6 or 10)
    -- The input tick also publishes the program animation's first phase.
    MatrixSession.advance_analyze_transition(state)
    repaint(st, ctx)
    return true
end

-- Bypass eligibility resolves immediately; masking defers its result (ROM 0x19A6E).
local BYPASS = { [MatrixPrograms.P.DECEPTION] = MatrixPrograms.deception,
                 [MatrixPrograms.P.RELOCATE] = MatrixPrograms.relocate }
local function start_bypass(st, events, ctx)
    local record, slots, slot_index, visual = ready_slot(st, events, ctx)
    local run = record and not st.pending_bypass and BYPASS[record.active[slot_index]]
    local state, game = st.matrix_state, ctx.game
    local runner = run and game.party()[game.active_slot()]
    local node = MatrixSession.current_node(state)
    if not runner or not node then return false end
    state.mode = MatrixSession.program_mode_from_buttons(events)
    local scheduler = ic_scheduler_for(state)
    local result = run(opposed_deck(record), decker_of(runner), node,
        new_combat_state(state),
        roller(game),
        scheduler.combat_started)
    apply_failed_program_path(state, node, record, record.active[slot_index],
                              result.state, ctx, slot_index)
    local immune = result.state == E.MatrixProgramStatus.SYNTAX_ERROR and result.arm
    ProgramAnimation.begin(state, record.active[slot_index])
    visual.phase = (result.net or immune) and E.MatrixProgramStatus.MASKING or result.state
    if immune then result.frames = ProgramAnimation.profile(record.active[slot_index]).immune_frame end
    if result.net or immune then
        st.pending_bypass = { result = result, node = node, visual = visual, terminal = immune,
                              record = record, slots = slots }
    elseif result.arm then arm_encounter(state) end
    return commit_deck(st, ctx, record, slots)
end

local function advance_bypass(st, ctx)
    local pending = st.pending_bypass
    pending.result.frames = pending.result.frames - 1
    if pending.result.frames > 0 then return end
    st.pending_bypass = nil
    local result = pending.terminal and pending.result or MatrixPrograms.bypass_resolve(pending.node, pending.result)
    pending.visual.phase = result.state
    if result.arm then arm_encounter(st.matrix_state) end; MatrixSession.begin_ic_exit(st.matrix_state, true)
    commit_deck(st, ctx, pending.record, pending.slots)
end
local function publish_world_action(st, ctx, world, result)
    MatrixSession.commit_world_state(ctx.game, world)
    if result.stop_sfx then
        ctx.host.stop_sound(result.stop_sfx)
    end
    st.matrix_message = MatrixText.resolve(result.message_id)
end

local function advance_analyze(st, ctx)
    local advanced, completed = MatrixSession.advance_analyze_transition(
        st.matrix_state)
    if not advanced then return false end
    if completed then
        local slots = ctx.game.deck_slots()
        local visual = slots[completed.slot]
        if visual then visual.phase = completed.result_state end
        ctx.game.deck_commit(ctx.game.deck_record(), slots)
        update_deck_view(st, ctx)
    end
    repaint(st, ctx)
    return true
end

local function resolve_pending_ic_attack(st, scheduler)
    local pending = scheduler.pending_attack
    if st.matrix_state.defenses and st.matrix_state.defenses[MatrixPrograms.P.SHIELD] then
        pending.action_state.shield = scheduler.shield or 0
    end
    local event = MatrixCombat.ic_attack(
        pending.deck, pending.decker, pending.node, pending.action_state,
        roller(pending.game), pending.hits)
    pending.record.persona_condition = pending.deck.persona
    pending.record.mpcp = pending.deck.mpcp
    pending.record.response = pending.deck.response
    if pending.runner.physical ~= pending.decker.physical then
        pending.runner.physical = pending.decker.physical
        if type(pending.game.commit_party) == "function" then
            pending.game.commit_party(pending.party)
        end
    end
    pending.game.deck_commit(pending.record, pending.slots)
    pending.action_state.shield = pending.action_state.shield or 0
    scheduler.shield = pending.action_state.shield
    pending.world.karma_counter = pending.action_state.karma_counter
    MatrixSession.commit_world_state(pending.game, pending.world)
    st.matrix_state.persona_condition = pending.deck.persona
    scheduler.crash_pending = MatrixCombat.crashed(
        pending.deck, pending.decker)
    if scheduler.crash_pending then
        scheduler.crash_pending = false
        st.matrix_dump = {
            phase = E.MatrixIcDumpPhase.STATIC_NOISE,
            frames = E.MatrixIcDumpFrames.STATIC_NOISE,
            frame = 0,
        }
        st.matrix_state.persona_dump = st.matrix_dump
    end
    local hit = not event.miss and not event.dodged
    return hit, event
end
local function advance_ic_turn(st, ctx)
    local state = st.matrix_state
    local scheduler = ic_scheduler_for(state)
    if not MatrixIcExit.combat_active(state.ic_exit, state.realtime_frame) then
        MatrixIcScheduler.stop_combat(scheduler); scheduler.pending_attack = nil; return false
    end
    if not scheduler.combat_started then return false end
    local node = MatrixSession.current_node(state)
    if not node or state.phase ~= "node" then return false end

    if scheduler.pending_attack then
        if (scheduler.reflecting or (state.rebound or 0) > 0)
            and MatrixPrograms.advance_rebound(state, scheduler, ctx) then
            return true, scheduler.pending_attack ~= nil
        end
        local active, _, phase_changed =
            MatrixIcScheduler.advance_attack_animation(
                scheduler, function()
                    return resolve_pending_ic_attack(st, scheduler)
                end)
        if not active then
            scheduler.pending_attack = nil
        end
        return active or phase_changed, active or st.matrix_dump ~= nil
    end

    local miss_dodge_tail_expires = scheduler.miss_dodge_tail_frames == 1
    if not MatrixIcScheduler.tick(scheduler, node, state.alert) then
        return miss_dodge_tail_expires
    end
    -- Resolve the armed live IC independently of HUD analysis.
    local ic_type = MatrixRules.ic_type(node, state.alert, true, true)
    if ic_type == MatrixRules.NO_IC or ic_type == MatrixRules.UNSEEN then
        MatrixIcScheduler.stop_combat(scheduler)
        return true
    end

    local kind = MatrixCombat.ic_kind(node.ic_code, state.alert)
    local game = ctx.game
    local record = game.deck_record()
    local slots = game.deck_slots()
    local party = game.party()
    local runner = party and party[game.active_slot()]
    if type(record) ~= "table" or type(slots) ~= "table" or
       type(runner) ~= "table" or type(game.roll_successes) ~= "function" then
        return false
    end

    local persona, deck = record.persona or {}, opposed_deck(record)
    deck.hardening, deck.persona = record.hardening or 0, record.persona_condition or 0
    deck.bod, deck.masking, deck.sensor = persona[0] or 0, persona[2] or 0, persona[3] or 0
    local decker = decker_of(runner)
    local world = MatrixSession.world_state(game)
    world.karma_counter = world.karma_counter or 0
    world.passive_ic_counter = world.passive_ic_counter or 0
    local action_state = new_combat_state(state, world, scheduler)
    local roll = roller(game)
    if kind == "passive" then
        local result = MatrixCombat.passive_step(
            deck, decker, node, action_state, roll)
        local previous = state.alert
        world.passive_ic_counter = action_state.passive
        state.alert = action_state.alert
        if type(result) == "table" then
            if result.overload then
                st.matrix_transition = MatrixRules.new_exit_transition(false)
            elseif result.raised then
                play_alert_sound(ctx, state.alert, previous)
            end
            if not result.reencounter then MatrixIcScheduler.stop_combat(scheduler) end
        end
    elseif kind == "attack" then
        -- 0x1A396 starts the 0x1A54E attack only on a positive 0x56268 roll.
        local hits = MatrixCombat.ic_attack_hits(deck, node, action_state, roll)
        scheduler.pending_attack = hits > 0 and {
            game = game, record = record, slots = slots, party = party,
            runner = runner, deck = deck, decker = decker, node = node,
            action_state = action_state, world = world, hits = hits,
        } or nil
        if hits > 0 then MatrixIcScheduler.begin_attack_animation(scheduler) end
    elseif kind == "trace" then
        local trace_state = MatrixCombat.trace_step(
            deck, node, action_state, roll)
        scheduler.trace_on = action_state.trace_on
        scheduler.trace_left = action_state.trace_left
        if trace_state ~= "none" then
            MatrixIcScheduler.begin_action(scheduler)
        end
    end

    scheduler.last_action_kind = kind
    scheduler.last_ic_type = ic_type
    world.karma_counter = action_state.karma_counter
    MatrixSession.commit_world_state(game, world)
    return true, scheduler.pending_attack ~= nil
end

local function advance_matrix_frame(st, ctx, allow_combat_actions)
    local state = st.matrix_state
    state.realtime_frame = (state.realtime_frame or 0) + 1
    local changed, failed_program = MatrixRules.advance_program_refresh(state.program_refresh), state.world_effect_animation and state.world_effect_animation.failed_program_frame ~= nil
    if failed_program then
        local effect_changed, slot = MatrixSession.advance_world_effect_frame(state)
        changed = changed or effect_changed
        if slot ~= nil then
            local record, slots = ctx.game.deck_record(), ctx.game.deck_slots()
            DeckRules.unload(record, slots, slot)
            changed = commit_deck(st, ctx, record, slots)
        end
    end
    local ic_changed = allow_combat_actions ~= false and advance_ic_turn(st, ctx) or false
    if state.defenses then
        local record, slots = ctx.game.deck_record(), ctx.game.deck_slots()
        ic_scheduler_for(state)
        if MatrixPrograms.advance_defenses(state, record, slots) then
            changed = commit_deck(st, ctx, record, slots)
        end
    end
    if allow_combat_actions ~= false and st.pending_bypass then advance_bypass(st, ctx) end
    if allow_combat_actions ~= false and st.pending_combat_program then advance_combat_program(st, ctx) end
    local visuals_changed = MatrixSession.advance_ic_visuals(state)
    local exit_changed = MatrixSession.advance_ic_exit(state, ctx.game)
    return changed or ic_changed or visuals_changed or exit_changed or failed_program or st.arrival_view_frames ~= nil, failed_program
end
local function service_program_loading(st, ctx)
    local state = st.matrix_state
    if not MatrixSession.is_online(state) then return false end
    local slots = ctx.game.deck_slots()
    if not MatrixSession.advance_program_loading(state, slots) then
        return false
    end
    ctx.game.deck_commit(ctx.game.deck_record(), slots)
    return true
end

local function show_random_alert(st, ctx)
    local state = st.matrix_state
    local random_bound = ctx.game.matrix_alert_random_bound or
                         ctx.game.source_random_bound
    if not random_bound then return false end
    if not NodeActions.random_alert(state, function(bound)
        return random_bound(bound)
    end) then
        return false
    end
    local previous = state.alert
    local alert, overload = MatrixRules.raise_alert(
        previous, 1, state.overload_armed)
    state.alert = alert
    -- Alert changes preserve the activity gate; overload has no alert sound (ROM 0x54A8E).
    if not overload then play_alert_sound(ctx, alert, previous) end

    if overload then
        st.matrix_message_kind = nil
        st.matrix_message = nil
        st.message_delay_frames = nil
        st.matrix_transition = MatrixRules.new_exit_transition(false)
    else
        st.matrix_message_kind = "system_alert"
        st.matrix_message =
            MatrixText.resolve(E.MatrixMessageId.SYSTEM_ALERT)
        st.message_delay_frames = MatrixRules.ALERT_MESSAGE_WAIT_FRAMES
    end
    repaint(st, ctx)
    return true
end

-- Rebuild the node before consuming the random notice roll (ROM 0x546CC).
local function rebuild_node_view(st, ctx)
    -- Each outer redraw resets node-action selection (ROM 0x5482C); random alert (0x547D4) runs only post-IC.
    st.row = 0
    repaint(st, ctx)
    if not MatrixSession.current_node_has_live_ic(st.matrix_state) then show_random_alert(st, ctx) end
end
-- 0x53126 stop-all followed by play_music 0x530EA (hosts may omit audio).
local function switch_music(st, ctx, music_id)
    if not st.traversal_view or st.matrix_music_id == music_id then return end
    st.matrix_music_id = music_id
    if ctx.stop_music then ctx.stop_music() end
    if ctx.music then ctx.music(music_id) end
end

function M.new(args)
    return { matrix_state = args.matrix_state or MatrixSession.current_state(),
             system_id = args.system_id,
             node_id = args.node_id,
             previous_node_id = args.previous_node_id,
             node_ic_condition = args.node_ic_condition,
             crashed_ic_nodes = args.crashed_ic_nodes,
             node_analysis_level = args.node_analysis_level,
             return_to_field = args.return_to_field == true,
             traversal_view = args.traversal_view == true,
             row = 0, title = "Matrix", text = "", labels = {} }
end

function M.enter(st, ctx)
    st.matrix_state = st.matrix_state or MatrixSession.current_state()
    if not st.matrix_state then
        if type(st.system_id) == "number" and st.system_id % 1 == 0 and
           st.system_id >= 0 and st.system_id <= 24 then
            local world = MatrixSession.world_state(ctx.game)
            local started, matrix_state = MatrixSession.begin(
                st.system_id, world.field and world.field.alarm,
                st.node_id, st.node_ic_condition,
                world_effect_gate_negative(ctx.game),
                st.node_analysis_level, world.map_knowledge,
                st.previous_node_id, st.crashed_ic_nodes)
            if started then
                st.matrix_state = matrix_state
                MatrixSession.commit_map_knowledge(ctx.game, matrix_state)
            end
        end
    end
    if not MatrixSession.is_online(st.matrix_state) then
        return { transition = T.POP, result = {} }
    end
    ic_scheduler_for(st.matrix_state)
    if st.traversal_view then
        -- Matrix world entry replaces field music (ROM 0x17656).
        switch_music(st, ctx, E.MusicId.MATRIX)
        st.world_entry_pending = MatrixSession.begin_world_entry(
            st.matrix_state, world_effect_gate_negative(ctx.game))
        if st.world_entry_pending then
            update_deck_view(st, ctx)
            repaint(st, ctx)
            return
        end
    end
    -- ROM 0x54662 exposes full node detail after 0x1ADE6's entry sequence.
    if st.node_analysis_level == nil then MatrixSession.reveal_node_without_ic(st.matrix_state, ctx.game) end
    if st.traversal_view then
        update_deck_view(st, ctx)
    end
    rebuild_node_view(st, ctx)
end
local function open_deck(st, ctx)
    if st.traversal_view and not MatrixSession.current_node_has_live_ic(st.matrix_state) then
        -- 0x1B150 stop-all, 0x1B15A play_music(DECK_MENU) before 0x1822C.
        switch_music(st, ctx, E.MusicId.DECK_MENU)
    end
    return { transition = T.PUSH, screen = E.MenuScreen.CYBERDECK,
             args = { system_id = st.system_id, matrix_session = true,
                      return_to_node_action = true,
                      return_to_field = st.return_to_field,
                      traversal_view = st.traversal_view,
                      matrix_state = st.matrix_state } }
end

local function action_succeeds(st, ctx)
    local state = st.matrix_state
    local node = MatrixSession.current_node(state)
    local game = ctx.game
    local party = game.party()
    local runner = party[game.active_slot()]
    if not node or not runner then return false end
    local deck = game.deck_record()
    return NodeActions.gate_runner_action(
        runner, deck, state.mode, node, state,
        roller(game))
end

local function show_message(st, message_id, ctx)
    if st.transfer_return_row ~= nil then
        st.row = st.transfer_return_row
        st.transfer_return_row = nil
    end
    st.transfer = nil
    st.matrix_message = MatrixText.resolve(message_id)
    repaint(st, ctx)
end
local function show_file_prompt(st, file, ctx)
    st.matrix_message = nil
    st.transfer = { phase = "confirm", file = file, choice = 0 }
    repaint(st, ctx)
end

local function start_transfer(st, ctx)
    local game = ctx.game
    local node = MatrixSession.current_node(st.matrix_state)
    local world = MatrixSession.world_state(game)
    -- The Yes/No cursor must not replace the retained Transfer Data selection.
    st.transfer_return_row = st.row
    local result = NodeActions.begin_search(
        world.run, node, st.system_id)
    st.matrix_message = nil
    if result then
        if result.message_id == NodeActions.MESSAGE_ID.UPLOAD_DONE then
            MatrixSession.commit_world_state(game, world)
            show_message(st, result.message_id, ctx)
        else
            show_file_prompt(st, result.file, ctx)
        end
        return
    end

    -- Search emits four dots at 21-tick intervals, then waits ten ticks (ROM 0x54D3A).
    st.transfer = {
        phase = "search",
        frames = NodeActions.SEARCH_DOT_INTERVAL_FRAMES,
                    dots = 0, return_row = st.transfer_return_row }
    repaint(st, ctx)
end
local function finish_transfer_search(st, ctx)
    local game = ctx.game
    local node = MatrixSession.current_node(st.matrix_state)
    local world = MatrixSession.world_state(game)
    local special = world.datastore
    if special then
        special.system_key = MatrixRunCatalog.special_system_keys[st.system_id]
    end
    local party = game.party()
    local runner = party[game.active_slot()]
    local deck = game.deck_record()
    local result = NodeActions.finish_search(
        node, runner, deck, special,
        function(bound) return game.source_random_bound(bound) end)
    if result.file then
        show_file_prompt(st, result.file, ctx)
    else
        if result.story then MatrixSession.commit_world_state(game, world) end
        show_message(st,
            result.message_id or NodeActions.MESSAGE_ID.NOTHING, ctx)
    end
end

local function advance_transfer_search(st, ctx)
    local transfer = st.transfer
    transfer.frames = transfer.frames - 1
    if transfer.frames > 0 then return end
    if transfer.dots < 4 then
        transfer.dots = transfer.dots + 1
        transfer.frames = transfer.dots < 4 and
                          NodeActions.SEARCH_DOT_INTERVAL_FRAMES or
                          NodeActions.SEARCH_FINAL_PAUSE_FRAMES
        repaint(st, ctx)
        return
    end
    finish_transfer_search(st, ctx)
end
local function store_transfer_file(st, ctx)
    local game = ctx.game
    local transfer = st.transfer
    local world = MatrixSession.world_state(game)
    local record = game.deck_record()
    local slots = game.deck_slots()
    local slot, message_id = NodeActions.store(
        record, world.run, MatrixSession.current_node(st.matrix_state),
        transfer.file,
        function(bound) return game.source_random_bound(bound) end)
    if slot ~= nil then
        game.deck_commit(record, slots)
        if transfer.file.run_objective then
            MatrixSession.commit_world_state(game, world)
        end
    end
    show_message(st, message_id, ctx)
end

local function advance_transfer(st, events, ctx)
    local transfer = st.transfer
    if transfer.phase == "search" then
        advance_transfer_search(st, ctx)
        return true
    end
    if events & (P.UP | P.DOWN) ~= 0 then
        transfer.choice = 1 - transfer.choice
        st.row = transfer.choice
        repaint(st, ctx)
    elseif events & P.A ~= 0 then
        if transfer.choice == 1 then
            show_message(st, NodeActions.MESSAGE_ID.DOWNLOAD_CANCELLED, ctx)
        else
            store_transfer_file(st, ctx)
        end
    end
    return true
end

local function advance_matrix_transition(st, ctx)
    local transition = st.matrix_transition
    local play_logout_sound, complete =
        MatrixRules.advance_exit_transition(transition)
    if play_logout_sound then ctx.sound(MatrixRules.LOGOUT_SOUND) end
    if complete then
        st.matrix_transition = nil
        if transition.exit_when_complete then
            MatrixSession.finish(st.matrix_state)
            return { transition = T.EXIT,
                     result = {
                         matrix_crash = true,
                         matrix_logout_transition_complete = true,
                     } }
        end
        st.matrix_message_kind = "system_overload"
        st.matrix_message =
            MatrixText.resolve(E.MatrixMessageId.SYSTEM_OVERLOAD)
        st.message_delay_frames = MatrixRules.OVERLOAD_MESSAGE_WAIT_FRAMES
        refresh(st)
    end
    ctx.redraw(R.FULL)
    return nil
end

local function advance_persona_dump(st, ctx)
    local dump = st.matrix_dump
    local scheduler = ic_scheduler_for(st.matrix_state)
    advance_matrix_frame(st, ctx, false)
    if scheduler.pending_attack and not MatrixIcScheduler.advance_attack_animation(scheduler) then scheduler.pending_attack = nil end
    dump.frame = dump.frame + 1
    dump.frames = dump.frames - 1
    if dump.frames > 0 then
        repaint(st, ctx)
        return
    end
    if dump.phase ~= E.MatrixIcDumpPhase.BLACK then
        dump.phase = dump.phase == E.MatrixIcDumpPhase.STATIC_NOISE and E.MatrixIcDumpPhase.STATIC_HOLD or E.MatrixIcDumpPhase.BLACK
        dump.frames = dump.phase == E.MatrixIcDumpPhase.STATIC_HOLD and E.MatrixIcDumpFrames.STATIC_HOLD or E.MatrixIcDumpFrames.BLACK
        repaint(st, ctx)
        return
    end
    MatrixSession.finish(st.matrix_state)
    return {
        transition = T.EXIT,
        result = {
            matrix_crash = true,
            matrix_dump_complete = true,
            matrix_logout_transition_complete = true,
        },
    }
end

function M.input(st, events, ctx)
    local state = st.matrix_state
    local game = ctx.game
    if not MatrixSession.is_online(state) then
        return { transition = T.POP, result = {} }
    end
    if st.matrix_dump then
        return advance_persona_dump(st, ctx)
    end
    local changed, failed_program = advance_matrix_frame(st, ctx)
    if changed then repaint(st, ctx) end
    if failed_program then return end
    if st.matrix_dump or state.ic_exit then return end
    if st.traversal_view and st.world_entry_pending then
        local entry_phase = state.world_entry and state.world_entry.phase
        if MatrixSession.advance_world_entry(state) then
            local next_phase = state.world_entry and state.world_entry.phase
            if entry_phase == "motion" and next_phase == "motion" then
                MatrixSession.advance_world_effect_frame(state)
            end
            if next_phase == "settled" then
                st.world_entry_pending = false
                MatrixSession.reveal_node_without_ic(state, game)
                -- Longplay f4830: retain the finished world view until menu handoff.
                switch_music(st, ctx, MatrixSession.current_node_has_live_ic(state) and
                             E.MusicId.MATRIX or E.MusicId.NODE_MENU)
                if not MatrixSession.current_node_has_live_ic(state) then
                    local timeline = EntryProfiles.hop_timeline
                    st.arrival_view_frames = state.world_entry.is_hop and (timeline.dive_frames + timeline.wipe_frames) or 1
                end
                -- After entry completes, build the node before probing notices (ROM 0x1ADE6).
                rebuild_node_view(st, ctx)
            else
                repaint(st, ctx)
            end
            return
        end
        st.world_entry_pending = false
    end
    if st.arrival_view_frames then
        st.arrival_view_frames = st.arrival_view_frames - 1
        if st.arrival_view_frames > 0 then return end
        st.arrival_view_frames = nil
        repaint(st, ctx)
        return
    end
    if service_program_loading(st, ctx) then
        update_deck_view(st, ctx)
        repaint(st, ctx)
    end
    if state.analyze_transition then
        advance_analyze(st, ctx)
        return
    end
    if st.matrix_transition then
        return advance_matrix_transition(st, ctx)
    end
    if st.transfer then
        advance_transfer(st, events, ctx)
        return
    end
    if st.shutdown then
        st.shutdown.frames = st.shutdown.frames - 1
        if st.shutdown.frames > 0 then return end
        st.shutdown.index = st.shutdown.index + 1
        local next_value = st.shutdown.values[st.shutdown.index]
        if next_value == nil then
            -- Forced logout shares overload's fade and display handoff (ROM 0x54B34).
            st.shutdown = nil
            st.matrix_transition = MatrixRules.new_exit_transition(true)
            ctx.redraw(R.FULL)
            return
        end
        st.shutdown.frames = st.shutdown.step
        st.matrix_countdown = next_value
        repaint(st, ctx)
        return
    end
    if st.matrix_message then
        if st.message_delay_frames and st.message_delay_frames > 0 then
            st.message_delay_frames = st.message_delay_frames - 1
            return
        end
        if events & P.EDGES ~= 0 then
            local message_kind = st.matrix_message_kind
            st.matrix_message = nil
            st.matrix_message_kind = nil
            st.message_delay_frames = nil
            if message_kind == "system_overload" then
                MatrixSession.finish(state)
                return { transition = T.EXIT,
                         result = {
                             matrix_overload = true,
                             matrix_logout_transition_complete = true,
                         } }
            elseif message_kind == "system_alert" then
                -- Returning from a notice reuses the node without a second random draw (ROM 0x54A8E).
                repaint(st, ctx)
            else
                rebuild_node_view(st, ctx)
            end
        end
        return
    end
    if events & P.START ~= 0 and
       (state.phase == "link_select" or state.phase == "goto") then
        -- Start cancels map selection unless movement is forced (ROM 0x53704).
        if not state.forced_map and
           MatrixSession.cancel_node_selection(state) then
            repaint(st, ctx)
        end
        return
    end
    if events & P.START ~= 0 then return open_deck(st, ctx) end
    if state.phase == "node" then
        if MatrixSession.current_node_has_live_ic(state) then
            -- Live IC restricts input to program selection and execution.
            if events & (P.LEFT | P.RIGHT) ~= 0 then
                local record = game.deck_record()
                local slots = game.deck_slots()
                if type(record) ~= "table" or
                   type(record.active) ~= "table" or
                   type(slots) ~= "table" then
                    return
                end
                if MatrixSession.step_program_slot(
                        state, events & P.RIGHT ~= 0,
                        record.active, slots) then
                    commit_deck(st, ctx, record, slots)
                end
                return
            end
            if start_combat_program(st, events, ctx) then return end
            if start_analyze(st, events, ctx) then return end
            if start_bypass(st, events, ctx) then return end
            return
        end

        local action_count = #MatrixSession.node_actions(state)
        if action_count > 0 and events & P.UP ~= 0 then
            st.row = (st.row - 1) % action_count
            ctx.redraw(R.SUBMENU)
            return
        elseif action_count > 0 and events & P.DOWN ~= 0 then
            st.row = (st.row + 1) % action_count
            ctx.redraw(R.SUBMENU)
            return
        end
        if events & CONFIRM ~= 0 then
            local action = MatrixSession.node_actions(state)[st.row + 1]
            if action and GATED_ACTIONS[action.id] then
                -- The shared action gate performs the only runner roll (ROM 0x548A0).
                if action_succeeds(st, ctx) then
                    local navigated = MatrixSession.select_node_action(
                        state, action.id)
                    if not navigated and (action.id == "cancel_alert" or action.id == "lockout") then
                        st.matrix_message = MatrixText.resolve(
                            NodeActions[action.id](state).message_id)
                    elseif not navigated and action.id == "crash_system" then
                        -- The host commits the rule's updated run and field facts.
                        local world = MatrixSession.world_state(game)
                        world.field = world.field or {}
                        local result = NodeActions.crash_system(
                            world.run, world.field, world.actors)
                        publish_world_action(st, ctx, world, result)
                        st.shutdown = {
                            values = result.countdown,
                            step = result.step,
                            frames = result.step,
                            index = 1,
                        }
                        st.matrix_countdown = result.countdown[1]
                    elseif not navigated and action.id == "turn_off_node" then
                        local world = MatrixSession.world_state(game)
                        world.field = world.field or {}
                        world.actors = world.actors or {}
                        local result = NodeActions.turn_off_node(
                            MatrixSession.current_node(state), world.field,
                            world.actors)
                        publish_world_action(st, ctx, world, result)
                    elseif not navigated and action.id == "erase" then
                        local world = MatrixSession.world_state(game)
                        local result = NodeActions.erase(
                            world.run, MatrixSession.current_node(state),
                            st.system_id)
                        publish_world_action(st, ctx, world, result)
                    elseif not navigated and action.id == "transfer_data" then
                        start_transfer(st, ctx)
                    end
                else
                    st.matrix_message = MatrixText.resolve(
                        NodeActions.MESSAGE_ID.ACTION_FAILED)
                end
                repaint(st, ctx)
            end
        end
        return
    end

    if state.phase == "link_select" or state.phase == "goto" then
        local right = events & P.RIGHT ~= 0
        if right or events & P.LEFT ~= 0 then
            if state.phase == "link_select" then
                MatrixSession.step_link(state, right)
            else
                MatrixSession.step_goto(state, right)
            end
            repaint(st, ctx)
            return
        end
    end
    local held_map = {}
    for _, key in ipairs(MAP_VIEW_FIELDS) do held_map[key] = st[key] end
    if events & CONFIRM ~= 0 and
       MatrixSession.commit_node_selection(state) then
        MatrixSession.commit_map_knowledge(ctx.game, state)
        if st.traversal_view then
            st.world_entry_pending = MatrixSession.begin_world_entry(
                state, world_effect_gate_negative(ctx.game), true)
            if st.world_entry_pending then
                st.entry_map = held_map
                update_deck_view(st, ctx)
                st.row = 0
                repaint(st, ctx)
                return
            end
        end
        st.row = 0
        rebuild_node_view(st, ctx)
    end
end

function M.child_returned(st, child, result, ctx)
    if result and result.matrix_resumed then
        if st.traversal_view then
            switch_music(st, ctx, MatrixSession.current_node_has_live_ic(st.matrix_state) and
                         E.MusicId.MATRIX or E.MusicId.NODE_MENU)
            update_deck_view(st, ctx)
        end
        st.row = 0
        rebuild_node_view(st, ctx)
    end
end

return M
