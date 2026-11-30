-- Stoker's Coffin Motel: every way out of Stoker's A/B/C prompts shows his
-- source line before the runner is back on the street, under both Pocket
-- Secretary B-button options, and buildings stay enterable afterwards.
--
-- ROM prompt records (text, A/B/C labels, A/B/C targets):
--   0xF4B10 manager: A crash -> 0xF4AD4, B leave -> 0xF4B2C, C package -> cmd 0x30
--   0xF4AD4 room:    A pay -> cmd 0x06 (0x21458), B leave -> 0xF4B2C
--   0xF4E8C debt (returned by cmd 0x30 at 0x213CA, which sets FFFC30 bit 1):
--                    A slot cred -> cmd 0x05 (0x213FA), B "250$?!!" -> cmd 0x31
--   0xF4B2C leave:   text 0xF4134 "I'll be seeing you, chum.", no options
--   0xF5AB0 referral (0x213E2, sets FFFC27 bit 0): text 0xF41A1, no options
-- 0x213FA compares the wallet FFFBFE with 0xFA (250) and takes BMI to 0x213E2,
-- so 249 nuyen gets the referral and exactly 250 pays.
-- The "B always cancels" option is port-only. A cancelled prompt ends through
-- the 0xF4B2C leave line, which is what ROM B does on the manager and room
-- prompts, instead of a blank dead end or a silent kick to the street.
local E = require("enums")

local STOKER_DEBT_NUYEN = 250 -- 0x213FA cmpi.l #$FA
local ONE_SHORT_OF_DEBT = STOKER_DEBT_NUYEN - 1
local JUMP_HOUSE_X, JUMP_HOUSE_Y = 7424, 2560 -- Below record 85's doorway.
local WALK_OUT_FRAMES = 24

local ARRIVAL_TEXT = "battered sign reads Stoker's Coffin Motel"
local MANAGER_TEXT = "The manager yawns."
local ROOM_TEXT = "I got a room for 20$, up front."
local DEBT_TEXT = "You pay up the 250$ he owes"
local LEAVE_TEXT = "I'll be seeing you, chum." -- 0xF4134
local REFERRAL_TEXT = "head up the street to the Jump House" -- 0xF41A1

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

-- The closing line must be on screen, rendered into the panel's text well,
-- while the runner is still in the doorway, i.e. before the street return.
local function assert_closing_line_rendered(host, line, doorway_y, what)
    wait_panel(host, line)
    local s = host.snapshot()
    assert(s.dialogue_open and s.y == doorway_y,
        what .. " returned to the street before Stoker's line; " ..
        describe(host))
    assert(host.dialogue_text_ink() > 0,
        what .. " opened a panel with no rendered text; " .. describe(host))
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

-- Real pad input only: step off the motel, walk back into its door.
local function reenter_motel(host, what)
    local walked, walk_error = host.hold_pad("DOWN", WALK_OUT_FRAMES)
    assert(walked, walk_error or "real Down input failed")
    local opened, movement_error = host.hold_until_modal("UP", 600)
    assert(opened, (movement_error or "") ..
        " real Up input did not re-enter the motel after " .. what ..
        "; " .. describe(host))
    wait_panel(host, ARRIVAL_TEXT)
end

-- From the arrival page: press the buttons, see the closing line, return.
local function leave_through(host, buttons, line, what)
    wait_panel(host, ARRIVAL_TEXT)
    local doorway_y = host.snapshot().y
    for _, entry in ipairs(buttons) do
        tap(host, entry[1])
        if entry[2] then wait_panel(host, entry[2]) end
    end
    assert_closing_line_rendered(host, line, doorway_y, what)
    close_dialogue(host, what)
    assert_left_motel_doorway(host, what, doorway_y)
    reenter_motel(host, what)
end

local function with_policy(host, policy, body)
    assert(host.set_menu_b_policy_for_setup(policy))
    body()
    assert(host.set_menu_b_policy_for_setup(E.MenuBPolicy.ROM))
end

