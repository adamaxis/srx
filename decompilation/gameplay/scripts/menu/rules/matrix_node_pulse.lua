local Data = require("data.matrix_node_pulse"); local M = {}
function M.view(frame, security, knowledge, theme, dump_model, arrival_frame)
    local level = math.max(0, math.min(10, math.floor(security or 0))) + 1; local palette = knowledge == 0 and 1 or math.max(1, math.min(5, (theme or 0) + 1))
    local ramp, period, shifts, mask, dump_fade = Data.ramps[palette], Data.MatrixPulsePeriod[level] + Data.period_add, Data.cram_component_shifts, Data.cram_component_level_mask, Data.dump_model_fade.levels
    local clock_frame = arrival_frame and math.max(0, math.floor(frame or 0) - math.floor(arrival_frame) + Data.first_arrival_tick) or frame; local tick = math.floor(clock_frame or 0) % period
    local active = tick >= 1 and tick <= Data.window_frames; local start, window = active and Data.window_frames - tick or 0, {}
    for index = 0, Data.window_entries - 1 do local word = ramp[(start + index) % #ramp + 1]; local fade = dump_model and dump_fade or 0; window[index + 1] = ((math.max(0, ((word >> shifts.red) & mask) - fade) << shifts.red) | (math.max(0, ((word >> shifts.green) & mask) - fade) << shifts.green) | (math.max(0, ((word >> shifts.blue) & mask) - fade) << shifts.blue)) end
    return { palette_theme = palette - 1, palette_ramp = ramp, pulse_window = window, pulse_frame = active and tick - 1 or -1, period = period }
end
return M
