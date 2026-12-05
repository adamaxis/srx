package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
-- Deception 0x1A030 / Relocate 0x1A0C4 run from the live-IC footer, and the
-- 0x56078 opposed roll uses persona Evasion (+9), not Masking (+0x0A).
local E = require("enums")
local MatrixRules = require("menu.rules.matrix")
local MatrixSession = require("menu.matrix_session")
local MatrixNodeAction = require("menu.screens.matrix_node_action")
local MatrixPrograms = require("menu.rules.matrix_programs")
local MatrixCombat = require("menu.rules.matrix_combat")
local DeckRules = require("menu.rules.deck")

-- System 0 CPU node 4: ROM combo 14, Killer at Active alert, reaction 15.
local function fixture(program, rolls)
    local record = { mpcp = 6, hardening = 2, response = 1, persona_condition = 10,
        persona = { [0] = 1, [1] = 7, [2] = 2, [3] = 1 },
        ratings = { [program] = 5 }, active = { [0] = program } }
    local slots = { [0] = { status = DeckRules.READY, phase = 1 } }
    local party = { [0] = { attributes = { quickness = 6, intelligence = 6 },
                            skills = { computer = 6 }, physical = 10, karma = 0 } }
    local world = { karma_counter = 0, passive_ic_counter = 0 }
    local calls = {}
    local game = setmetatable({
        source_random_bound = function() return 9 end,
        matrix_alert_random_bound = function() return 9 end,
        deck_record = function() return record end,
        deck_slots = function() return slots end,
        party = function() return party end,
        active_slot = function() return 0 end,
        matrix_world_state = function() return world end,
        commit_matrix_world_state = function(u) for k, v in pairs(u) do world[k] = v end end,
        roll_successes = function(dice, target)
            calls[#calls + 1] = target; return rolls[#calls] or 0
        end,
    }, { __index = function() return function() return nil end end })
    local started, state = MatrixSession.begin(0, nil, 4, nil, false, 4)
    assert(started and state, "System 0 CPU fixture starts")
    state.alert = MatrixRules.ACTIVE
    local screen = MatrixNodeAction.new({ matrix_state = state })
    local ctx = { game = game, redraw = function() end }
    MatrixNodeAction.enter(screen, ctx)
    screen.traversal_view = true
    return screen, state, ctx, slots, calls
end

-- Decker 4 successes against IC 0: net 4 crashes the Killer and stays jacked in.
local screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 4, 0 })
assert(MatrixSession.current_node_has_live_ic(state), "Killer is live before Deception")
local out = MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(#calls == 2 and calls[2] == 7, "Deception opposes the IC with Evasion 7")
assert(state.nodes[4].ic_condition == 0 and slots[0].phase == 6 and
       not MatrixSession.current_node_has_live_ic(state) and
       not (out and out.transition == E.MenuTransition.EXIT),
       "a Deception success crashes the IC and keeps the decker in the node")
assert(state.ic_scheduler.combat_started, "the result arms the IC encounter")

-- A tie (net 0) is blocked (code 10); once engaged Deception is refused (11).
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.DECEPTION, { 2, 2 })
MatrixNodeAction.input(screen, E.Pad.B, ctx)
assert(slots[0].phase == 10 and state.nodes[4].ic_condition > 0, "blocked Deception")
for _ = 1, 3 do MatrixNodeAction.input(screen, 0, ctx) end
MatrixNodeAction.input(screen, E.Pad.C, ctx)
assert(#calls == 2 and slots[0].phase == 11, "Deception is refused once the IC is engaged")

-- No decker successes fails (7) and unloads; Relocate has no effect on Killer (12).
screen, state, ctx, slots = fixture(MatrixPrograms.P.DECEPTION, { 0 })
local record = ctx.game.deck_record()
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(slots[0].phase == 7 and record.active[0] ~= MatrixPrograms.P.DECEPTION,
       "a failed Deception unloads the program")
screen, state, ctx, slots, calls = fixture(MatrixPrograms.P.RELOCATE, {})
MatrixNodeAction.input(screen, E.Pad.A, ctx)
assert(#calls == 0 and slots[0].phase == 12, "Relocate only works against Trace IC")

-- Attack resolves at fire frame 63 with the same Evasion target.
screen, state, ctx, slots, calls = fixture(MatrixCombat.PROGRAM.ATTACK, { 3, 0 })
MatrixNodeAction.input(screen, E.Pad.A, ctx)
for _ = 1, 63 do MatrixNodeAction.input(screen, 0, ctx) end
assert(calls[2] == 7, "Attack opposes the IC with Evasion, not Masking")

print("matrix_bypass_program_tests: Deception/Relocate results and Evasion opposition pass")
