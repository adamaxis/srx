local Data = require("data.matrix_node_pulse"); local M = {}
function M.view(frame, security, knowledge, theme, arrival_frame)
    local level = math.max(0, math.min(10, math.floor(security or 0))) + 1; local palette = knowledge == 0 and 1 or math.max(1, math.min(5, (theme or 0) + 1))
    local ramp, period = Data.ramps[palette], Data.MatrixPulsePeriod[level] + Data.period_add
    local clock_frame = arrival_frame and math.max(0, math.floor(frame or 0) - math.floor(arrival_frame) + Data.first_arrival_tick) or frame; local tick = math.floor(clock_frame or 0) % period
    local active = tick >= 1 and tick <= Data.window_frames; local start, window = active and Data.window_frames - tick or 0, {}
    for index = 0, Data.window_entries - 1 do window[index + 1] = ramp[(start + index) % #ramp + 1] end
    return { palette_theme = palette - 1, palette_ramp = ramp, pulse_window = window, pulse_frame = active and tick - 1 or -1, period = period }
end
return M
