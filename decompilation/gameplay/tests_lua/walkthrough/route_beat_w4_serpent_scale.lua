local E = require("enums")

local kLairEventCenterX = 256 -- Scene-47 record 62, x=0..32 [C: 0x1D54B0]
local kLairEventCenterY = 9984 -- Scene-47 origin y=608 plus record y=0..32 [C]
local kInteractionFrames = 600
local kDialogueWaitFrames = 120
local kConversationInputLimit = 32

local story = E.StoryFact
local item = E.GroupItemId.FEATHERED_SCALE

local function tap(host, button)
    local ok, problem = host.press(button)
    assert(ok, problem or ("pad input failed: " .. button))
end

return {
    steps = {
        {
            id = "prepare_rom_context_for_lair_event",
            milestone = 8,
            expected = {
                scene = E.Scene.FEATHERED_SERPENT_LAIR,
                facts = {
                    [story.SHAMAN_PELT_GIVEN] = true,
                    [story.SERPENT_SCALE_TAKEN] = false,
                },
                flags = { story = { set = { story.SHAMAN_PELT_GIVEN } } },
                group_items = { clear = { item } },
            },
            run = function(host)
                assert(host.set_story_fact_for_setup(
                    E.StoryFlagBit.SHAMAN_PELT_GIVEN, true))
                assert(host.set_story_fact_for_setup(
                    E.StoryFlagBit.SERPENT_SCALE_TAKEN, false))
                -- Enter room 19 northward from room 20. Outside room 19,
                -- the same cell is the northern cave exit (ROM 0xB9C4).
                assert(host.set_field_transition_context_for_setup(20))
                assert(host.place_within_scene(E.Scene.FEATHERED_SERPENT_LAIR,
                    kLairEventCenterX, kLairEventCenterY))
                assert(host.hold_until_modal("UP", kInteractionFrames),
                    "walking north from room 20 did not start the Renraku ambush")
                local ambush = host.snapshot()
                assert(tostring(ambush.panel_text):find("Renraku Strike Team", 1, true),
                    "Renraku ambush text did not open: " .. tostring(ambush.panel_text))
                assert(ambush.script_actor_count == 5,
                    "Renraku ambush did not spawn five actors")
                for _ = 1, 8 do
                    if not host.snapshot().dialogue_open then break end
                    assert(host.advance(35))
                    tap(host, "A")
                end
                assert(not host.snapshot().dialogue_open,
                    "Renraku ambush text did not close")
                assert(host.advance(120))
                return "entered room 19 northward and dismissed the Renraku ambush"
            end,
        },
        {
            id = "complete_serpent_scale_encounter_b8",
            milestone = 8,
            expected = {
                scene = E.Scene.FEATHERED_SERPENT_LAIR,
                facts = { [story.SERPENT_SCALE_TAKEN] = true },
                flags = { story = { set = { story.SERPENT_SCALE_TAKEN } } },
                group_items = { set = { item } },
            },
            run = function(host)
                local placed, placement_error = host.place_within_scene(
                    E.Scene.FEATHERED_SERPENT_LAIR,
                    kLairEventCenterX, kLairEventCenterY)
                assert(placed, placement_error or "lair event placement failed")
                local opened, movement_error = host.hold_until_modal(
                    "UP", kInteractionFrames)
                assert(opened, movement_error or
                    "real UP did not open Scene-47 event 25")
                assert(host.wait_for_dialogue(kDialogueWaitFrames),
                    "Licourtrix dialogue did not open")

                local saw_licourtrix = false
                for _ = 1, kConversationInputLimit do
                    local snapshot = host.snapshot()
                    if not snapshot.dialogue_open then
                        assert(saw_licourtrix,
                            "Licourtrix encounter was not shown")
                        return "live event-25 dialogue granted b8 and Feathered Scale"
                    end
                    saw_licourtrix = saw_licourtrix or
                        snapshot.panel_actor == "Licourtrix"
                    if snapshot.panel_option_count == 2 then
                        -- ROM response B selects the truthful scale answer.
                        tap(host, "B")
                    else
                        tap(host, "A")
                    end
                end
                error("Licourtrix encounter did not return to Scene 47")
            end,
        },
    },
}
