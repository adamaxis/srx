local Facts, M = require("data.matrix_ic_visuals"), {}
local Phase, WinDerez = require("enums").MatrixIcExitPhase, Facts.win_derez
function M.new(frame, bypass) return { started_at = frame, bypass = bypass == true } end
function M.combat_active(exit, frame) return not exit or not exit.bypass and frame - exit.started_at < Facts.crash_first_frame - 1 end
function M.view(exit, frame)
    if not exit then
        return { phase = Phase.NONE, frame = 0 }
    end
    local elapsed = frame - exit.started_at
    if elapsed <= (exit.bypass and 0 or Facts.crash_frames) then
        return { phase = Phase.EXPLOSION, frame = elapsed }
    end
    elapsed = elapsed - (exit.bypass and 0 or Facts.crash_frames)
    if elapsed <= WinDerez.last_scanline - WinDerez.first_scanline + 1 then
        return { phase = Phase.DIVE, frame = elapsed - 1, scanline = WinDerez.first_scanline + elapsed - 1, row_masks = exit.row_masks or {} }
    end
    return { phase = Phase.MENU, frame = 0 }
end
function M.advance(exit, frame, random_bound)
    if M.view(exit, frame).phase == Phase.DIVE then
        exit.row_masks = {}
        for row = 0, WinDerez.band_rows - 1 do
            local index = random_bound(#WinDerez.mask_banks[row // WinDerez.rows_per_mask_depth + 1] // 2)
            exit.row_masks[row + 1] = tonumber(WinDerez.mask_banks[row // WinDerez.rows_per_mask_depth + 1]:sub(index * 2 + 1, index * 2 + 2), 16)
        end
    end
    return M.view(exit, frame).phase == Phase.MENU
end
return M
