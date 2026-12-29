local E = require("enums")
local function console(host, source)
    local result = host.debug_console_lua(source)
    assert(result == "ok", "debug console setup failed: " .. tostring(result))
end

local kTomb = E.Scene.TARISLAR_TOMB
local kAntechamber = E.Scene.TARISLAR_TOMB_ANTECHAMBER
local kExitX = 0x0900
local kExitY = 0x0480
local kExitFrames = 600
local kOutroWaitFrames = 1800

-- Cumulative story conditions, in story order. No attribute or skill check
-- gates the tomb departure (0x5447E) or the Thon outro (0x1DD94).
local kStory = {
    -- Spirit Eyes: gargoyle horn, hell hound pelt, then Licourtrix's
    -- Feathered Scale (0x53D5A-0x53F50). Completing this opens the Thon topic.
    "shaman_met",
    "shaman_item4_given",
    "shaman_pelt_given",
    "serpent_scale_taken",
    "shaman_tasks_done",
    -- Tomb departure gate (0x544D0-0x54510).
    "frosty_met",
    "garden_apts_entered",
    "ito_fight_won",
    "post_ito_briefed",
    "renraku_map_shown",
    "both_maps_shown",
}

local function tap(host, button)
    local ok, problem = host.press(button)
    assert(ok, problem or ("pad input failed: " .. button))
end

local function hold(host, button, frames)
    local ok, problem = host.hold_pad(button, frames)
    assert(ok, problem or ("pad input failed: " .. button))
end

local function assert_story(host)
    local s = host.snapshot()
    for _, fact in ipairs(kStory) do
        assert(s.story_facts[fact] == true,
            "Thon route requires story fact " .. fact)
    end
    -- Spirit Eyes consumes the Feathered Scale (0x53E98).
    assert(s.group_items.feathered_scale == false,
        "the Feathered Scale should have been handed to Spirit Eyes")
    assert(s.group_items.current_run_package == false,
        "an active package run blocks the tomb departure")
end

