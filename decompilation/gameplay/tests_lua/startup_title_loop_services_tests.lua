local E = require("enums")
local Services = require("title_loop_services")
local S = E.TitleLoopService

local entry = Services.begin_title_mode_entry_service()
assert(entry[1] == 1 and entry[2] == 0 and entry[3] == 1 and entry[4] == 0)
assert(entry[5] == 1 and entry[8] == S.MODE_ENTRY_AUDIO_COMMAND)
local transactions, vblanks = entry[1], entry[2]
local active, complete, commands, flushes, ticks = entry[3], entry[4], 1, 0, 0
for frame = 1, S.MODE_ENTRY_AUDIO_TRANSACTIONS * S.VBLANKS_PER_TRANSACTION do
    local step = Services.advance_title_mode_entry_service(
        transactions, vblanks, active, complete)
    transactions, vblanks, active, complete = step[1], step[2], step[3], step[4]
    commands = commands + step[6]
    flushes, ticks = flushes + step[7], ticks + step[8]
    assert(step[5] == 1 and step[9] == S.MODE_ENTRY_AUDIO_COMMAND)
    assert(transactions == math.min(
        1 + math.floor(frame / S.VBLANKS_PER_TRANSACTION),
        S.MODE_ENTRY_AUDIO_TRANSACTIONS))
    assert(vblanks == frame % S.VBLANKS_PER_TRANSACTION)
    assert(complete == (frame == S.MODE_ENTRY_AUDIO_TRANSACTIONS *
                                    S.VBLANKS_PER_TRANSACTION and 1 or 0))
end
assert(commands == S.MODE_ENTRY_AUDIO_TRANSACTIONS and flushes == 1 and ticks == 1)
assert(Services.advance_title_mode_entry_service(
    transactions, vblanks, active, complete)[5] == 0)

local fade = Services.begin_title_idle_restart_fade()
local steps = 0
for frame = 1, S.EXIT_PALETTE_PASSES * S.VBLANKS_PER_PASS do
    fade = Services.advance_title_idle_restart_fade(table.unpack(fade))
    steps = steps + fade[6]
    assert(fade[5] == 1)
    assert(fade[1] == math.floor(frame / S.VBLANKS_PER_PASS))
    assert(fade[2] == frame % S.VBLANKS_PER_PASS)
    assert(fade[4] == (frame == S.EXIT_PALETTE_PASSES *
                                S.VBLANKS_PER_PASS and 1 or 0))
end
assert(steps == S.EXIT_PALETTE_PASSES and fade[3] == 0 and fade[4] == 1)
assert(Services.advance_title_idle_restart_fade(table.unpack(fade))[5] == 0)

print("startup_title_loop_services: mode-entry=18 idle-fade=34")
