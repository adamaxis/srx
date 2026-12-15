local Facts = require("data.matrix_ic_visuals")
local M = {}
function M.uses_human_portrait(kind) local profile = Facts[kind]; return profile and profile.human_portrait == true end
function M.view(node, state)
    local frame, arrived = state.frame or 0, state.arrived_at
    local portrait = M.uses_human_portrait(state.resolved_type)
    local view = { visible = false, deck_portrait_visible = state.human_portrait == true or portrait == true and (state.actions_started or 0) > 0,
        deck_portrait_x = Facts.deck_portrait.x, deck_portrait_y = Facts.deck_portrait.y }
    if not arrived or frame < arrived or not node then return view end
    local crash = state.crash_frame
    if node.ic_condition <= 0 and (not crash or crash >= Facts.crash_frames) then return view end
    if crash and crash >= Facts.crash_first_frame then
        view.visible, view.supported, view.name = true, true, "crash"
        view.asset_mode, view.asset_frame = require("enums").MatrixWorldEffectMode.CRASH, (crash - Facts.crash_first_frame) // Facts.crash_frame_ticks
        view.x_offset, view.y_offset = 0, 0
        return view
    end
    local reveal_at = state.armed_at and state.armed_at + Facts.reveal_delay_frames
    local known = (state.knowledge or 0) > 0 or reveal_at and frame >= reveal_at
    local profile = known and Facts[state.resolved_type] or Facts.unknown
    if not profile then return { visible = true, supported = false } end
    local start = known and (reveal_at or arrived) or arrived
    local phase = (math.max(0, frame - start) // profile.frame_ticks) % #profile.asset_frames + 1
    view.visible, view.supported, view.name = true, true, profile.name
    view.asset_mode, view.asset_frame, view.x_offset, view.y_offset = profile.asset_mode, profile.asset_frames[phase], 0, 0
    local hold = profile.dump_visual_hold; if hold and state.dump_frame and state.dump_frame >= hold.first_dump_frame then view.asset_frame = hold.asset_frame end
    return view
end
return M
