-- Phantom's sign-on page keeps the ROM A/B/C button picks when the player has
-- turned on Pocket Secretary "B BUTTON: ALWAYS CANCEL". ROM 0x1F540 follows a
-- choice record's +4 link on B, so B must open his fee offer instead of closing
-- the conversation. The beat enters his bar through the Scene-5 door.
local kBarScene = 16
local kPhantomX, kPhantomApproachY = 2816, 768 + 0x64 -- route 0x170D2 [C]

local function tap(host, button)
    local ok, problem = host.press(button)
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

return {
    steps = {
        {
            id = "phantom_b_hire_with_always_cancel",
            milestone = 1,
            expected = { scene = kBarScene },
            run = function(host)
                -- Scene-5 door rect x=22016..22527, y=13312..13823 [C].
                assert(host.place_within_scene(5, 22272, 13823 + 0x30))
                host.hold_until_modal("UP", 300)
                assert(host.wait_for_scene(kBarScene, 600),
                    "Scene-5 door did not enter Phantom's bar")
                for _ = 1, 10 do
                    if panel(host) == nil then break end
                    tap(host, "A")
                end
                assert(host.set_menu_b_policy_for_setup("always_cancel"))
                assert(host.place_within_scene(kBarScene, kPhantomX,
                    kPhantomApproachY))
                assert(host.hold_until_modal("UP", 120),
                    "walking up did not reach Phantom")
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
                return "always-cancel B opened Phantom's ROM fee offer"
            end,
        },
    },
}
