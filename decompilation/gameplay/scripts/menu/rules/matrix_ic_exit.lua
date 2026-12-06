local Facts = require("data.matrix_ic_visuals")
local Entry = require("data.matrix_entry_profiles").hop_timeline
local Phase = require("enums").MatrixIcExitPhase
local M = {}
function M.new(frame, bypass) return { started_at = frame, bypass = bypass == true } end
function M.combat_active(exit, frame) return not exit or not exit.bypass and frame - exit.started_at < Facts.crash_first_frame - 1 end
function M.view(exit, frame)
    if not exit then return { phase = Phase.NONE, frame = 0 } end
    local elapsed = frame - exit.started_at
    local explosion = exit.bypass and 0 or Facts.crash_frames
    if elapsed <= explosion then return { phase = Phase.EXPLOSION, frame = elapsed } end
    elapsed = elapsed - explosion
    if elapsed <= Entry.dive_frames then return { phase = Phase.DIVE, frame = elapsed } end
    elapsed = elapsed - Entry.dive_frames
    if elapsed <= Entry.wipe_frames then return { phase = Phase.WIPE, frame = elapsed } end
    return { phase = Phase.MENU, frame = 0 }
end
return M
