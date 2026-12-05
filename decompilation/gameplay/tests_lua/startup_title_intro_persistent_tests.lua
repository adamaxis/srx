local E, Startup = require("enums"), require("startup")
local P, A, O = E.TitleIntroPersistent, E.TitleIntroPersistentAction, E.TitleIntroPersistentOutcome
local sprites = { 0x2000, 0x2001, 0x2000, 0x2001 }
local reset = Startup.reset_title_intro_persistent_sequence()
assert(reset[1] == 0 and reset[2] == 0, "persistent sequence reset")
local function step(frame, next_frame, stage, sprite)
    return Startup.advance_title_intro_persistent_sequence(frame, next_frame, stage, sprite, table.unpack(sprites))
end
local state = step(0, reset[1], reset[2], 0)
assert(state[1] == 60 and state[2] == 1 and state[3] == sprites[1] and state[4] == O.PHASE and state[14] == 1, "persistent first phase")
local held = step(59, state[1], state[2], state[3])
assert(held[1] == state[1] and held[2] == state[2] and held[5] == 0 and held[14] == 1, "persistent phase holds sprite before deadline")
state = step(60, held[1], held[2], held[3]); state = step(96, state[1], state[2], state[3]); state = step(156, state[1], state[2], state[3])
assert(state[1] == 180 and state[2] == 4 and state[3] == sprites[2] and state[4] == O.PHASE, "persistent phase delays and descriptor order")
state = step(180, state[1], state[2], state[3])
assert(state[1] == 189 and state[2] == 5 and state[4] == O.REPEATED and state[5] == 2 and state[6] == A.PLAY_AUDIO and state[7] == P.TRANSITION_AUDIO and state[10] == A.STAGE_TRANSITION and state[11] == P.TRANSITION_COLOR_LINE and state[12] == P.TRANSITION_COLOR, "persistent hit transition action order")
for _ = 1, 3 do state = step(state[1], state[1], state[2], state[3]) end
state = step(state[1], state[1], state[2], state[3])
assert(state[2] == P.ANCHOR_STAGE and state[5] == 2 and state[6] == A.REPEATED_STAGE and state[10] == A.SET_ANCHOR and state[11] == P.ANCHOR_X and state[12] == P.ANCHOR_Y, "persistent stage-nine anchor")
for _ = 1, 3 do state = step(state[1], state[1], state[2], state[3]) end
assert(state[2] == P.COMPLETION_STAGE and state[4] == O.FINAL and state[5] == 2 and state[10] == A.FINAL_OVERLAY and state[11] == P.FINAL_DESTINATION and state[12] == P.FINAL_COLUMNS and state[13] == P.FINAL_ROWS and state[14] == 1, "persistent final overlay action and terminal draw")
local done = step(state[1], state[1], state[2], state[3])
assert(done[4] == O.NO_OP and done[5] == 0 and done[14] == 0, "persistent terminal state stops drawing")
print("startup_title_intro_persistent: passed")
