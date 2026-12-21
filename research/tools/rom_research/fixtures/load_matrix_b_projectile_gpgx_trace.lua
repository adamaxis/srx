local E = require("enums")
local patterns = { [540] = { "BALANCED_PROJECTILE_LARGE", 4, 3 }, [552] = { "BALANCED_PROJECTILE_FORM_TWO", 4, 3 }, [528] = { "BALANCED_PROJECTILE_FORM_THREE", 4, 3 }, [570] = { "BALANCED_PROJECTILE_MEDIUM", 3, 2 }, [576] = { "BALANCED_PROJECTILE_ANGLED", 3, 2 }, [564] = { "BALANCED_PROJECTILE_SMALL", 3, 2 }, [582] = { "BALANCED_PROJECTILE_TINY", 3, 2 }, [588] = { "BALANCED_PROJECTILE_TIP", 2, 1 }, [590] = { "BALANCED_PROJECTILE_TURN", 2, 2 } }
local rows = { hit = {}, miss = { [E.MatrixProgramAnimation.MISS_TRACK_FIRST] = {}, [E.MatrixProgramAnimation.MISS_TRACK_SECOND] = {} } }
local result_modes = { A = E.MatrixModeResult.ATTACK, B = E.MatrixModeResult.BALANCED, C = E.MatrixModeResult.DEFENSE }
local result_statuses = { [8] = E.MatrixProgramStatus.EVADED, [9] = E.MatrixProgramStatus.HIT }
local results = { A = { hit = {}, miss = {} }, B = { hit = {}, miss = {} }, C = { hit = {}, miss = {} } }
for line in io.lines("research/tools/rom_research/fixtures/matrix_attack_result_gpgx_trace.tsv") do
    local mode, outcome, variant, age, capture, status = line:match("^(%u)\t(%a+)\t(%a+)\t(%d+)\t(%d+)\t(%d+)$")
    if mode then
        age, capture, status = tonumber(age), tonumber(capture), tonumber(status)
        assert(result_modes[mode] and results[mode][outcome] and result_statuses[status] and capture == age + 1, "GPGX attack result record " .. mode .. "/" .. outcome)
        results[mode][outcome][variant] = { age = age, status = result_statuses[status] }
    end
end
for line in io.lines("research/tools/rom_research/fixtures/matrix_b_projectile_gpgx_trace.tsv") do
    local kind, variant, age, capture, tile, x, y, width, height, palette, flip = line:match("^(%a+)\t(%a+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)$")
    if kind then
        age, capture, tile, x, y, width, height, palette, flip = tonumber(age), tonumber(capture), tonumber(tile), tonumber(x), tonumber(y), tonumber(width), tonumber(height), tonumber(palette), tonumber(flip)
        local pattern = patterns[tile]
        assert(pattern and capture == age + 1 and width == pattern[2] and height == pattern[3] and palette == 3 and flip == 0, "B projectile GPGX SAT record " .. tostring(age))
        local row = { capture = capture, asset = E.MatrixProgramEffectAsset[pattern[1]], x = x, y = y }
        if kind == "hit" then rows.hit[age] = row
        else rows.miss[variant == "first" and E.MatrixProgramAnimation.MISS_TRACK_FIRST or E.MatrixProgramAnimation.MISS_TRACK_SECOND][age] = row end
    end
end
local defense_shapes = { [668] = { "DEFENSE_SHURIKEN_LARGE", 3, 2, 4, 0 }, [674] = { "DEFENSE_SHURIKEN_MEDIUM", 2, 3, 3, 0 }, [680] = { "DEFENSE_SHURIKEN_SLIM", 1, 2, 0, 0 }, [682] = { "DEFENSE_SHURIKEN_SMALL", 2, 2, 6, 5 } }
local defense, next_age = {}, 17
for line in io.lines("research/tools/rom_research/fixtures/matrix_c_shuriken_gpgx_trace.tsv") do
    local age, capture, tile, x, y, width, height, palette = line:match("^(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)$")
    if age then
        age, capture, tile, x, y, width, height, palette = tonumber(age), tonumber(capture), tonumber(tile), tonumber(x), tonumber(y), tonumber(width), tonumber(height), tonumber(palette)
        local shape = defense_shapes[tile]
        assert(age == next_age and capture == age + 1 and shape and width == shape[2] and height == shape[3] and palette == 1, "C shuriken GPGX SAT record " .. tostring(age))
        defense[age] = { asset = E.MatrixProgramEffectAsset[shape[1]], x = x + shape[4], y = y + shape[5] }
        next_age = age + 1
    end
end
assert(next_age == 47, "C shuriken GPGX trace covers every age 17 through 46")
local paths = {
    { button = E.Pad.C, mode = E.MatrixModeResult.DEFENSE, trace = defense,
      last_frame = 72,
      mode_message = "C button selects the ROM defense attack",
      frame_message = "ROM C shuriken frame ",
      inactive_message = "C attack has no other effect at frame ",
      result_message = "ROM C attack result panel changes at frame " },
    { button = E.Pad.B, mode = E.MatrixModeResult.BALANCED, trace = rows.hit,
      last_frame = 77,
      mode_message = "B button selects the ROM balanced attack",
      frame_message = "ROM GPGX B projectile frame ",
      inactive_message = "B attack has no other effect at frame ",
      result_message = "ROM B attack result panel changes at frame " },
}
for _, variant in ipairs({ E.MatrixProgramAnimation.MISS_TRACK_FIRST, E.MatrixProgramAnimation.MISS_TRACK_SECOND }) do
    paths[#paths + 1] = {
        button = E.Pad.B, mode = E.MatrixModeResult.BALANCED,
        trace = rows.miss[variant], last_frame = 77, miss = true,
        variant = variant, mode_message = "B button selects the ROM balanced attack",
        frame_message = "ROM GPGX B miss veer " .. variant .. " frame ",
        inactive_message = "B miss effect ends at frame ",
        result_message = "B miss result remains on its ROM frame ",
    }
end
local mode_names = { [E.MatrixModeResult.ATTACK] = "A", [E.MatrixModeResult.BALANCED] = "B", [E.MatrixModeResult.DEFENSE] = "C" }
for _, path in ipairs(paths) do
    local mode = mode_names[path.mode]
    local outcome = path.miss and "miss" or "hit"
    local variant = path.variant == E.MatrixProgramAnimation.MISS_TRACK_FIRST and "first" or path.variant == E.MatrixProgramAnimation.MISS_TRACK_SECOND and "second" or "default"
    local result = assert(results[mode][outcome][variant], "GPGX result state for " .. mode .. "/" .. outcome .. "/" .. variant)
    path.result_frame, path.result_state = result.age, result.status
end
return paths, results
