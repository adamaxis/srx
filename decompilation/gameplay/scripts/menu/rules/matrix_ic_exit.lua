local Facts = require("data.matrix_ic_visuals")
local Phase, WinDerez = require("enums").MatrixIcExitPhase, Facts.win_derez
local M = {}
function M.new(frame, bypass) return { started_at = frame, bypass = bypass == true } end
function M.combat_active(exit, frame) return not exit or not exit.bypass and frame - exit.started_at < Facts.crash_first_frame - 1 end
function M.view(exit, frame)
    if not exit then return { phase = Phase.NONE, frame = 0 } end
    local elapsed = frame - exit.started_at
    local explosion = exit.bypass and 0 or Facts.crash_frames
    if elapsed <= explosion then return { phase = Phase.EXPLOSION, frame = elapsed } end
    elapsed = elapsed - explosion
    if elapsed <= WinDerez.last_scanline - WinDerez.first_scanline + 1 then return { phase = Phase.DIVE, frame = elapsed - 1, scanline = WinDerez.first_scanline + elapsed - 1, row_masks = exit.row_masks or {} } end
    return { phase = Phase.MENU, frame = 0 }
end
function M.advance(exit, frame, random_bound)
    local phase = M.view(exit, frame).phase
    if phase == Phase.MENU then return true
    elseif phase ~= Phase.DIVE then return false end
    local masks = {}
    for row = 0, WinDerez.band_rows - 1 do
        local bank = WinDerez.mask_banks[row // WinDerez.rows_per_mask_depth + 1]
        local index = random_bound(#bank // 2)
        masks[#masks + 1] = tonumber(bank:sub(index * 2 + 1, index * 2 + 2), 16)
    end
    exit.row_masks = masks
    return false
end
return M
