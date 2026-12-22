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
local miss_shapes = {
    A = {
        [1171] = { 3, 4, 4, 1, -21, 0 },
        [1211] = { 4, 4, 4, 1, -7, 0 },
        [1240] = { 5, 4, 4, 1, -11, -4 },
        [1280] = { 6, 4, 4, 1, -25, -16 },
    },
    C = {
        [668] = { E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_LARGE, 3, 2, 1, 4, 0 },
        [674] = { E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_MEDIUM, 2, 3, 1, 3, 0 },
        [680] = { E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_SLIM, 1, 2, 1, 0, 0 },
        [682] = { E.MatrixProgramEffectAsset.DEFENSE_SHURIKEN_SMALL, 2, 2, 1, 6, 5 },
    },
}
local miss_tracks = { A = { {}, {} }, C = { {}, {} } }
local next_age = { A = { 17, 17 }, C = { 17, 17 } }
local miss_variants = { first = E.MatrixProgramAnimation.MISS_TRACK_FIRST,
    second = E.MatrixProgramAnimation.MISS_TRACK_SECOND }
for line in io.lines("research/tools/rom_research/fixtures/matrix_ac_projectile_miss_gpgx_trace.tsv") do
    local mode, variant, seed, age, capture, asset, x, y, tile, sx, sy,
        width, height, palette = line:match("^(%u)\t(%a+)\t(%x+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)\t(%d+)$")
    if mode then
        local variant_id = miss_variants[variant]
        age, capture, asset, x, y, tile = tonumber(age), tonumber(capture), tonumber(asset), tonumber(x), tonumber(y), tonumber(tile)
        sx, sy, width, height, palette = tonumber(sx), tonumber(sy), tonumber(width), tonumber(height), tonumber(palette)
        local shape = assert(miss_shapes[mode][tile], "A/C ROM miss sprite pattern")
        assert(variant_id and seed == (variant == "first" and "0004" or "0006") and age == next_age[mode][variant_id + 1] and capture == age + 1 and asset == shape[1] and width == shape[2] and height == shape[3] and palette == shape[4] and x == sx + shape[5] and y == sy + shape[6], "A/C ROM miss SAT record " .. mode .. "/" .. variant .. "/" .. tostring(age))
        miss_tracks[mode][variant_id + 1][age] = { asset = asset, x = x, y = y }
        next_age[mode][variant_id + 1] = age + 1
    end
end
assert(next_age.A[1] == 64 and next_age.A[2] == 64 and next_age.C[1] == 47 and next_age.C[2] == 47,
       "A/C ROM miss traces cover every visible projectile frame")
for _, variant in ipairs({ E.MatrixProgramAnimation.MISS_TRACK_FIRST, E.MatrixProgramAnimation.MISS_TRACK_SECOND }) do
    for _, mode in ipairs({ "A", "C" }) do
        paths[#paths + 1] = {
            button = result_modes[mode] == E.MatrixModeResult.ATTACK and E.Pad.A or E.Pad.C,
            mode = result_modes[mode], trace = miss_tracks[mode][variant + 1],
            last_frame = 72, miss = true, variant = variant,
            result_variant = "default",
            mode_message = mode .. " button selects its ROM attack",
            frame_message = "ROM GPGX " .. mode .. " miss veer " .. variant .. " frame ",
            inactive_message = mode .. " miss effect ends at frame ",
            result_message = "ROM " .. mode .. " miss result remains on its frame ",
        }
    end
end
local mode_names = { [E.MatrixModeResult.ATTACK] = "A", [E.MatrixModeResult.BALANCED] = "B", [E.MatrixModeResult.DEFENSE] = "C" }
for _, path in ipairs(paths) do
    local mode = mode_names[path.mode]
    local outcome = path.miss and "miss" or "hit"
    local variant = path.result_variant or
        (path.variant == E.MatrixProgramAnimation.MISS_TRACK_FIRST and "first" or path.variant == E.MatrixProgramAnimation.MISS_TRACK_SECOND and "second" or "default")
    local result = assert(results[mode][outcome][variant], "GPGX result state for " .. mode .. "/" .. outcome .. "/" .. variant)
    path.result_frame, path.result_state = result.age, result.status
end
return paths, results
