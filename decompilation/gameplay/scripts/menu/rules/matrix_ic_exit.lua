local Facts = require("data.matrix_ic_visuals")
local Phase, WinDerez = require("enums").MatrixIcExitPhase, Facts.win_derez
local DerezFrames = WinDerez.last_scanline - WinDerez.first_scanline + 1 -- ROM 0x1D280..0x1D3EC increments from 0x70-0x1F through 0xAF.
local M = {}
function M.new(frame, bypass) return { started_at = frame, bypass = bypass == true } end
function M.combat_active(exit, frame) return not exit or not exit.bypass and frame - exit.started_at < Facts.crash_first_frame - 1 end
function M.view(exit, frame)
    if not exit then return { phase = Phase.NONE, frame = 0 } end
    local elapsed = frame - exit.started_at
    local explosion = exit.bypass and 0 or Facts.crash_frames
    if elapsed <= explosion then return { phase = Phase.EXPLOSION, frame = elapsed } end
    elapsed = elapsed - explosion
    if elapsed <= DerezFrames then return { phase = Phase.DIVE, frame = elapsed - 1, clip_top = WinDerez.first_scanline + elapsed - 1 + WinDerez.band_rows } end
    elapsed = elapsed - DerezFrames
    if elapsed <= WinDerez.black_frames then return { phase = Phase.WIPE, frame = elapsed } end
    return { phase = Phase.MENU, frame = 0 }
end
return M
