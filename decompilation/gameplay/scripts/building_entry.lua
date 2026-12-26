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

local function spawn_bar_fight(g)
    local placement = StoryState.place_world_effect(g.fight_scene, {
        actors = g.fight_actors, sequence_id = g.fight_seq,
    })
    if placement == "spawned" then
        game.state.pending_world_effect = false
        return true
    end
    return false
end

local function run_random_bar_fight(entry, g)
    -- ROM 0x2034C-0x20386: a quarter of ordinary visits start a street fight.
    local roll = roll_bounded(100)
    if roll ~= nil and roll >= g.threshold then
        spawn_bar_fight(g)
        say(entry, entry.pages[1], true)
        say(entry, g.fight_text, false)
        return true
    end
    say(entry, entry.pages[1], false)
    return false
end

local function run_frag_bouncer(entry, g)
    -- ROM 0x205B6 -> 0x110E96 (MORE) -> cmd 0x53 (0x2223E) -> cmd 0x54 (0x22276).
    say(entry, entry.pages[1], true)
    local roll = roll_bounded(10)
    if roll ~= nil and roll >= 8 then
        if spawn_bar_fight(g) then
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

local function has_active_elf_companion(party)
    for slot = 1, 2 do
        local m = type(party) == "table" and party[slot] or nil
        local life = type(m) == "table" and type(m.runner_facts) == "table" and m.runner_facts.lifecycle or nil
        if life and life.active == true and m.race == E.RunnerRace.ELF then return true end
    end
    return false
end

local function run_icarus_bouncer(entry, g)
    -- ROM 0x1FE98 -> cmd 0x57 (0x222DA: rep>=6 | bit10 | elf) / cmd 0x58 (0x2235C).
    local picked = game.ui.prompt_text(g.menu, entry.pages[1], {
        { id = "enter", label = "I'd like to go in." },
        { id = "info", label = "I'm looking for some information." },
        { id = "leave", label = "I'll talk to you later, chum." },
    }, entry.speaker_id, entry.text_profile)
    local st = game.state or {}
    if picked == "enter" then
        local party = type(game.party) == "function" and game.party() or nil
        local lead = type(party) == "table" and party[0] or nil
        local rep = type(lead) == "table" and type(lead.skills) == "table" and lead.skills.reputation or 0
        local allow_text = rep >= 6 and g.rep_ok
            or (st[E.StoryFact.MICHAEL_ALIAS_LEARNED] == true and g.caleb_ok)
            or (has_active_elf_companion(party) and g.elf_ok)
            or nil
        say(entry, allow_text or g.refused, false)
        return allow_text == nil
    elseif picked == "info" then
        local opts, replies = {}, {}
        local function add(id, label, reply)
            opts[#opts + 1] = { id = id, label = label }
            replies[id] = reply
        end
        if st[E.StoryFact.TARISLAR_ASKED_SHALE] == true then
            if st[E.StoryFact.MICHAEL_ALIAS_LEARNED] == true then
                add("caleb", "What can you tell me about Caleb Brightmore?", g.info_caleb_known)
            elseif st[E.StoryFact.MICHAEL_MISSION_TOLD] ~= true then
                add("caleb", "What can you tell me about Caleb Brightmore?", g.info_caleb_unk)
            end
            if st[E.StoryFact.OWLFEATHER_ASKED] ~= true then
                add("owl", "Do you know where I can find David Owlfeather?", g.info_owlfeather)
            end
        end
        if st[E.StoryFact.MAKO_DEFEATED] == true or
           st[E.StoryFact.GILLIAN_INITIATION] == true or
           st[E.StoryFact.GARDEN_APTS_ENTERED] == true then
            add("ellisia", "What can you tell me about Ellisia?", g.info_ellisia)
        end
        if #opts == 0 then
            say(entry, g.info_none, false)
            return true
        end
        local topic = game.ui.prompt_text(g.info_menu, g.info_prompt, opts, entry.speaker_id, entry.text_profile)
        say(entry, replies[topic] or g.info_none, false)
        return true
    end
    say(entry, g.leave, false)
    return true
end

local function run_underground_bouncer(entry, g)
    -- ROM 0x2038A -> cmd 0x55 (0x22296: active runner rep >= 6) -> cmd 0x56 (0x222BA: 100 nuyen).
    local picked = game.ui.prompt_text(g.menu, entry.pages[1], {
        { id = "enter", label = "I'd like to go in." },
        { id = "leave", label = "I'll talk to you later, chum." },
    }, entry.speaker_id, entry.text_profile)
    if picked ~= "enter" then
        say(entry, g.leave, false)
        return true
    end
    local party = type(game.party) == "function" and game.party() or nil
    local slot = type(game.active_slot) == "function" and game.active_slot() or 0
    local runner = type(party) == "table" and (party[slot] or party[0]) or nil
    local rep = type(runner) == "table" and type(runner.skills) == "table" and tonumber(runner.skills.reputation) or 0
    if rep >= 6 then
        say(entry, g.rep_ok, false)
        return false
    end
    local pay = game.ui.prompt_text(g.cover_menu, g.ask, {
        { id = "yes", label = g.pay_label }, { id = "no", label = "No." },
    }, entry.speaker_id, entry.text_profile)
    if pay ~= "yes" then
        say(entry, g.refuse, false)
    elseif game.services.call("building", "charge_" .. g.fee) == "paid" then
        say(entry, g.paid, false)
        return false
    else
        say(entry, g.no_money, false)
    end
    return true
end

local function run_dialogue(entry)
    local status = game.field and game.field.package_run_status or nil
    local package_text = nil
    if status == E.PackageRunStatus.HANDOFF_DUE and entry.pickup ~= nil then
        package_text = entry.pickup
    elseif status == E.PackageRunStatus.PAYMENT_DUE and entry.dropoff ~= nil then
        package_text = entry.dropoff
    end
    if package_text ~= nil then
        if entry.introduce_package_dialogue then
            for _, page in ipairs(entry.pages) do
                say(entry, page, true)
            end
        end
        say(entry, package_text, false)
        return true
    end
    if entry.gate ~= nil then
        if entry.gate.kind == "random_bar_fight" then
            return run_random_bar_fight(entry, entry.gate)
        end
        if entry.gate.kind == "frag_bouncer" then return run_frag_bouncer(entry, entry.gate) end
        if entry.gate.kind == "icarus_bouncer" then return run_icarus_bouncer(entry, entry.gate) end
        if entry.gate.kind == "underground_bouncer" then return run_underground_bouncer(entry, entry.gate) end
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