local function enter_jump_house(host, what)
    tap(host, "A")
    wait_panel(host, MANAGER_TEXT)
    tap(host, "B") -- ROM B on 0xF4B10 is "I'll talk to you later, chum."
    wait_panel(host, LEAVE_TEXT)
    close_dialogue(host, "leaving the motel before the Jump House")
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
            id = "w1_stoker_b_cancel_manager_and_room_say_goodbye",
            milestone = 1,
            expected = { scene = E.Scene.STOKER_MOTEL, nuyen_delta = 0 },
            run = function(host)
                with_policy(host, E.MenuBPolicy.ALWAYS_CANCEL, function()
                    leave_through(host, { { "A", MANAGER_TEXT }, { "B" } },
                        LEAVE_TEXT, "B-cancel of the manager prompt")
                    leave_through(host,
                        { { "A", MANAGER_TEXT }, { "A", ROOM_TEXT }, { "B" } },
                        LEAVE_TEXT, "B-cancel of the room prompt")
                end)
                return "B-always-cancel on the manager and room prompts showed 0xF4134 before the street"
            end,
        },
        {
            id = "w1_stoker_debt_b_cancel_says_goodbye",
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
                with_policy(host, E.MenuBPolicy.ALWAYS_CANCEL, function()
                    -- The reported path: Michael's stuff, then B on the debt.
                    leave_through(host,
                        { { "A", MANAGER_TEXT }, { "C", DEBT_TEXT }, { "B" } },
                        LEAVE_TEXT, "B-cancel of the debt prompt")
                    leave_through(host,
                        { { "A", MANAGER_TEXT }, { "C", DEBT_TEXT }, { "A" } },
                        REFERRAL_TEXT,
                        "B-always-cancel 0x213FA shortfall")
                end)
                return "B-always-cancel on the debt prompt showed 0xF4134, the shortfall showed 0xF41A1"
            end,
        },
        {
            id = "w1_stoker_rom_b_paths_say_their_lines",
            milestone = 1,
            expected = {
                scene = E.Scene.STOKER_MOTEL,
                nuyen_delta = 0,
                facts = { [E.StoryFact.MOTEL_BILL_PAID] = false },
            },
            run = function(host)
                with_policy(host, E.MenuBPolicy.ROM, function()
                    leave_through(host, { { "A", MANAGER_TEXT }, { "B" } },
                        LEAVE_TEXT, "ROM B leave on the manager prompt")
                    leave_through(host,
                        { { "A", MANAGER_TEXT }, { "C", DEBT_TEXT }, { "B" } },
                        REFERRAL_TEXT, "ROM B 0x31 referral on the debt prompt")
                end)
                return "ROM B showed 0xF4134 on the manager and 0xF41A1 on the debt prompt"
            end,
        },
        {
            id = "w1_stoker_debt_insufficient_then_jump_house",
            milestone = 1,
            expected = {
                scene = E.Scene.STOKER_MOTEL,
                nuyen_delta = ONE_SHORT_OF_DEBT - 20,
                panel_actor = "The Jump House",
                facts = { [E.StoryFact.MOTEL_BILL_PAID] = false },
            },
            run = function(host)
                local current = host.snapshot()
                assert(current.nuyen < ONE_SHORT_OF_DEBT,
                    "runner already has " .. tostring(current.nuyen) .. " nuyen")
                assert(host.grant_nuyen(ONE_SHORT_OF_DEBT - current.nuyen))
                leave_through(host,
                    { { "A", MANAGER_TEXT }, { "C", DEBT_TEXT }, { "A" } },
                    REFERRAL_TEXT, "0x213FA with 249 nuyen")
                assert(host.snapshot().nuyen == ONE_SHORT_OF_DEBT,
                    "0x213FA shortfall changed the wallet; " .. describe(host))
                enter_jump_house(host, "the 249-nuyen shortfall")
                return "249 nuyen took the 0x213FA BMI referral, every line rendered, and real Up entered the motel and the Jump House"
            end,
        },
    },
}
