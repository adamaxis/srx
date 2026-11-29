-- Stoker's Coffin Motel debt prompt without the 250 nuyen, then a building.
-- ROM 0x1F65A presents the debt record with A/B buttons; command 0x05
-- (0x213FA) fails below 0xFA nuyen and enters the 0x213E2 Jump House
-- referral, after which the prompt service returns to the field. The
-- Pocket Secretary "B always cancels" option is port-only: B on this prompt
-- must end the conversation through the same field return, not a dead end.
local E = require("enums")

local STOKER_DEBT_NUYEN = 250
local JUMP_HOUSE_X, JUMP_HOUSE_Y = 7424, 2560 -- Below record 85's doorway.
local MOTEL_APPROACH_X, MOTEL_APPROACH_Y = 15584, 11850

local function tap(host, button)
    local ok, problem = host.press(button)
    assert(ok, problem or ("pad input failed: " .. button))
end

local function advance(host, frames)
    local ok, problem = host.advance(frames)
    assert(ok, problem or "Stoker dialogue advance failed")
end

local function describe(host)
    local s = host.snapshot()
    return "dialogue_open=" .. tostring(s.dialogue_open) ..
        " actor=" .. tostring(s.panel_actor) ..
        " text=" .. string.format("%q", tostring(s.panel_text)) ..
        " position=" .. tostring(s.x) .. "," .. tostring(s.y)
end

local function wait_panel(host, text)
    for _ = 1, 900 do
        local state = host.snapshot()
        if state.panel_open and state.panel_text:find(text, 1, true) then
            return
        end
        advance(host, 1)
    end
    error("Stoker panel did not contain " .. string.format("%q", text) ..
        "; " .. describe(host))
end

local function close_dialogue(host, what)
    for _ = 1, 4 do
        if not host.snapshot().dialogue_open then break end
        tap(host, "A")
    end
    advance(host, 30)
    assert(not host.snapshot().dialogue_open,
        what .. " did not return to the field; " .. describe(host))
end

local function assert_left_motel_doorway(host, what, doorway_y)
    -- The prompt's field return walks the runner back out of the doorway.
    local y = host.snapshot().y
    assert(y > doorway_y, what .. " left the runner on the motel doorway; " ..
        describe(host))
    assert(host.count_source_events("field.dialogue.dead_end_dismissed") == 0,
        what .. " closed through a dialogue dead end")
    assert(host.count_source_events("field.dialogue.continued_in_place") >= 1,
        what .. " did not take the prompt's continue-in-place return")
end

local function enter_jump_house(host, what)
    local placed, placement_error = host.place_within_scene(
        E.Scene.STOKER_MOTEL, JUMP_HOUSE_X, JUMP_HOUSE_Y)
    assert(placed, placement_error or "within-scene placement failed")
    local opened, movement_error = host.hold_until_modal("UP", 600)
    assert(opened, (movement_error or "") ..
        " real Up input did not enter the Jump House after " .. what ..
        "; " .. describe(host))
    wait_panel(host, "The Jump House is a typical small bar")
end

return {
    steps = {
        {
            id = "w1_stoker_debt_b_cancel_returns_to_field",
            milestone = 1,
            expected = {
                scene = E.Scene.STOKER_MOTEL,
                nuyen_delta = 0,
                facts = { [E.StoryFact.MOTEL_BILL_PAID] = false },
                flags = {
                    mode = { set = { E.FieldModeFlagBit.BIT_1 } },
                },
            },
            run = function(host)
                assert(host.set_menu_b_policy_for_setup(
                    E.MenuBPolicy.ALWAYS_CANCEL))
                wait_panel(host, "battered sign reads Stoker's Coffin Motel")
                local doorway_y = host.snapshot().y
                tap(host, "A") -- Advance the arrival page to the manager menu.
                wait_panel(host, "The manager yawns.")
                tap(host, "C") -- Ask for Michael's stuff (command 0x30 debt offer).
                wait_panel(host, "You pay up the 250$ he owes")
                tap(host, "B") -- Port option: B always cancels the debt prompt.
                advance(host, 30)
                assert(not host.snapshot().dialogue_open,
                    "B-cancel left a dialogue window open; " .. describe(host))
                assert_left_motel_doorway(host, "B-cancel of the debt prompt",
                    doorway_y)
                assert(host.set_menu_b_policy_for_setup(E.MenuBPolicy.ROM))
                return "B-always-cancel ended the debt prompt through the prompt's field return"
            end,
        },
        {
            id = "w1_stoker_debt_insufficient_then_jump_house",
            milestone = 1,
            expected = {
                scene = E.Scene.STOKER_MOTEL,
                nuyen_delta = 0,
                panel_actor = "The Jump House",
                facts = { [E.StoryFact.MOTEL_BILL_PAID] = false },
            },
            run = function(host)
                local placed, placement_error = host.place_within_scene(
                    E.Scene.STOKER_MOTEL, MOTEL_APPROACH_X, MOTEL_APPROACH_Y)
                assert(placed, placement_error or "within-scene placement failed")
                local opened, movement_error = host.hold_until_modal("UP", 600)
                assert(opened, movement_error or
                    "real Up input did not re-enter Stoker's Coffin Motel")
                wait_panel(host, "battered sign reads Stoker's Coffin Motel")
                local current = host.snapshot()
                assert(current.nuyen < STOKER_DEBT_NUYEN,
                    "runner already has " .. tostring(current.nuyen) ..
                    " nuyen; this route needs the 0x213FA shortfall")
                local doorway_y = current.y
                tap(host, "A")
                wait_panel(host, "The manager yawns.")
                tap(host, "C")
                wait_panel(host, "You pay up the 250$ he owes")
                tap(host, "A") -- Slot the cred: 0x213FA finds less than 250 nuyen.
                wait_panel(host, "head up the street to the Jump House")
                close_dialogue(host, "the insufficient-funds Jump House referral")
                assert_left_motel_doorway(host,
                    "the insufficient-funds referral", doorway_y)
                enter_jump_house(host, "the insufficient-funds referral")
                return "0x213FA shortfall showed the Jump House referral, returned to the field, and real Up entered the Jump House"
            end,
        },
    },
}
