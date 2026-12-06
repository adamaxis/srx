local Profiles = require("data.matrix_entry_profiles")
local E = require("enums")
local M = {}

function M.new(profile_id, source_frames, is_hop, started_frame)
    local first = source_frames and source_frames[1] or {}
    return {
        profile_id = profile_id, source_frames = source_frames,
        phase = "setup", is_hop = is_hop == true, elapsed = is_hop and 1 or 0,
        started_frame = (started_frame or 0) - (is_hop and 1 or 0),
        setup_vblanks = is_hop and -Profiles.hop_service_vblanks or 0,
        sequence_vblanks = 0, published_frame = 0,
        camera_x = first.camera_x or 0, camera_y = first.camera_y or 0,
        screen_x = first.screen_x or 0, screen_y = first.screen_y or 0,
        horizontal_samples = 0, vertical_samples = 0, scale_step_x = 0, scale_step_y = 0,
    }
end

function M.advance(entry, profile)
    if entry.phase == "settled" then return false end
    entry.elapsed = (entry.elapsed or 0) + 1
    if entry.phase == "setup" then
        entry.setup_vblanks = math.min(Profiles.setup_vblanks, entry.setup_vblanks + 1)
        if entry.setup_vblanks >= Profiles.setup_vblanks then entry.phase = "motion" end
        return true
    end
    entry.sequence_vblanks = math.min(profile.duration_vblanks, entry.is_hop and
        math.max(0, entry.elapsed - Profiles.hop_timeline.node_first_frame) or entry.sequence_vblanks + 1)
    local frames = entry.source_frames or profile.published_at_vblank
    while entry.published_frame < #frames do
        local next_frame = frames[entry.published_frame + 1]
        local tick = type(next_frame) == "table" and next_frame.vblank or next_frame
        if tick > entry.sequence_vblanks then break end
        entry.published_frame = entry.published_frame + 1
        if type(next_frame) == "table" then
            for _, key in ipairs({ "camera_x", "camera_y", "screen_x", "screen_y",
                "horizontal_samples", "vertical_samples", "scale_step_x", "scale_step_y" }) do
                entry[key] = next_frame[key]
            end
        end
    end
    if entry.is_hop and entry.elapsed >= Profiles.hop_timeline.arrival_frame or
       not entry.is_hop and entry.sequence_vblanks >= profile.duration_vblanks then
        entry.phase, entry.settled_at = "settled", entry.elapsed
        entry.published_frame = #profile.published_at_vblank
    end
    return true
end

function M.view(entry, realtime_frame, live_ic)
    if not entry then return { hud_visible = true, ic_visible = true, node_visible = true, persona_pose = E.MatrixPersonaPose.COMBAT_BACK, pulse_frame = -1 } end
    local frame = realtime_frame and realtime_frame - entry.started_frame or entry.elapsed
    local timeline = Profiles.hop_timeline
    local arrived = entry.is_hop and frame >= timeline.arrival_frame or not entry.is_hop and entry.phase == "settled"
    local flash_start = entry.is_hop and timeline.arrival_frame or entry.settled_at
    local pulse_frame = flash_start and frame - flash_start or -1
    local diving = arrived and live_ic == false
    local wiped = diving and entry.is_hop and frame >= timeline.arrival_frame + timeline.dive_frames
    return {
        frame = frame, show_map = entry.is_hop and frame <= timeline.map_last_frame,
        display_black = wiped or entry.is_hop and frame > timeline.map_last_frame and frame <= timeline.black_last_frame or
            not entry.is_hop and entry.phase == "setup" and entry.setup_vblanks < Profiles.setup_black_vblanks,
        hud_visible = not entry.is_hop or frame >= timeline.hud_first_frame,
        ic_visible = (entry.is_hop and arrived or not entry.is_hop and entry.phase ~= "setup") and not diving, node_visible = not wiped and (not entry.is_hop and entry.phase ~= "setup" or entry.is_hop and frame >= timeline.node_first_frame),
        persona_pose = diving and E.MatrixPersonaPose.DIVE or arrived and E.MatrixPersonaPose.COMBAT_BACK or E.MatrixPersonaPose.FLY,
        pulse_frame = pulse_frame >= 0 and pulse_frame < timeline.flash_frames and pulse_frame or -1,
    }
end

return M
