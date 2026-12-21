local E = require("enums")
local Facts = require("data.matrix_program_animations"); local Art = require("data.matrix_persona_frames"); local DefenseTrack = {}; do local f = 17; for x, y in Facts.defense_shuriken:gmatch("(%d+),(%d+)") do DefenseTrack[f] = { asset = f == 17 and E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_LARGE or f <= 20 and E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_MEDIUM or f <= 33 and E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_SLIM or E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_SMALL, x = tonumber(x), y = tonumber(y) }; f = f + 1 end end
local M = {}
function M.profile(program, mode) return mode == nil and Facts[program] or Facts[program].result_frames_by_mode and Facts[program].result_frames_by_mode[mode] or Facts[program].result_frame end
function M.begin(state, program)
    state.program_animation = { program = program, started_at = state.realtime_frame or 0 }
end
function M.view(state, base_pose, entry_frame, dive_frame)
    local A, animation = E.MatrixPersonaAsset, state.program_animation
    local frame = animation and (state.realtime_frame or 0) - animation.started_at or -1
    local profile = animation and Facts[animation.program]; local mode_track = profile and animation.program == E.MatrixProgramId.ATTACK and (state.mode == E.MatrixModeResult.DEFENSE and DefenseTrack or state.mode == E.MatrixModeResult.BALANCED and Facts.balanced_projectile)
    local mode_effect = animation and animation.result_state and animation.result_state ~= E.MatrixProgramStatus.HIT and state.mode == E.MatrixModeResult.BALANCED and Facts.balanced_projectile_miss[animation.miss_variant][frame] and { asset = frame == 77 and E.MatrixProgramEffectAsset.BALANCED_PROJECTILE_TINY or Facts.balanced_projectile[math.min(frame, 76)].asset, x = Facts.balanced_projectile_miss[animation.miss_variant][frame].x, y = Facts.balanced_projectile_miss[animation.miss_variant][frame].y } or mode_track and mode_track[frame]
    local asset = base_pose == E.MatrixPersonaPose.FLY and ((entry_frame or 0) >= 104 and A.FLY_WIDE or A.FLY) or
        base_pose == E.MatrixPersonaPose.DIVE and (Art.dive[math.max(0, math.min(dive_frame or 0, #Art.dive - 1)) + 1] or A.DIVE_1) or A.COMBAT_BACK
    local view = { frame = frame, pose = base_pose, asset = asset, beam = -1, effect = -1 }
    if mode_effect then view.effect, view.effect_x, view.effect_y = mode_effect.asset, mode_effect.x, mode_effect.y end
    if profile and frame >= 0 and frame < profile.end_frame then
    for _, pose in ipairs(profile.poses) do if frame >= pose.frame then view.asset = pose.asset; view.pose = pose.pose or view.pose end end
    if profile.samples and frame >= profile.sample_first then
        local sample = profile.samples[frame - profile.sample_first + 1]
        if sample then view.asset = sample; view.pose = profile.sample_pose or view.pose end
    end
    if not mode_track and profile.beam_first and frame >= profile.beam_first and frame <= profile.beam_last then
        view.beam = profile.beam_frames[((frame - profile.beam_first) // profile.beam_ticks) % #profile.beam_frames + 1]
        view.effect = profile.beam_effect_base + view.beam
    end
    if not mode_track and profile.burst_first and frame >= profile.burst_first and frame <= profile.burst_last then
        local age = frame - profile.burst_first
        view.effect = age < 2 and 0 or age < 5 and 1 or 2
    end
    end
    if profile and profile.use_existing_analyze_art and (state.analyze_transition or state.analyze_runner_idle) then view.asset = -1 end
    local origin = Art.frames[view.asset]
    if origin then view.x, view.y = origin.x, origin.y end
    local effect = Art.effects[view.effect]
    if effect then view.effect_x, view.effect_y = effect.x, effect.y end
    return view
end
return M
