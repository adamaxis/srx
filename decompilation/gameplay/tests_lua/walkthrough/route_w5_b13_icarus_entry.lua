local E = require("enums")

local kIcarusEntranceWorldX = 27392
local kIcarusEntranceWorldY = 10496
local kSceneTransitionFrames = 180

local function enter_icarus(host)
    local placed, placement_error = host.place_within_scene(
        E.Scene.DOWNTOWN_SEATTLE, kIcarusEntranceWorldX,
        kIcarusEntranceWorldY)
    assert(placed, placement_error or "Icarus entrance placement failed")
    local modal, movement_error = host.hold_until_modal(
        "UP", kSceneTransitionFrames, E.Scene.ICARUS_DESCENDING)
    assert(modal, movement_error or "Icarus entrance did not open bouncer dialogue")
    if host.snapshot().dialogue_open then
        for _ = 1, 8 do
            if not host.snapshot().dialogue_open then break end
            host.press("A", 1)
            host.advance(6)
        end
    end
    assert(host.wait_for_scene(E.Scene.ICARUS_DESCENDING, kSceneTransitionFrames),
        "Icarus entrance did not reach Scene 12")
end

return {
    resume_from_fixture_step = 1,
    steps = {
        {
            id = "enter_icarus_descending_from_downtown",
            milestone = 13,
            expected = { scene = E.Scene.ICARUS_DESCENDING },
            run = function(host)
                enter_icarus(host)
                return "entered Scene 12 through its live Scene-0 door"
            end,
        },
    },
}
