-- ROM 0xE1E6/0xE204 System Search display: C19B0 "----.---.----" placeholder,
-- one cell rewritten d6+1 times per round (d6 = rand(11)+10), 2 VBlanks per
-- digit, separators skipped after rounds d7 = 7 / 4, sound 0x36 per round.
package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path

local E = require("enums")
local Search = require("menu.screens.matrix_search")

local draws = {}
local sounds = 0
local next_value = 0
local ctx = {
    game = { source_random_bound = function(bound)
        draws[#draws + 1] = bound
        local v = next_value % bound
        next_value = next_value + 7
        return v
    end },
    redraw = function() end,
    sound = function(id)
        assert(id == E.SoundId.MATRIX_SYSTEM_SEARCH, "only sound 0x36 is cued")
        sounds = sounds + 1
    end,
}

local st = Search.new({})
Search.enter(st, ctx)
local frames, result = 0, nil
local seen_codes = {}
while not result do
    seen_codes[#seen_codes + 1] = st.code
    assert(#st.code == 13, "code row stays 13 cells: " .. st.code)
    assert(st.code:sub(5, 5) == "." and st.code:sub(9, 9) == ".",
           "separators stay fixed: " .. st.code)
    result = Search.input(st, {}, ctx)
    frames = frames + 1
    assert(frames < 2000, "search must terminate")
end
assert(sounds == 11, "sound 0x36 once per round, got " .. sounds)
assert(result.screen == E.MenuScreen.MATRIX_ENTRY, "routes to matrix entry")

-- Draw order must be: rand(11) then (n) x rand(10) per round, then rand(14).
local i, total_digits, rounds = 1, 0, 0
while draws[i] == 11 do
    rounds = rounds + 1
    i = i + 1
    local n = 0
    while draws[i] == 10 do n = n + 1; i = i + 1 end
    assert(n >= 11 and n <= 21, "d6+1 digits per round (11..21), got " .. n)
    total_digits = total_digits + n
end
assert(rounds == 11 and draws[i] == 14 and draws[i + 1] == nil,
       "11 rounds then one 14-way system selection")
assert(frames == total_digits * 2, "two VBlanks per displayed digit")

-- Placeholders fill left to right; the final row has no '-' left.
assert(seen_codes[1]:match("^%d%-%-%-%.%-%-%-%.%-%-%-%-$"),
       "first frame: one digit then placeholders: " .. seen_codes[1])
assert(st.code:match("^%d%d%d%d%.%d%d%d%.%d%d%d%d$"),
       "final code fills all 11 cells: " .. st.code)
for k = 2, #seen_codes do
    local filled = select(2, seen_codes[k]:gsub("%d", ""))
    local prev = select(2, seen_codes[k - 1]:gsub("%d", ""))
    assert(filled >= prev, "row never shrinks")
end

print("matrix_search_display_tests: 7/7 passed")
-- matrix_transfer_confirm_layout: ROM 0x54DD0 confirm in the node window ($C312):
-- filename $C614 (80,96), meter $C696 (88,104), "Download File?" $C79A (104,120),
-- Yes/No $C8A6 (152,136), cursor $C8A2 (136,136), one row lower for No.
local Session = require("menu.matrix_session")
local Node = require("menu.screens.matrix_node_action")
local yes = Session.transfer_confirm_window_text("Project Expense Rpt", 20, 0)
assert(yes[1].x == 80 and yes[1].y == 96 and yes[1].rows[1] == "Project Expense Rpt")
assert(yes[2].x == 88 and yes[2].y == 104 and yes[2].rows[1] == "     . . . . .20 Mp")
assert(yes[3].x == 104 and yes[3].y == 120 and yes[3].rows[1] == "Download File?")
assert(yes[4].x == 152 and yes[4].y == 136 and yes[4].rows[1] == "Yes" and yes[4].rows[3] == "No")
assert(yes[5].x == 136 and yes[5].y == 136)
assert(Session.transfer_confirm_window_text("Bank Acct. Numbers", 20, 1)[5].y == 152)
for _, s in ipairs(yes) do
    for i, text in ipairs(s.rows) do
        local y = s.y + (i - 1) * 8
        assert(s.x >= 72 and y >= 48 and s.x + #text * 8 <= 248 and y + 8 <= 176)
    end
end
-- The confirm screen itself must publish those segments as node window text.
local _, state = Session.begin(0, nil, nil, nil, false, nil, nil)
local st = Node.new({ system_id = 0, matrix_state = state })
local ctx = { game = setmetatable({}, { __index = function() return function() end end }),
              redraw = function() end }
st.transfer = { phase = "confirm", file = { id = 2, size = 20 }, choice = 0 }
Node.input(st, E.Pad.DOWN, ctx)
local shown = st.matrix_node_status and st.matrix_node_status.window_text
assert(shown and shown[1].x == 80 and shown[1].y == 96 and shown[3].y == 120
       and shown[5].y == 152, "confirm screen uses the ROM node-window layout")
print("matrix_transfer_confirm_layout: ok")

-- ROM 0x189D8/0x196F2 deck menu: bg rows 0..3 inactive (8,8,0,8 diff px); sel row 0 active (135).
do
    local function strip_diffs(prefix, row)
        local imgs = {}
        for p = 0, 3 do
            local f = assert(io.open("decompilation/assets/cyberspace/matrix/" .. prefix .. (p == 0 and "" or "-phase-" .. p) .. ".bmp", "rb"))
            local d = f:read("*a"); f:close()
            local off, w, h, bpp = string.unpack("<I4", d, 11), string.unpack("<i4", d, 19), string.unpack("<i4", d, 23), string.unpack("<I2", d, 29) // 8
            imgs[p + 1] = { d, off, w, math.abs(h), h > 0, bpp }
        end
        local changed = 0
        for y = row * 40 + 8, row * 40 + 15 do
            for x = 40, 111 do
                local base
                for p = 1, 4 do
                    local d, off, w, h, bu, bpp = table.unpack(imgs[p])
                    local pos = off + ((bu and (h - 1 - y) or y) * w + x) * bpp + 1
                    local px = d:sub(pos, pos + bpp - 1)
                    if p == 1 then base = px elseif px ~= base then changed = changed + 1; break end
                end
            end
        end
        return changed
    end
    for r, want in ipairs({ 8, 8, 0, 8 }) do assert(strip_diffs("cyberdeck-background", r - 1) == want) end
    assert(strip_diffs("cyberdeck-selector-selected-row-0", 0) == 135)
    print("matrix_deck_row_animation: ok")
end
