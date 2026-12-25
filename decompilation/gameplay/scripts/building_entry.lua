-- Consolidated ROM-derived building door entry & greeter handler (0x1FD80..0x20634).
local E = require("enums")
local Entries = require("data.building_entries")
local StoryState = require("story_state")

local BuildingEntry = {}

local function find_by_id(id)
    for _, scene_entries in pairs(Entries) do
        for _, entry in pairs(scene_entries) do
            if entry.id == id then return entry end
        end
    end
    return nil
end

function BuildingEntry.attach_default(route, context)
    if route.kind ~= "area_event" or context.building_interaction_mode or
       route.entry_dialogue_module ~= nil or route.field_exit_prompt ~= nil or
       route.indexed_title_service ~= nil then
        return route
    end
    local scene_entries = Entries[context.scene_id]
    local entry = scene_entries and scene_entries[context.event_code] or nil
    if entry == nil then return route end
    if entry.mode == "exit_prompt" then
        route.field_exit_prompt = {
            module = "building_entry", function_name = "present_exit_prompt",
            location_type = "building", location_id = entry.id,
            text_profile = entry.text_profile, speaker_id = entry.speaker_id,
        }
    else
        route.entry_dialogue_module = "building_entry"
        route.entry_dialogue_function = "present_entry"
        route.entry_location_type = "building"
        route.entry_location_id = entry.id
        route.entry_text_profile = entry.text_profile
        route.entry_speaker_id = entry.speaker_id
        route.entry_continue_result_id = "enter_scene"
    end
    return route
end

local function say(entry, text, has_more)
    assert(game.ui.say_text(text, has_more == true, entry.speaker_id,
        entry.text_profile), "building_entry page could not be presented")
end

local function roll_bounded(bound)
    local res = game.services and game.services.call("random", "bounded_" .. bound) or nil
    local digits = type(res) == "string" and res:match("^roll_(%d+)$") or nil
    local value = digits and tonumber(digits) or nil
    if value == nil or value < 0 or value >= bound then return nil end
    return value
end

local function run_frag_bouncer(entry, g)
    -- ROM 0x205B6 -> 0x110E96 (MORE) -> cmd 0x53 (0x2223E) -> cmd 0x54 (0x22276).
    say(entry, entry.pages[1], true)
    local roll = roll_bounded(10)
    if roll ~= nil and roll >= 8 then
        local placement = StoryState.place_world_effect(g.fight_scene, {
            actors = g.fight_actors, sequence_id = g.fight_seq,
        })
        if placement == "spawned" then
            game.state.pending_world_effect = false
            say(entry, g.fight_text, false)
            return true
        end
    end
    local picked = game.ui.prompt_text(g.menu, g.prompt, {
        { id = "yes", label = "Yes." }, { id = "no", label = "No." },
    }, entry.speaker_id, entry.text_profile)
    if picked == "yes" then
        local charged = game.services.call("building", "charge_" .. g.fee)
        if charged == "paid" then
            say(entry, g.paid, false)
            return false
        end
        say(entry, g.no_money, false)
        return true
    end
    say(entry, g.refuse, false)
    return true
end

local function run_dialogue(entry)
    local status = game.field and game.field.package_run_status or nil
    if status == E.PackageRunStatus.HANDOFF_DUE and entry.pickup ~= nil then
        say(entry, entry.pickup, false)
        return true
    elseif status == E.PackageRunStatus.PAYMENT_DUE and entry.dropoff ~= nil then
        say(entry, entry.dropoff, false)
        return true
    end
    if entry.gate ~= nil and entry.gate.kind == "frag_bouncer" then
        return run_frag_bouncer(entry, entry.gate)
    end
    local choice = entry.choice
    if choice ~= nil then
        local picked = game.ui.prompt_text(choice[1], entry.pages[1], {
            { id = "yes", label = choice[2] }, { id = "no", label = choice[3] },
        }, entry.speaker_id, entry.text_profile)
        say(entry, picked == "yes" and choice[4] or choice[5], false)
        return false
    end
    for i = 1, #entry.pages do
        say(entry, entry.pages[i], i < #entry.pages)
    end
    return false
end

local function active_entry()
    local loc = game.location
    local entry = type(loc) == "table" and find_by_id(loc.id) or nil
    assert(entry ~= nil, "building_entry ran without a registered building id")
    return entry
end

function BuildingEntry.present_exit_prompt()
    run_dialogue(active_entry())
    return "field_return"
end

function BuildingEntry.present_entry()
    if run_dialogue(active_entry()) then return "field_return" end
    return "enter_scene"
end

return BuildingEntry
