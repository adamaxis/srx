-- Phantom's sign-on page keeps the ROM A/B/C button picks when the player has
-- turned on Pocket Secretary "B BUTTON: ALWAYS CANCEL". ROM 0x1F540 follows a
-- choice record's +4 link on B, so B must open his fee offer instead of closing
-- the conversation. The beat rides a cab from seg2_end (220 nuyen) to Scene 5
-- and enters through Frag Grenade's ROM 0x205B6 25-nuyen bouncer gate.
local E = require("enums")
local Taxi = require("data.taxi_destinations")
local kBarScene = 16
local kPhantomX, kPhantomApproachY = 2816, 768 + 0x64 -- route 0x170D2 [C]

local function tap(host, button, hold, settle)
    local ok, problem
    if hold == nil then
        ok, problem = host.press(button)
    elseif settle == nil then
        ok, problem = host.press(button, hold)
    else
        ok, problem = host.press(button, hold, settle)
    end
    assert(ok, problem or ("pad input failed: " .. button))
end

local function panel(host)
    local snapshot = host.snapshot()
    return snapshot.dialogue_open and tostring(snapshot.panel_text) or nil
end

local function expect_panel(host, text, after)
    local shown = panel(host)
    assert(shown ~= nil and shown:find(text, 1, true),
        after .. " should show " .. string.format("%q", text) ..
        "; panel=" .. string.format("%q", tostring(shown)))
end

local function ride_to_renraku(host)
    assert(host.place_within_scene(E.Scene.SALISH_SHIDHE, 7424, 2304))
    assert(host.hold_until_modal("UP", 600), "Salish taxi terminal did not open")
    tap(host, "A")
    assert(host.wait_for_taxi_selector(180), "Salish cab map did not open")
    local moves = (Taxi.region_to_cursor[Taxi.Region.RENRAKU_ARCOLOGY] -
        Taxi.region_to_cursor[Taxi.Region.SALISH_SHIDHE]) % #Taxi.cursor_to_region
    for _ = 1, moves do tap(host, "LEFT") end
    tap(host, "A")
    assert(host.wait_for_dialogue(120), "Renraku fare dialogue did not open")
    tap(host, "A")
    tap(host, "A")
    for _ = 1, 120 do
        local s = host.snapshot()
        if s.panel_open and s.panel_text:find("Hop in, chum.", 1, true) then
            tap(host, "A", 1, 60)
            assert(host.wait_for_scene(5, 180), "cab did not reach Renraku Arcology")
            return
        end
        assert(host.advance(1))
    end
    error("taxi never presented its ride page")
end

return {
    steps = {
        {
            id = "phantom_b_hire_with_always_cancel",
            milestone = 1,
            expected = { scene = kBarScene, nuyen_delta = -45 },
            run = function(host)
                ride_to_renraku(host)
                -- Scene-5 door rect x=22016..22527, y=13312..13823 [C].
                assert(host.place_within_scene(5, 22272, 13823 + 0x30))
                local nuyen_before = host.snapshot().nuyen
                assert(host.hold_until_modal("UP", 300),
                    "Scene-5 door did not open Frag Grenade entry dialogue")
                assert(host.wait_for_dialogue(120))
                expect_panel(host, "Renraku's attempt at counter-culture",
                    "Frag Grenade entry description")
                tap(host, "A")
                expect_panel(host, "25$ to get in.", "Frag Grenade bouncer prompt")
                tap(host, "A")
                expect_panel(host, "OK.  Go on in.", "Frag Grenade paid confirmation")
                tap(host, "A", 1, 1)
                assert(host.wait_for_scene(kBarScene, 600),
                    "Scene-5 door did not enter Phantom's bar after paying 25 nuyen")
                assert(host.snapshot().nuyen == nuyen_before - 25,
                    "Frag Grenade bouncer did not charge 25 nuyen")
                assert(host.set_menu_b_policy_for_setup("always_cancel"))
                local found = false
                for _, dx in ipairs({ 0, -64, 64, -128, 128, -192, 192 }) do
                    assert(host.place_within_scene(
                        kBarScene, kPhantomX + dx, kPhantomApproachY))
                    if host.hold_until_modal("UP", 60) then
                        found = true
                        break
                    end
                end
                assert(found, "walking up did not reach Phantom")
                assert(host.wait_for_dialogue(120))
                expect_panel(host, "A wired elf gives you the once-over.",
                    "talking to Phantom")
                -- 0x1F38A draws his 64x80 contact portrait at (8,32); compare
                -- it with an independent GPGX capture of this page.
                local reference = host.asset_root ..
                    "/../gameplay/tests_lua/fixtures/phantom_talk_gpgx.png"
                local mismatches = host.frame_mismatches(reference, 8, 32, 64, 80)
                assert(mismatches == 0, "Phantom portrait differs from GPGX in " ..
                    mismatches .. " pixels")
                tap(host, "B")
                expect_panel(host, "I charge $570 for a single run.",
                    "B on the sign-on row")
                tap(host, "A")
                expect_panel(host, "You don't seem to have the right stuff",
                    "short-term hire without 570 nuyen")
                tap(host, "A")
                expect_panel(host, "A wired elf gives you the once-over.",
                    "the refusal page")
                tap(host, "C")
                assert(panel(host) == nil, "C did not end the conversation")
                -- ROM 0x1D6290: Scene-16 corner booth event 30 (x=256..287, y=32..63).
                assert(host.place_within_scene(kBarScene, 4352, 1152))
                assert(host.hold_until_modal("UP", 90), "Frag Grenade corner booth did not open")
                assert(host.wait_for_dialogue(120))
                expect_panel(host, "An old man flashes his gums at you.", "Frag Grenade corner booth")
                tap(host, "A")
                assert(panel(host) == nil, "corner booth dialogue did not close")
                return "paid Frag Grenade 25$ bouncer; verified Phantom and corner booth"
            end,
        },
    },
}