return {
    steps = {
        {
            id = "prepare_rom_tomb_departure_state_for_live_outro",
            milestone = 29,
            expected = { scene = kTomb },
            setup = function(host)
                console(host, 'local Facts = require("story_facts") for _, fact in ipairs({"' ..
                    table.concat(kStory, '","') .. '"}) do Facts.set(fact, true) end return "ok"')
            end,
            run = function(host)
                assert_story(host)
                -- ROM service 21 writes FFE186=1 at 0x545A6 before scene 54;
                -- the existing W7 route verifies that service. Seed only that
                -- pre-transition state, not the ending result.
                local seeded, seed_error =
                    host.set_field_scene_runtime_state_for_setup(
                        E.FieldSceneRuntimeState.TOMB_DEPARTURE)
                assert(seeded, seed_error or
                    "ROM tomb departure state setup failed")
                return "story conditions set before the live Scene-54 exit"
            end,
        },
        {
            id = "enter_scene_55_through_real_exit_for_live_outro",
            milestone = 29,
            expected = { scene = kAntechamber },
            run = function(host)
                local placed, placement_error = host.place_within_scene(
                    kTomb, kExitX, kExitY)
                assert(placed, placement_error or
                    "could not place within Scene 54 exit bounds")
                local moved, movement_error = host.hold_until_modal(
                    "UP", kExitFrames, kAntechamber)
                assert(host.snapshot().scene == kAntechamber,
                    movement_error or
                    "real Scene-54 UP did not enter Scene 55")
                assert(moved, movement_error or
                    "Scene-54 exit did not start its live continuation")
                assert(host.wait_for_dialogue(180),
                    "Scene-55 arrival page did not open")
                -- ROM chain 0xFDD1A: five pages, the last without MORE.
                local pages = {
                    "Entering the antechamber",
                    "You have arrived in time",
                    "unseen iron grip",
                    "susceptible to physical",
                    "It's all up to you now",
                }
                for index, text in ipairs(pages) do
                    local arrival = host.snapshot()
                    assert(arrival.dialogue_open and
                           arrival.panel_text:find(text, 1, true),
                        "Scene-55 arrival page " .. index ..
                        " missing; got " .. tostring(arrival.panel_text))
                    if index == 1 then
                        assert(arrival.panel_option_count == 1,
                            "Scene-55 arrival page did not offer its ROM MORE choice")
                    end
                    tap(host, "A")
                end
                assert(not host.snapshot().dialogue_open,
                    "Scene-55 arrival dialogue did not return to the field")
                return "real Scene-54 UP reached Scene 55; dismissed all arrival pages"
            end,
        },
        {
            id = "advance_live_scene_55_outro_to_warning_boundary",
            milestone = 29,
            expected = { scene = kAntechamber, karma_delta = { 0, 1, 1 } },
            setup = function(host)
                -- The continuous playthrough enters here after the separate
                -- antechamber-entry route and must carry its own story state.
                assert_story(host)
                console(host, "Debug.max_runner() return Debug.invincible(true)")
            end,
            run = function(host)
                assert_story(host)
                local start = host.snapshot()
                assert(start.field_scene_runtime_state ==
                    E.FieldSceneRuntimeState.TOMB_ANTECHAMBER,
                    "Thon fight did not start in the tomb antechamber state")
                assert(start.world_frame_slot_three_meter == 20,
                    "Thon's boss meter did not start at 20: " ..
                    tostring(start.world_frame_slot_three_meter))

                hold(host, "NEUTRAL", 60)
                hold(host, "B", 1)
                local state = host.snapshot()
                for i = 1, 400 do
                    if state.field_scene_runtime_state ==
                       E.FieldSceneRuntimeState.TOMB_ENDING then
                        break
                    end
                    hold(host, "A", 10)
                    hold(host, "NEUTRAL", 2)
                    state = host.snapshot()
                    assert(state.scene == kAntechamber,
                        "runner left Scene 55 during the Thon fight")
                end
                assert(state.world_frame_slot_three_meter <= 9,
                    "live Scene-55 outro did not open the warning; Thon meter=" ..
                    tostring(state.world_frame_slot_three_meter))
                -- ROM 0x1DD94: tomb state 2, no transition, Thon meter <= 9.
                assert(state.field_scene_runtime_state ==
                    E.FieldSceneRuntimeState.TOMB_ENDING,
                    "Thon meter at or below 9 did not start the outro")

                local wait_ok, warning_opened = pcall(function()
                    return host.wait_for_dialogue(kOutroWaitFrames)
                end)
                if not wait_ok or not warning_opened then
                    state = host.snapshot()
                    error("live Scene-55 outro did not open the warning; " ..
                        "FFE186=" .. tostring(state.field_scene_runtime_state) ..
                        "; FFF140=" ..
                            tostring(state.world_frame_transition_marker) ..
                        "; slot-3 meter=" ..
                            tostring(state.world_frame_slot_three_meter) ..
                        "; wait=" .. tostring(warning_opened))
                end
                local warning = host.snapshot()
                -- ROM 0xFD62C: Licourtrix's warning before the ending.
                assert(warning.dialogue_open and
                       host.count_source_events(
                           "field.activity.scene55_tomb_credits_warning_opened") == 1 and
                       warning.panel_text:find("<Licourtrix's head swivels towards you.>", 1, true) and
                       warning.panel_text:find("You must destroy him.", 1, true),
                    "Scene-55 production path opened an unexpected dialogue; text=" ..
                    tostring(warning.panel_text))
                local confirmed, confirm_error = host.press("A", 1, 0)
                assert(confirmed, confirm_error or
                    "real A did not reach the ending presentation boundary")
                assert(host.count_source_events("ending.presentation.started") == 1,
                    "confirming Licourtrix did not start the ending presentation")
                for _ = 1, 120 do
                    if host.count_source_events(
                        "ending.presentation.loop_complete") > 0 then
                        break
                    end
                    assert(host.advance(10))
                end
                assert(host.count_source_events(
                    "ending.presentation.loop_complete") == 1,
                    "ending presentation did not advance to the credits")
                assert_story(host)
                return "live Thon fight reached Licourtrix's warning and the ending presentation"
            end,
        },
    },
}
