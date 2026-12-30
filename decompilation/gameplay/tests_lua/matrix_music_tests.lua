-- ROM Matrix music: 0x1745E stop-all (0x1752C) then play_music(MATRIX 0x03)
-- at 0x17656 on Matrix world entry; deck from the world: stop-all 0x1B150,
-- play_music(DECK_MENU 0x04) 0x1B15A; back: stop-all 0x1B19A, MATRIX 0x1B1A4.
package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path

local E = require("enums")
local MatrixSession = require("menu.matrix_session")
local Node = require("menu.screens.matrix_node_action")

assert(E.MusicId.MATRIX == 0x03 and E.MusicId.DECK_MENU == 0x04)

local log
local game = setmetatable({
    source_random_bound = function() return 9 end,
    matrix_alert_random_bound = function() return 9 end,
}, { __index = function() return function() return nil end end })
local ctx = {
    game = game,
    redraw = function() end,
    sound = function() end,
    music = function(id) log[#log + 1] = "music:" .. id end,
    stop_music = function() log[#log + 1] = "stop" end,
}

local st
for entry = 1, 2 do
    local started, state = MatrixSession.begin(3, nil, nil, nil, false, nil, nil)
    assert(started and state, "Matrix session starts for system 3")
    st = Node.new({ system_id = 3, matrix_state = state, traversal_view = true })
    log = {}
    local ok, err = pcall(Node.enter, st, ctx)
    local res = Node.input(st, E.Pad.START, ctx)
    -- Start may be consumed by entry; drive the full route until the deck opens.
    local guard = 0
    while not (res and res.screen == E.MenuScreen.CYBERDECK) and guard < 2000 do
        res = Node.input(st, guard % 2 == 0 and E.Pad.START or 0, ctx)
        guard = guard + 1
    end
    assert(res and res.screen == E.MenuScreen.CYBERDECK, "Start opens the deck")
    assert(table.concat(log, ",") == "stop,music:3,stop,music:5,stop,music:4", "entry " .. entry .. " selects Matrix, NODE_MENU and deck music: " .. table.concat(log, ","))
end

log = {}
Node.child_returned(st, nil, { matrix_resumed = true }, ctx)
assert(MatrixSession.select_node_action(st.matrix_state, "enter_system"),
       "green node exposes its linked-system action")
assert(Node.input(st, E.Pad.A, ctx) == nil and st.world_entry_pending, "confirming the linked node begins its arrival")
while st.world_entry_pending do Node.input(st, 0, ctx) end
assert(MatrixSession.current_node_has_live_ic(st.matrix_state) and table.concat(log, ",") == "stop,music:5,stop,music:3", "IC arrival restores combat music after node-menu music")

local started, live_state = MatrixSession.begin(0, nil, 4, 10, false, nil, nil)
assert(started and MatrixSession.current_node_has_live_ic(live_state), "live IC fixture starts combat music scenario")
local live_screen = Node.new({ system_id = 0, matrix_state = live_state, traversal_view = true })
log = {}
Node.enter(live_screen, ctx)
local guard = 0
while live_screen.world_entry_pending do
    Node.input(live_screen, 0, ctx)
    guard = guard + 1
    assert(guard < 500, "live IC entry settles")
end
assert(table.concat(log, ",") == "stop,music:3", "live IC arrival keeps Matrix combat music: " .. table.concat(log, ","))
log = {}
Node.child_returned(live_screen, nil, { matrix_resumed = true }, ctx)
assert(#log == 0, "live IC deck return leaves combat music playing")
local deck = Node.input(live_screen, E.Pad.START, ctx)
assert(deck.screen == E.MenuScreen.CYBERDECK and #log == 0, "live IC deck return does not restart combat music")

-- Non-world (traversal_view = false) node screens do not touch music.
log = {}
local st2 = Node.new({ system_id = 0, matrix_state = st.matrix_state })
pcall(Node.enter, st2, ctx)
assert(#log == 0, "non-world node screen keeps current music")

print("matrix_music_tests: 4/4 passed")
