local E = require("enums")
local Frames = require("data.matrix_ic_attack_feedback")
local Art = require("data.matrix_persona_frames")
local M = {}

local function sprite_at(frames, frame)
    local sprite = frames[(frame or 0) + 1]
    if not sprite or sprite.sprite == nil then
        return { frame = -1, x = 0, y = 0, flip_x = false }
    end
    return { frame = sprite.sprite, x = sprite.x, y = sprite.y,
             flip_x = sprite.flip_x }
end

function M.view(scheduler)
    local view = { frame = -1, x = 0, y = 0, flip_x = false,
                   persona_pose = nil, persona_asset_frame = nil }
    if not scheduler then return view end
    if scheduler.action_phase == E.MatrixIcActionPhase.IC_FLASH then
        return sprite_at(Frames.flash, scheduler.action_phase_frame)
    end
    if scheduler.action_phase == E.MatrixIcActionPhase.PROJECTILE then
        return sprite_at(Frames.projectile, scheduler.action_phase_frame)
    end
    if scheduler.action_phase == E.MatrixIcActionPhase.DAMAGE and
       scheduler.action_phase_frame == 0 then
        return sprite_at({ Frames.impact }, 0)
    end
    if scheduler.action_phase == E.MatrixIcActionPhase.HIT_POSE then
        local asset = E.MatrixPersonaAsset.HIT_RECOIL
        local origin = Art.frames[asset]
        view.persona_pose = E.MatrixPersonaPose.HIT_RECOIL
        view.persona_asset_frame = asset
        view.persona_x = origin.x
        view.persona_y = origin.y
    end
    return view
end

return M
