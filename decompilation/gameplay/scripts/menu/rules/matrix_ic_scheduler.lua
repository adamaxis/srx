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

-- The ROM arms FFDF84 only after the first program result.
function M.program_result(state)
    if state.combat_started then return false end
    state.combat_started = true
    state.interval_frames = 0
    state.action_phase = E.MatrixIcActionPhase.IDLE
    state.action_frames_remaining = 0
    return true
end

function M.stop_combat(state)
    state.combat_started = false
    state.interval_frames = 0
    state.action_phase = E.MatrixIcActionPhase.IDLE
    state.action_frames_remaining = 0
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

    state.interval_frames = state.interval_frames + 1
    local interval = MatrixCombat.ic_interval(node, alert)
    if state.interval_frames < interval then return false end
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

return M
