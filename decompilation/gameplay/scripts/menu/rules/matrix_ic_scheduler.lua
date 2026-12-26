-- Lua-owned Matrix IC turn clock. FFDF84 gates startup; FFE076 gates the
-- interval clock while an IC action is active.
local E = require("enums")
local MatrixCombat = require("menu.rules.matrix_combat")
local M = {}

M.IDLE_PHASE = E.MatrixIcActionPhase.IDLE

function M.new()
    return {
        combat_started = false,
        interval_frames = 0,
        action_phase = E.MatrixIcActionPhase.IDLE,
        action_frames_remaining = 0,
    }
end

-- The ROM t_kdmg trace arms on the first program result (f456); its first IC turn is f697.
function M.start_encounter(state)
    if state.combat_started then return false end
    state.combat_started = true
    state.interval_frames = 0
    state.action_phase = E.MatrixIcActionPhase.IDLE
    state.action_frames_remaining = 0
    state.miss_dodge_tail_frames = 0
    return true
end

function M.stop_combat(state)
    state.combat_started = false
    state.interval_frames = 0
    state.action_phase = E.MatrixIcActionPhase.IDLE
    state.action_frames_remaining = 0
    state.miss_dodge_tail_frames = 0
end

-- Advance one Matrix-screen VBlank. `true` means an IC action is due this
-- frame; dispatch and its kind-specific resolution remain with the caller.
function M.tick(state, node, alert)
    if not state.combat_started then return false end
    if state.action_phase ~= E.MatrixIcActionPhase.IDLE then
        state.action_frames_remaining = state.action_frames_remaining - 1
        if state.action_frames_remaining <= 0 then
            state.action_frames_remaining = 0
            state.action_phase = E.MatrixIcActionPhase.IDLE
        end
        return false
    end

    state.miss_dodge_tail_frames = math.max(0, (state.miss_dodge_tail_frames or 0) - 1)

    state.interval_frames = state.interval_frames + 1
    local interval = MatrixCombat.ic_interval(node, alert)
    if state.interval_frames <= interval then return false end
    state.interval_frames = 0
    state.actions_started = (state.actions_started or 0) + 1
    return true
end

-- The scheduler's action gate is active for the observed 77-frame r5 turn
-- span; goal 02 will advance the individual FFE076 visual phases.
function M.begin_action(state)
    state.action_phase = E.MatrixIcActionPhase.IC_FLASH
    state.action_frames_remaining =
        E.MatrixIcSchedulerValue.ACTIVE_ACTION_FRAMES
end

-- ROM FFE076's attack animation branches after the projectile: a hit runs
-- the damage and persona-pose phases; a miss runs the shorter return phase.
function M.begin_attack_animation(state)
    state.reflecting = nil
    state.action_phase = E.MatrixIcActionPhase.IC_FLASH
    state.action_frames_remaining = E.MatrixIcPhaseFrames.IC_FLASH
    state.action_phase_frame = 0
    state.miss_dodge_tail_frames = 0
end

-- Advance one VBlank and return (active, phase, phase_changed). The phase-3
-- boundary invokes the caller's resolver to apply IC damage on that frame.
function M.advance_attack_animation(state, resolve_attack)
    local phase = state.action_phase
    if phase == E.MatrixIcActionPhase.IDLE then
        return false, phase, false
    end

    state.action_frames_remaining = state.action_frames_remaining - 1
    if state.action_frames_remaining > 0 then
        state.action_phase_frame = state.action_phase_frame + 1
        return true, phase, false
    end

    state.action_phase_frame = 0
    if phase == E.MatrixIcActionPhase.IC_FLASH then
        state.action_phase = E.MatrixIcActionPhase.PROJECTILE
        state.action_frames_remaining = E.MatrixIcPhaseFrames.PROJECTILE
    elseif phase == E.MatrixIcActionPhase.PROJECTILE then
        local hit, event = resolve_attack()
        state.attack_event = event
        if hit == true then
            state.action_phase = E.MatrixIcActionPhase.DAMAGE
            state.action_frames_remaining = E.MatrixIcPhaseFrames.DAMAGE
        else
            state.action_phase = E.MatrixIcActionPhase.MISS_RETURN
            state.action_frames_remaining = E.MatrixIcPhaseFrames.MISS_RETURN
        end
    elseif phase == E.MatrixIcActionPhase.DAMAGE then
        state.action_phase = E.MatrixIcActionPhase.HIT_POSE
        state.action_frames_remaining = E.MatrixIcPhaseFrames.HIT_POSE
    else
        state.action_phase = E.MatrixIcActionPhase.IDLE
        state.action_frames_remaining = 0
        state.miss_dodge_tail_frames = phase == E.MatrixIcActionPhase.MISS_RETURN and E.MatrixIcPhaseFrames.MISS_DODGE_TAIL or 0
        state.attack_event = nil
    end
    return state.action_phase ~= E.MatrixIcActionPhase.IDLE,
           state.action_phase, true
end

function M.for_state(state)
    local scheduler = state.ic_scheduler
    if type(scheduler) ~= "table" or
       scheduler.node_id ~= state.current_node then
        local previous = scheduler
        scheduler = M.new()
        scheduler.shield = type(previous) == "table" and previous.shield or nil
        scheduler.node_id = state.current_node
        state.ic_scheduler = scheduler
    end
    return scheduler
end

return M
