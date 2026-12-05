local E, Startup = require("enums"), require("startup")
local K, A = E.TitleIntroScheduleKind, E.TitleIntroScheduleAction
local opening = Startup.reset_title_intro_schedule(K.OPENING)
assert(opening[1] == 0 and opening[2] == E.TitleIntroSchedule[K.OPENING][1].DELAY, "opening schedule reset")
local expected_ticks = { 60, 181, 362, 603, 619 }
local expected_actions = { A.TIME_RECORD, A.PLACE_RECORD, A.TEAM_RECORDS, A.FOCUS_OUTLINE, A.FOCUS_HOLD_COMPLETE }
local entry, countdown = opening[1], opening[2]
local event_index, completed = 0, false
for tick = 0, 619 do
    local result = Startup.advance_title_intro_schedule(entry, countdown, K.OPENING)
    entry, countdown = result[1], result[2]
    if result[3] ~= A.NONE then
        event_index = event_index + 1
        assert(tick == expected_ticks[event_index] and result[3] == expected_actions[event_index], "opening schedule timing/action order")
    end
    if tick < 619 then assert(result[4] == 0, "opening schedule completes before final hold") else assert(result[4] == 1, "opening schedule terminal action") end
    completed = completed or result[4] == 1
end
assert(completed and event_index == #expected_actions, "opening schedule emits all records")
local stage2 = Startup.reset_title_intro_schedule(K.STAGE2)
local waiting = Startup.advance_title_intro_schedule(stage2[1], stage2[2], K.STAGE2)
local story = Startup.advance_title_intro_schedule(waiting[1], waiting[2], K.STAGE2)
assert(waiting[3] == A.NONE and waiting[4] == 0 and story[3] == A.STAGE2_STORY_RECORDS and story[4] == 1, "stage-two schedule delay and action")
local tail = Startup.advance_title_intro_schedule(story[1], story[2], K.STAGE2)
assert(tail[3] == A.NONE and tail[4] == 1, "completed schedule tail is inert")
print("startup_title_intro_schedule: passed")
