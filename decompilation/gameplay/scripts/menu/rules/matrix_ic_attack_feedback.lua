local E = require("enums"); local Frames = require("data.matrix_ic_attack_feedback"); local Art = require("data.matrix_persona_frames"); local M = {}
local function sprite_at(row) return row and row[1] and { frame = row[1], x = row[2], y = row[3], flip_x = row[4] } or { frame = -1, x = 0, y = 0, flip_x = false } end
local function dump_overlay_visible(frame) for _, interval in ipairs(Art.dump_overlay.intervals) do if frame >= interval.first and frame <= interval.last then return true end end; return false end
function M.view(scheduler, condition, initial_condition, dump_phase, dump_frame) local phase, frame = scheduler and scheduler.action_phase, scheduler and scheduler.action_phase_frame or 0; local rows = phase == E.MatrixIcActionPhase.IC_FLASH and Frames.flash or phase == E.MatrixIcActionPhase.PROJECTILE and Frames.projectile; local damaged = type(condition) == "number" and type(initial_condition) == "number" and condition < initial_condition
    if rows then return sprite_at(rows[frame + 1]) end
    if phase == E.MatrixIcActionPhase.DAMAGE and frame == 0 then return sprite_at(Frames.impact) end
    local dumping = (dump_phase == E.MatrixIcDumpPhase.STATIC_NOISE or dump_phase == E.MatrixIcDumpPhase.STATIC_HOLD) and dump_frame >= 2
    if (phase == E.MatrixIcActionPhase.IDLE and damaged) or dumping then local asset = dumping and dump_overlay_visible(dump_frame) and E.MatrixPersonaAsset.DUMP_STATIC_OVERLAY or E.MatrixPersonaAsset.DAMAGED_IDLE; local origin = Art.frames[asset]; return { frame = -1, x = 0, y = 0, flip_x = false, persona_pose = E.MatrixPersonaPose.DAMAGED_IDLE, persona_asset_frame = asset, persona_x = origin.x, persona_y = origin.y } end
    if phase == E.MatrixIcActionPhase.HIT_POSE then local asset = E.MatrixPersonaAsset.HIT_RECOIL; local origin = Art.frames[asset]; return { frame = -1, x = 0, y = 0, flip_x = false, persona_pose = E.MatrixPersonaPose.HIT_RECOIL, persona_asset_frame = asset, persona_x = origin.x, persona_y = origin.y } end
    return sprite_at(nil)
end; return M
