local E = require("enums"); local Frames = require("data.matrix_ic_attack_feedback"); local Art = require("data.matrix_persona_frames"); local M = {}
local function sprite_at(row) return row and row[1] and { frame = row[1], x = row[2], y = row[3], flip_x = row[4] } or { frame = -1, x = 0, y = 0, flip_x = false } end
local function dump_overlay_visible(frame) for _, interval in ipairs(Art.dump_overlay.intervals) do if frame >= interval.first and frame <= interval.last then return true end end; return false end
function M.hud_visible(dump_phase, dump_frame) local phase = E.MatrixIcDumpPhase; return dump_phase == phase.NONE or (dump_phase == phase.STATIC_NOISE or dump_phase == phase.STATIC_HOLD) and (dump_frame or 0) < Frames.dump_hud.hidden_from_frame end; function M.plane_a_spark(scheduler) local effect, p, d = Frames.plane_a_spark, E.MatrixIcActionPhase, E.MatrixIcPhaseFrames; local none = E.MatrixPlaneATileEffectFrame.NONE; if not scheduler or scheduler.actions_started ~= 1 then return none, effect.x, effect.y end; local phase, frame = scheduler.action_phase, scheduler.action_phase_frame or 0; local age = (phase == p.IC_FLASH and frame) or (phase == p.PROJECTILE and d.IC_FLASH + frame) or (phase == p.DAMAGE and d.IC_FLASH + d.PROJECTILE + frame) or (phase == p.HIT_POSE and d.IC_FLASH + d.PROJECTILE + d.DAMAGE + frame) or (phase == p.IDLE and d.IC_FLASH + d.PROJECTILE + d.DAMAGE + d.HIT_POSE + (scheduler.interval_frames or 0)); if age then for _, burst in ipairs(effect.first_attack_ages) do local index = age - burst.first + 1; if index >= 1 and index <= #burst.frames then return burst.frames[index], effect.x, effect.y end end end; return none, effect.x, effect.y end
function M.view(scheduler, condition, initial_condition, dump_phase, dump_frame) local phase, frame = scheduler and scheduler.action_phase, scheduler and scheduler.action_phase_frame or 0; local rows = phase == E.MatrixIcActionPhase.IC_FLASH and Frames.flash or phase == E.MatrixIcActionPhase.PROJECTILE and Frames.projectile; local damaged = type(condition) == "number" and type(initial_condition) == "number" and condition < initial_condition
    if scheduler and scheduler.reflecting then
        -- The reflected projectile travels back toward the IC (ROM 0x1A770).
        local origin = Frames.projectile[24]
        local elapsed = frame + 1
        local sprite = Frames.projectile[(frame % #Frames.projectile) + 1]
        return {
            frame = sprite[1],
            x = origin[2] - (elapsed * 2) // 16,
            y = origin[3] - (elapsed * 14) // 16,
            flip_x = not sprite[4],
        }
    end
    local dodge = phase == E.MatrixIcActionPhase.MISS_RETURN and frame >= Frames.miss_dodge.first_frame or phase == E.MatrixIcActionPhase.IDLE and (scheduler.miss_dodge_tail_frames or 0) > 0
    if phase == E.MatrixIcActionPhase.MISS_RETURN and frame < Frames.miss_attack.frames then
        local effect = sprite_at({ Frames.miss_attack.sprite, Frames.miss_attack.x, Frames.miss_attack.y, false })
        if dodge then effect.persona_pose, effect.persona_asset_frame = E.MatrixPersonaPose.DODGE, Frames.miss_dodge.asset; effect.persona_x, effect.persona_y = Art.frames[Frames.miss_dodge.asset].x, Art.frames[Frames.miss_dodge.asset].y end
        return effect
    end
    if rows then return sprite_at(rows[frame + 1]) end
    if dodge then return { frame = -1, x = 0, y = 0, flip_x = false, persona_pose = E.MatrixPersonaPose.DODGE, persona_asset_frame = Frames.miss_dodge.asset, persona_x = Art.frames[Frames.miss_dodge.asset].x, persona_y = Art.frames[Frames.miss_dodge.asset].y } end
    if phase == E.MatrixIcActionPhase.DAMAGE and frame == 0 then return sprite_at(condition == E.MatrixPersonaCondition.DEFEATED and Frames.impact.defeated or Frames.impact.live) end
    local dumping = (dump_phase == E.MatrixIcDumpPhase.STATIC_NOISE or dump_phase == E.MatrixIcDumpPhase.STATIC_HOLD) and dump_frame >= 2
    if (phase == E.MatrixIcActionPhase.IDLE and damaged) or dumping then local asset = dumping and dump_overlay_visible(dump_frame) and E.MatrixPersonaAsset.DUMP_STATIC_OVERLAY or E.MatrixPersonaAsset.DAMAGED_IDLE; local origin = Art.frames[asset]; return { frame = -1, x = 0, y = 0, flip_x = false, persona_pose = E.MatrixPersonaPose.DAMAGED_IDLE, persona_asset_frame = asset, persona_x = origin.x, persona_y = origin.y } end
    if phase == E.MatrixIcActionPhase.HIT_POSE then local asset = E.MatrixPersonaAsset.HIT_RECOIL; local origin = Art.frames[asset]; return { frame = -1, x = 0, y = 0, flip_x = false, persona_pose = E.MatrixPersonaPose.HIT_RECOIL, persona_asset_frame = asset, persona_x = origin.x, persona_y = origin.y } end
    return sprite_at(nil) end; return M
