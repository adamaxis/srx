local E = require("enums")

local kMitsuhamaRecord95X = 11520
local kMitsuhamaRecord95Y = 3072

return {
    steps = {
        {
            id = "w3_enter_mitsuhama_after_hours",
            milestone = 1,
            expected = {
                scene = E.Scene.RESOURCE_ACTIVITY_30,
                flags = {
                    story = { set = { "owlfeather_asked" } },
                    mode = { set = { E.FieldModeFlagBit.BIT_12 } },
                },
            },
            run = function(host)
                -- ROM 0x53BCC requires OWLFEATHER_ASKED (FFFC1E bit 2) and Mortimer's BIT_12.
                local asked_set, asked_err = host.set_story_fact_for_setup(
                    E.StoryFlagBit.OWLFEATHER_ASKED, true)
                assert(asked_set, asked_err or "ROM Owlfeather prerequisite setup failed")
                local lead_set, lead_error = host.set_field_mode_flag_for_setup(
                    E.FieldModeFlagBit.BIT_12, true)
                assert(lead_set, lead_error or "ROM Mortimer lead setup failed")
                local placed, placement_error = host.place_within_scene(
                    E.Scene.PENUMBRA_DISTRICT, kMitsuhamaRecord95X, kMitsuhamaRecord95Y)
                assert(placed, placement_error or "Mitsuhama exterior setup placement failed")
                local entered, movement_error = host.hold_until_modal(
                    "UP", 600, E.Scene.RESOURCE_ACTIVITY_30)
                assert(entered, movement_error or "real UP did not enter after-hours Mitsuhama")
                assert(host.wait_for_dialogue(120), "Mitsuhama after-hours entry page did not open")
                local ok, err = host.press("A")
                assert(ok, err or "pad A on Mitsuhama after-hours entry failed")
                assert(host.wait_for_scene(E.Scene.RESOURCE_ACTIVITY_30, 180),
                    "Mitsuhama record 95 did not load activity 30")
                return "entered activity 30 through Scene-3 record 95 with real UP"
            end,
        },
    },
}
