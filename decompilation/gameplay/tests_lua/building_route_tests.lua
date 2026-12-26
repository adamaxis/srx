dofile("decompilation/gameplay/tests_lua/dialogue_test_env.lua")

local Building = require("route_test_support").wrap(require("building"))
local E = require("enums")

local function area_link(extra)
    local link = {
        source_scene = 1, source_event = "event_7", route_kind = "area_event",
        script = "area_event_table", destination_scene = 13, destination_mode = "field",
        route_priority = 0,
    }
    for k, v in pairs(extra or {}) do link[k] = v end
    return link
end
local base_link = area_link()
local condition_definitions = {}
local function equal(fact, value)
    return { fact = fact, op = "eq", value = value }
end
local function condition(id, clauses)
    condition_definitions[id] = { all = clauses }
    return id
end
local gated_link = area_link({
    route_priority = 5,
    route_condition_id = condition("test.gated.route", {
        equal("story.frosty_met", true), equal("run.active_id", "package_recovery"),
    }),
    entry_condition_id = condition("test.gated.entry", { equal("story.garden_apts_entered", false) }),
    entry_dialogue_module = "building", entry_dialogue_function = "present_entry_description",
    entry_location_type = "building", entry_location_id = "source_test_location",
    entry_text_profile = "source.test.entry", entry_speaker_id = "source_test_speaker",
    entry_continue_result_id = "continue",
})

game = {
    state = {
        frosty_met = true,
        garden_apts_entered = false,
    },
    active_run = "package_recovery",
    current_run = "employee_recruitment",
    runs = {
        registry = {
            active_run_id = function() return game.active_run end,
            current_offer_id = function() return game.current_run end,
        },
    },
    modules = {
        world_content_data = {
            entities = {
                source_test = { links = { base_link, gated_link } },
            },
            areas = {
                [1] = { { entity_id = "source_test" } },
            },
        },
    },
    content = {
        location_conditions = { schemaVersion = 1,
                                conditions = condition_definitions },
    },
}

local context = {
    scene_id = 1,
    building_interaction_mode = false,
    event_code = "event_7",
    event_index = 7,
    event_table_available = true,
    event_table = { 0, 0, 0, 0, 0, 0, 0, 13 },
    package_run_status = "none",
}

local gated = Building.resolve_field_location_route(context)
assert(gated.kind == "area_event" and gated.area_event_target == 13)
assert(gated.entry_dialogue_module == "building")
assert(gated.entry_dialogue_function == "present_entry_description")
assert(gated.entry_location_id == "source_test_location")
assert(gated.entry_text_profile == "source.test.entry")
assert(gated.entry_speaker_id == "source_test_speaker")
assert(gated.entry_continue_result_id == "continue")
assert(gated.return_anchor == E.FieldLocationReturnAnchor.COLLISION_PROBE_LEAD)
assert(gated.return_facing ==
       E.FieldLocationReturnFacing.FACE_AWAY_FROM_ENTRY)

local unknown_gate = area_link({
    destination_scene = 26, route_priority = 10,
    route_condition_id = condition("test.unknown.route", { equal("story.unimplemented_source_fact", true) }),
})
game.modules.world_content_data.entities.source_test.links = {
    base_link, unknown_gate,
}
local unresolved_route = Building.resolve_field_location_route(context)
assert(unresolved_route.kind == "source_boundary" and
       unresolved_route.boundary_reason:match("condition_unknown") ~= nil and
       unresolved_route.boundary_reason:match("story.unimplemented_source_fact") ~= nil)

unknown_gate.route_priority = -1
local known_higher_priority = Building.resolve_field_location_route(context)
assert(known_higher_priority.kind == "area_event" and
       known_higher_priority.area_event_target == 13)

local unknown_entry = area_link({
    route_priority = 10,
    entry_condition_id = condition("test.unknown.entry", { equal("story.unimplemented_entry_fact", false) }),
    entry_dialogue_module = "building", entry_dialogue_function = "present_entry_description",
    entry_location_type = "building", entry_location_id = "unknown_entry_test",
})
game.modules.world_content_data.entities.source_test.links = {
    unknown_entry,
}
local unresolved_entry = Building.resolve_field_location_route(context)
assert(unresolved_entry.kind == "source_boundary" and
       unresolved_entry.boundary_reason:match("condition_unknown") ~= nil and
       unresolved_entry.boundary_reason:match("story.unimplemented_entry_fact") ~= nil)

game.modules.world_content_data.entities.source_test.links = {
    base_link, gated_link,
}

game.active_run = "none"
local no_active_run = Building.resolve_field_location_route(context)
assert(no_active_run.kind == "area_event" and
       no_active_run.area_event_target == 13)
assert(no_active_run.entry_dialogue_module == nil)

game.active_run = "package_recovery"
game.state.frosty_met = false
local default_route = Building.resolve_field_location_route(context)
assert(default_route.kind == "area_event" and
       default_route.area_event_target == 13)
assert(default_route.entry_dialogue_module == nil)

game.state.frosty_met = true
game.state.garden_apts_entered = true
gated_link.route_condition_id = condition("test.gated.current_run", {
    equal("run.current_offer_id", "employee_recruitment"),
})
local repeat_visit = Building.resolve_field_location_route(context)
assert(repeat_visit.kind == "area_event" and
       repeat_visit.area_event_target == 13)
assert(repeat_visit.entry_dialogue_module == nil)

game.state.garden_apts_entered = false
gated_link.route_condition_id = condition("test.gated.route", {
    equal("story.frosty_met", true),
    equal("run.active_id", "package_recovery"),
})
gated_link.route_priority = 0
local ambiguous = Building.resolve_field_location_route(context)
assert(ambiguous.kind == "source_boundary" and
       ambiguous.boundary_reason:match("route_ambiguous") ~= nil)
assert(ambiguous.entry_dialogue_module == nil)

local function tarislar_link(name, dest, mode, fn, result_id, clauses)
    return {
        source_scene = 1, source_event = "event_7",
        route_kind = "area_event_override", script = "area_event_table",
        destination_scene = dest, destination_mode = mode,
        expected_destination_scene = 13,
        source_route_policy = "suppress_source_route", route_priority = 10,
        route_condition_id = condition("test." .. name .. ".route", clauses),
        entry_condition_id = condition("test." .. name .. ".entry", clauses),
        entry_dialogue_module = "tarislar_apartments",
        entry_dialogue_function = fn, entry_location_type = "building",
        entry_location_id = "puyallup_site_02_tarislar_garden_apartments",
        entry_text_profile = "tarislar.garden.apartments.entry",
        entry_speaker_id = "tarislar_apartments_narrator",
        entry_continue_result_id = result_id,
    }
end
local override_link = tarislar_link(
    "first_entry", 54, "scripted_activity", "present_first_entry",
    "enter_scene_54", {
        equal("story.frosty_met", true),
        equal("story.garden_apts_entered", false),
        equal("field.package_run_status", "none"),
    })
game.state.frosty_met = true
game.state.garden_apts_entered = false
game.modules.world_content_data.entities.source_test.links = {
    base_link, override_link,
}
context.package_run_status = "none"
local first_entry = Building.resolve_field_location_route(context)
assert(first_entry.kind == "area_event" and
       first_entry.area_event_target == 54 and
       first_entry.area_event_destination_mode == "scripted_activity" and
       first_entry.entry_dialogue_module == "tarislar_apartments" and
       first_entry.return_anchor ==
           E.FieldLocationReturnAnchor.COLLISION_PROBE_LEAD and
       first_entry.return_facing ==
           E.FieldLocationReturnFacing.FACE_AWAY_FROM_ENTRY and
       first_entry.entry_continue_result_id == "enter_scene_54")

override_link.source_route_policy = nil
local missing_override_policy = Building.resolve_field_location_route(context)
assert(missing_override_policy.kind == "source_boundary" and
       missing_override_policy.boundary_reason:match(
           "source_route_policy_missing") ~= nil)
override_link.source_route_policy = "suppress_source_route"
local previous_source_destination = context.event_table[8]
context.event_table[8] = 12
local override_source_mismatch = Building.resolve_field_location_route(context)
assert(override_source_mismatch.kind == "source_boundary" and
       override_source_mismatch.boundary_reason:match(
           "source_route_destination_mismatch") ~= nil)
context.event_table[8] = previous_source_destination

local tomb_link = tarislar_link(
    "tomb", 54, "scripted_activity", "present_tomb_departure",
    "enter_scene_54", {
        equal("story.frosty_met", true), equal("story.garden_apts_entered", true),
        equal("story.ito_fight_won", true), equal("story.post_ito_briefed", true),
        equal("story.renraku_map_shown", true), equal("story.both_maps_shown", true),
        equal("field.package_run_status", "none"),
    })
local tomb_requirements = {
    "ito_fight_won", "garden_apts_entered", "renraku_map_shown",
    "both_maps_shown", "post_ito_briefed", "frosty_met",
}
for _, fact_id in ipairs(tomb_requirements) do
    game.state[fact_id] = true
end
game.modules.world_content_data.entities.source_test.links = {
    base_link, tomb_link,
}
local tomb_departure = Building.resolve_field_location_route(context)
assert(tomb_departure.kind == "area_event" and
       tomb_departure.area_event_target == 54 and
       tomb_departure.entry_dialogue_function == "present_tomb_departure" and
       tomb_departure.entry_continue_result_id == "enter_scene_54")
for _, fact_id in ipairs(tomb_requirements) do
    game.state[fact_id] = false
    local denied_tomb_route = Building.resolve_field_location_route(context)
    assert(denied_tomb_route.kind == "area_event" and
           denied_tomb_route.area_event_target == 13 and
           denied_tomb_route.entry_dialogue_module == nil)
    game.state[fact_id] = true
end
context.package_run_status = "payment_due"
local alternate_tomb_route = Building.resolve_field_location_route(context)
assert(alternate_tomb_route.kind == "area_event" and
       alternate_tomb_route.area_event_target == 13 and
       alternate_tomb_route.entry_dialogue_module == nil)
context.package_run_status = "none"

local guarded_link = tarislar_link(
    "guarded", 13, "field", "present_guarded_entry", "enter_scene_13", {
        equal("story.frosty_met", false),
        equal("field.package_run_status", "none"),
    })
game.state.frosty_met = false
game.modules.world_content_data.entities.source_test.links = {
    base_link, guarded_link,
}
local guarded_visit = Building.resolve_field_location_route(context)
assert(guarded_visit.kind == "area_event" and
       guarded_visit.area_event_target == 13 and
       guarded_visit.entry_dialogue_function == "present_guarded_entry" and
       guarded_visit.entry_continue_result_id == "enter_scene_13")

context.package_run_status = "handoff_due"
local alternate_run_route = Building.resolve_field_location_route(context)
assert(alternate_run_route.kind == "area_event" and
       alternate_run_route.area_event_target == 13 and
       alternate_run_route.entry_dialogue_module == nil)
context.package_run_status = "none"
context.event_table[8] = 12
local source_table_mismatch = Building.resolve_field_location_route(context)
assert(source_table_mismatch.kind == "source_boundary" and
       source_table_mismatch.boundary_reason:match(
           "source_route_destination_mismatch") ~= nil)

-- The Inn keeps the ROM's event-table byte as route evidence while its
-- entity-owned Lua tasks handle the indexed title service and generic prompt.
local function make_ctx(scene_id, event_index, event_table, building_mode)
    return {
        scene_id = scene_id, building_interaction_mode = building_mode == true,
        event_code = "event_" .. event_index, event_index = event_index,
        event_table_available = true, event_table = event_table, package_run_status = "none",
    }
end
local inn_context = make_ctx(1, 1, { 0, 53 })
local inn_location = {
    location_type = "building",
    location_id = "puyallup_site_03_tarislar_city_inn",
    location_text_profile = "tarislar.city_inn",
    location_speaker_id = "tarislar_city_inn_manager",
}
game.modules.world_content_data.entities.source_test.links = {
    {
        source_scene = 1,
        source_event = "event_1",
        route_kind = "area_event",
        script = "area_event_table",
        destination_scene = 53,
        destination_mode = "scripted_activity",
        route_priority = 0,
        field_exit_prompt_module = "tarislar_city_inn",
        field_exit_prompt_function = "present_field_exit_prompt",
        location_type = inn_location.location_type, location_id = inn_location.location_id,
        location_text_profile = inn_location.location_text_profile, location_speaker_id = inn_location.location_speaker_id,
    },
    {
        source_scene = 1, source_event = "event_1", route_kind = "field_service",
        script = "lua_field_service", route_priority = 10,
        route_condition_id = condition("test.inn.route", {
            equal("story.motel_bill_paid", true), equal("story.tarislar_asked_shale", false),
            equal("field.package_run_status", "none"),
        }),
        indexed_title_service_module = "tarislar_city_inn",
        indexed_title_service_function = "present_indexed_title_service",
        location_type = inn_location.location_type, location_id = inn_location.location_id,
        location_text_profile = inn_location.location_text_profile, location_speaker_id = inn_location.location_speaker_id,
    },
}
local inn_route_links = game.modules.world_content_data.entities.source_test.links
game.state.motel_bill_paid = true
game.state.tarislar_asked_shale = false
local inn_service = Building.resolve_field_location_route(inn_context)
assert(inn_service.kind == "field_service" and
       inn_service.script == "lua_field_service" and
       inn_service.indexed_title_service.module == "tarislar_city_inn" and
       inn_service.indexed_title_service.function_name ==
           "present_indexed_title_service" and
       inn_service.indexed_title_service.location_id ==
           inn_location.location_id and
       inn_service.return_anchor ==
           E.FieldLocationReturnAnchor.COLLISION_PROBE_LEAD and
       inn_service.return_facing ==
           E.FieldLocationReturnFacing.FACE_AWAY_FROM_ENTRY)

-- Host-owned shop services and Lua-owned services obtain the same generic
-- ROM door-return policy without authored per-link placement fields.
local host_service_context = make_ctx(2, 11, {})
game.modules.world_content_data.entities.source_test.links = {
    {
        source_scene = 2,
        source_event = "event_11",
        route_kind = "field_service",
        script = "host_field_service",
        field_service_id = "ares_weapon_emporium",
        route_priority = 0,
    },
}
game.modules.world_content_data.areas[2] = {
    { entity_id = "source_test" },
}
local host_shop_service =
    Building.resolve_field_location_route(host_service_context)
assert(host_shop_service.kind == "field_service" and
       host_shop_service.script == "host_field_service" and
       host_shop_service.field_service_id == "ares_weapon_emporium" and
       host_shop_service.return_anchor ==
           E.FieldLocationReturnAnchor.COLLISION_PROBE_LEAD and
       host_shop_service.return_facing ==
           E.FieldLocationReturnFacing.FACE_AWAY_FROM_ENTRY)
game.modules.world_content_data.entities.source_test.links = inn_route_links

game.state.tarislar_asked_shale = true
local inn_generic_prompt = Building.resolve_field_location_route(inn_context)
assert(inn_generic_prompt.kind == "area_event" and
       inn_generic_prompt.area_event_target == 53 and
       inn_generic_prompt.field_exit_prompt.module == "tarislar_city_inn" and
       inn_generic_prompt.field_exit_prompt.function_name ==
           "present_field_exit_prompt" and
       inn_generic_prompt.field_exit_prompt.text_profile ==
           "tarislar.city_inn")

inn_context.package_run_status = "handoff_due"
local inn_package_result = Building.resolve_field_location_route(inn_context)
assert(inn_package_result.kind == "area_event" and
       inn_package_result.field_exit_prompt.function_name ==
           "present_field_exit_prompt")

-- Same-map building interactions use an entity-owned Lua task and preserve
-- the ROM door-return policy without a C++ building-specific dispatch.
local motel_context = make_ctx(2, 2, { 20, 26, 26 }, true)
local motel_link = {
    source_scene = 2, source_event = "event_2", route_kind = "dialogue",
    script = "lua_dialogue", route_priority = 0,
    route_condition_id = condition("test.motel.route", {
        equal("story.motel_bill_paid", false), equal("field.package_run_status", "none"),
        equal("field.building_interaction_mode", true),
    }),
    entry_condition_id = condition("test.motel.entry", {
        equal("story.motel_bill_paid", false), equal("field.package_run_status", "none"),
    }),
    entry_dialogue_module = "michael_package", entry_dialogue_function = "stoker_interaction",
    entry_location_type = "motel", entry_location_id = "stoker_motel",
    entry_text_profile = "stoker.motel", entry_speaker_id = "stoker",
}
game.modules.world_content_data.entities.source_test.links = { motel_link }
game.modules.world_content_data.areas[2] = {
    { entity_id = "source_test" },
}
game.state.motel_bill_paid = false
local motel_unpaid = Building.resolve_field_location_route(motel_context)
assert(motel_unpaid.kind == "dialogue" and
       motel_unpaid.script == "lua_dialogue" and
       motel_unpaid.area_event_target == nil and
       motel_unpaid.entry_dialogue_module == "michael_package" and
       motel_unpaid.entry_dialogue_function == "stoker_interaction" and
       motel_unpaid.return_anchor ==
           E.FieldLocationReturnAnchor.COLLISION_PROBE_LEAD and
       motel_unpaid.return_facing ==
           E.FieldLocationReturnFacing.FACE_AWAY_FROM_ENTRY)

-- Same-map contacts carry their ROM-selected dialogue event through the
-- generic route task, without a scene-number dispatch in the host.
local restaurant_contact = {
    source_scene = 10,
    source_event = "event_30",
    route_kind = "dialogue",
    script = "lua_dialogue",
    route_priority = 0,
    entry_dialogue_module = "field_events",
    entry_dialogue_function = "present_location_dialogue",
    entry_location_type = "building",
    entry_location_id = "council_friendship_restaurant",
    entry_text_profile = "jackals_lantern.old_man",
    entry_speaker_id = "jackals_lantern_old_man",
    entry_event_id = "opening",
}
game.modules.world_content_data.entities.source_test.links = {
    restaurant_contact,
}
game.modules.world_content_data.areas[10] = {
    { entity_id = "source_test" },
}
local restaurant_event = Building.resolve_field_location_route({
    scene_id = 10,
    building_interaction_mode = false,
    event_code = "event_30",
    event_index = 30,
    event_table_available = false,
    event_table = {},
    package_run_status = "none",
})
assert(restaurant_event.kind == "dialogue" and
       restaurant_event.entry_dialogue_module == "field_events" and
       restaurant_event.entry_dialogue_function ==
           "present_location_dialogue" and
       restaurant_event.entry_location_id ==
           "council_friendship_restaurant" and
       restaurant_event.entry_event_id == "opening")

-- Scene 15's event 30 is a separate contact in the shared ROM scene. The
-- default continuation is the same no-choice old-man passage, independent of
-- which exterior route loaded the map.
local scene15_contact = {
    source_scene = 15,
    source_event = "event_30",
    route_kind = "dialogue",
    script = "lua_dialogue",
    route_priority = 0,
    entry_dialogue_module = "field_events",
    entry_dialogue_function = "present_location_dialogue",
    entry_location_type = "building",
    entry_location_id = "scene15_unidentified_contact",
    entry_text_profile = "jackals_lantern.old_man",
    entry_speaker_id = "jackals_lantern_old_man",
    entry_event_id = "opening",
}
game.modules.world_content_data.entities.source_test.links = {
    scene15_contact,
}
game.modules.world_content_data.areas[15] = {
    { entity_id = "source_test" },
}
local scene15_event = Building.resolve_field_location_route({
    scene_id = 15,
    building_interaction_mode = false,
    event_code = "event_30",
    event_index = 30,
    event_table_available = false,
    event_table = {},
    package_run_status = "none",
})
assert(scene15_event.kind == "dialogue" and
       scene15_event.script == "lua_dialogue" and
       scene15_event.area_event_target == nil and
       scene15_event.entry_location_id == "scene15_unidentified_contact" and
       scene15_event.entry_text_profile == "jackals_lantern.old_man" and
       scene15_event.entry_speaker_id == "jackals_lantern_old_man" and
       scene15_event.entry_event_id == "opening")

game.state.motel_bill_paid = true
local motel_paid = Building.resolve_field_location_route(motel_context)
assert(motel_paid.kind == "area_event" and
       motel_paid.area_event_target == 26 and
       motel_paid.entry_dialogue_module == nil)

-- Shared field-scene south exits return through the source snapshot when the
-- event-0 table pointer is null; they do not select static field scene 0.
local wanderer_exit_link = {
    source_scene = E.Scene.WANDERER,
    source_event = "event_0",
    route_kind = "source_activity_return",
    script = "source_activity_return",
    route_priority = 0,
}
game.modules.world_content_data.entities.source_test.links = {
    wanderer_exit_link,
}
game.modules.world_content_data.areas[14] = {
    { entity_id = "source_test" },
}
local wanderer_exit = Building.resolve_field_location_route({
    scene_id = 14,
    building_interaction_mode = false,
    event_code = "event_0",
    event_index = 0,
    event_table_available = false,
    event_table = {},
    package_run_status = "none",
})
assert(wanderer_exit.kind == "source_activity_return" and
       wanderer_exit.script == "source_activity_return" and
       wanderer_exit.area_event_target == nil)

game.modules.world_content_data.entities.source_test.links = {
    {
        source_scene = E.Scene.JUMP_HOUSE,
        source_event = "event_0",
        route_kind = "source_activity_return",
        script = "source_activity_return",
        route_priority = 0,
    },
}
game.modules.world_content_data.areas[E.Scene.JUMP_HOUSE] = {
    { entity_id = "source_test" },
}
local function exit_ctx(scene_id, has_table)
    return {
        scene_id = scene_id, building_interaction_mode = false,
        event_code = "event_0", event_index = 0,
        event_table_available = has_table,
        event_table = has_table and { 0 } or {},
        package_run_status = "none",
    }
end
local jump_house_exit = Building.resolve_field_location_route(exit_ctx(E.Scene.JUMP_HOUSE, false))
assert(jump_house_exit.kind == "source_activity_return" and
       jump_house_exit.script == "source_activity_return" and
       jump_house_exit.area_event_target == nil)
local jump_house_exit_with_table = Building.resolve_field_location_route(exit_ctx(E.Scene.JUMP_HOUSE, true))
assert(jump_house_exit_with_table.kind == "source_boundary" and
       jump_house_exit_with_table.boundary_reason:match("source_activity_return_context_mismatch") ~= nil)

-- ROM Scene-18 record 9 at 0x1D5E38 dispatches event 30 through
-- 0xB88A -> 0x20990 for Julius's in-place dialogue. It must not inherit the
-- generic building-exit probe, facing, or music policy.
game.modules.world_content_data.entities.julius_strouther_booth = {
    id = "julius_strouther_booth",
    links = { {
        id = "rom_event_30", source_scene = 18, source_event = "event_30",
        route_kind = "dialogue", script = "lua_dialogue", route_priority = 0,
        entry_dialogue_module = "johnson", entry_dialogue_function = "interaction",
        entry_location_type = "building", entry_location_id = "julius_strouther_booth",
        entry_text_profile = "matchstick.julius_strouther", entry_speaker_id = "julius_strouther",
    } },
}
game.modules.world_content_data.areas[18] = { { entity_id = "julius_strouther_booth" } }
local function in_place_ctx(scene_id)
    return {
        scene_id = scene_id, building_interaction_mode = false,
        event_code = "event_30", event_index = 30, event_table_available = false,
        event_table = {}, package_run_status = "none", transition = { kind = "none" },
    }
end
local function assert_in_place(route, mod)
    assert(route.kind == "dialogue" and route.entry_dialogue_module == mod and
        route.return_anchor == E.FieldLocationReturnAnchor.NONE and
        route.return_facing == E.FieldLocationReturnFacing.PRESERVE_ENTRY and
        route.return_music_policy == E.FieldLocationMusicReturnPolicy.NONE)
end
assert_in_place(Building.resolve_field_location_route(in_place_ctx(18)), "johnson")

-- [C] Scene-19 record 12/event 30 at 0x1D5F50 follows 0xB7B8 -> 0x20990 -> 0x20C78.
game.modules.world_content_data.entities.jackals_lantern_old_man_contact = {
    id = "jackals_lantern_old_man_contact",
    links = { {
        id = "rom_event_30", source_scene = 19, source_event = "event_30",
        route_kind = "dialogue", script = "lua_dialogue", route_priority = 0,
        entry_dialogue_module = "field_events", entry_dialogue_function = "present_location_dialogue",
        entry_location_type = "building", entry_location_id = "jackals_lantern",
        entry_text_profile = "jackals_lantern.old_man",
        entry_speaker_id = "jackals_lantern_old_man", entry_event_id = "opening",
    } },
}
game.modules.world_content_data.areas[19] = { { entity_id = "jackals_lantern_old_man_contact" } }
assert_in_place(Building.resolve_field_location_route(in_place_ctx(19)), "field_events")

-- ROM 0x1FD80..0x20634: table-driven building door entries & package-run prompts.
local BuildingEntry = require("building_entry")
local BuildingEntries = require("data.building_entries")
local json = require("json")
local sf = assert(io.open("decompilation/gameplay/dialogue/speakers.json", "r"))
local speakers = json.decode(sf:read("*a")).profiles
sf:close()
local entry_count = 0
for scene_id, scene_entries in pairs(BuildingEntries) do
    for ev_code, spec in pairs(scene_entries) do
        entry_count = entry_count + 1
        assert(speakers[spec.speaker_id] ~= nil and speakers[spec.speaker_id].text_profile == spec.text_profile, "speaker/profile mismatch: " .. spec.speaker_id)
        local r = Building.resolve_field_location_route({
            scene_id = scene_id, building_interaction_mode = false,
            event_code = ev_code, event_index = tonumber(ev_code:match("%d+")),
            event_table_available = true, event_table = { 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26 },
            package_run_status = "none", transition = { kind = "enter_scene", destination_scene_id = 26 },
        })
        assert(r.kind == "area_event" and r.area_event_target == 26)
        if spec.mode == "exit_prompt" then
            assert(r.field_exit_prompt ~= nil and r.field_exit_prompt.module == "building_entry" and
                r.field_exit_prompt.location_id == spec.id, "missing exit prompt for " .. spec.id)
        else
            assert(r.entry_dialogue_module == "building_entry" and
                r.entry_location_id == spec.id and r.entry_continue_result_id == "enter_scene",
                "missing gated entry for " .. spec.id)
        end
        local spoken, svc = {}, {}
        game.location = { type = "building", id = spec.id }
        game.services = { call = function(ns, op) return svc[ns .. "." .. op] end }
        game.ui = {
            say_text = function(t, hm, sp)
                spoken[#spoken + 1] = { t, hm, sp }
                return true
            end,
            prompt_text = function(_, t)
                spoken[#spoken + 1] = { t, false, spec.speaker_id }
                return svc.pick or "yes"
            end,
        }
        game.field = { package_run_status = E.PackageRunStatus.NONE }
        if spec.mode == "exit_prompt" then
            assert(BuildingEntry.present_exit_prompt() == "field_return" and #spoken >= 1)
        elseif spec.mode == "greeter" then
            assert(BuildingEntry.present_entry() == "enter_scene" and spoken[1][1] == spec.pages[1])
        elseif spec.gate and spec.gate.kind == "frag_bouncer" then
            -- ROM 0x205B6: 20% fight roll (>=8), bouncer 25$ paid/insufficient/no.
            svc["random.bounded_10"], svc["story.place_world_effect_5_3_frag_grenade_bar_fight"] = "roll_8", "spawned"
            assert(BuildingEntry.present_entry() == "field_return" and spoken[1][2] == true and
                spoken[2][1] == spec.gate.fight_text)
            spoken, svc["random.bounded_10"], svc["building.charge_25"], svc.pick = {}, "roll_7", "paid", "yes"
            assert(BuildingEntry.present_entry() == "enter_scene" and spoken[2][1] == spec.gate.prompt and
                spoken[3][1] == spec.gate.paid)
            spoken, svc["building.charge_25"] = {}, "insufficient"
            assert(BuildingEntry.present_entry() == "field_return" and spoken[3][1] == spec.gate.no_money)
            spoken, svc.pick = {}, "no"
            assert(BuildingEntry.present_entry() == "field_return" and spoken[3][1] == spec.gate.refuse)
        elseif spec.gate and spec.gate.kind == "underground_bouncer" then
            -- ROM 0x2038A / 0x22296 / 0x222BA: rep>=6 enters; else 100 nuyen cover charge.
            local party = { [0] = { skills = { reputation = 2 } } }
            game.party = function() return party end
            game.active_slot = function() return 0 end
            game.ui.prompt_text = function(m, t)
                spoken[#spoken + 1] = { t, false, spec.speaker_id }
                if svc.pick ~= nil then return svc.pick end
                return m == spec.gate.cover_menu and "yes" or "enter"
            end
            spoken = {}
            svc["building.charge_100"] = "paid"
            assert(BuildingEntry.present_entry() == "enter_scene" and spoken[2][1] == spec.gate.ask and
                spoken[3][1] == spec.gate.paid)
            spoken = {}
            svc["building.charge_100"] = "insufficient"
            assert(BuildingEntry.present_entry() == "field_return" and spoken[3][1] == spec.gate.no_money)
            spoken = {}
            svc.pick = "no"
            game.ui.prompt_text = function(m, t)
                spoken[#spoken + 1] = { t, false, spec.speaker_id }
                return m == spec.gate.cover_menu and "no" or "enter"
            end
            assert(BuildingEntry.present_entry() == "field_return" and spoken[3][1] == spec.gate.refuse)
            spoken = {}
            party[0].skills.reputation = 6
            assert(BuildingEntry.present_entry() == "enter_scene" and spoken[2][1] == spec.gate.rep_ok)
            spoken = {}
            svc.pick = "leave"
            game.ui.prompt_text = function(_, t)
                spoken[#spoken + 1] = { t, false, spec.speaker_id }
                return svc.pick
            end
            assert(BuildingEntry.present_entry() == "field_return" and spoken[2][1] == spec.gate.leave)
        elseif spec.gate and spec.gate.kind == "icarus_bouncer" then
            -- ROM 0x1FE98 / 0x222DA / 0x2235C: rep>=6 | bit10 | elf companion | refused | info | leave.
            local party = { [0] = { skills = { reputation = 2 } }, [1] = { race = E.RunnerRace.ELF, runner_facts = { lifecycle = { active = false } } } }
            game.party = function() return party end
            game.state, svc.pick = {}, "enter"
            assert(BuildingEntry.present_entry() == "field_return" and spoken[2][1] == spec.gate.refused)
            spoken, party[0].skills.reputation = {}, 6
            assert(BuildingEntry.present_entry() == "enter_scene" and spoken[2][1] == spec.gate.rep_ok)
            spoken, party[0].skills.reputation, game.state[E.StoryFact.MICHAEL_ALIAS_LEARNED] = {}, 2, true
            assert(BuildingEntry.present_entry() == "enter_scene" and spoken[2][1] == spec.gate.caleb_ok)
            spoken, game.state[E.StoryFact.MICHAEL_ALIAS_LEARNED], party[1].runner_facts.lifecycle.active = {}, false, true
            assert(BuildingEntry.present_entry() == "enter_scene" and spoken[2][1] == spec.gate.elf_ok)
            spoken, svc.pick = {}, "info"
            assert(BuildingEntry.present_entry() == "field_return" and spoken[2][1] == spec.gate.info_none)
            spoken, game.state[E.StoryFact.TARISLAR_ASKED_SHALE], svc.pick = {}, true, "info"
            game.ui.prompt_text = function(m, t)
                spoken[#spoken + 1] = { t, false, spec.speaker_id }
                return m == spec.gate.info_menu and "caleb" or "info"
            end
            assert(BuildingEntry.present_entry() == "field_return" and spoken[2][1] == spec.gate.info_prompt and
                spoken[3][1] == spec.gate.info_caleb_unk)
            spoken, svc.pick = {}, "leave"
            game.ui.prompt_text = function(_, t)
                spoken[#spoken + 1] = { t, false, spec.speaker_id }
                return svc.pick
            end
            assert(BuildingEntry.present_entry() == "field_return" and spoken[2][1] == spec.gate.leave)
        end
        local run_fn = spec.mode == "exit_prompt" and BuildingEntry.present_exit_prompt or BuildingEntry.present_entry
        local is_big_rhino = scene_id == 3 and ev_code == "event_5"
        if spec.pickup ~= nil then
            spoken, game.field.package_run_status = {}, E.PackageRunStatus.HANDOFF_DUE
            if is_big_rhino then
                assert(run_fn() == "field_return" and #spoken == 2 and
                    spoken[1][1] == spec.pages[1] and spoken[1][2] == true and
                    spoken[2][1] == spec.pickup and spoken[2][2] == false)
            else
                assert(run_fn() == "field_return" and spoken[1][1] == spec.pickup)
            end
        end
        if spec.dropoff ~= nil then
            spoken, game.field.package_run_status = {}, E.PackageRunStatus.PAYMENT_DUE
            if is_big_rhino then
                assert(run_fn() == "field_return" and #spoken == 2 and
                    spoken[1][1] == spec.pages[1] and spoken[1][2] == true and
                    spoken[2][1] == spec.dropoff and spoken[2][2] == false)
            else
                assert(run_fn() == "field_return" and spoken[1][1] == spec.dropoff)
            end
        end
    end
end
assert(entry_count == 33, "expected 33 registered building doors, got " .. entry_count)

-- ROM 0x2034C-0x20386 and 0x110CCE / 0x110CE2.
do
    local wanderer = BuildingEntries[1].event_0
    local rhino = BuildingEntries[3].event_5
    local wanderer_text = "<This is the Wanderer.||This fairly quiet bar averages about one fight every three hours.>"
    local fight_text = "<It appears one of those fights is happening now.||You are swept up in a wild melee that moves outside the bar.>"
    local rhino_text = "<This restaurant is called The Big Rhino.||It specializes in ork gourmet dishes and is actually quite popular with those who can stomach dishes like live worms and sprouts.>"
    local fight_spawn = "story.place_world_effect_1_3_frag_grenade_bar_fight"
    local events, current_roll

    game.services = {
        call = function(ns, op)
            local service = ns .. "." .. op
            events[#events + 1] = { service = service }
            if service == "random.bounded_100" then
                return "roll_" .. current_roll
            elseif service == fight_spawn then
                return "spawned"
            end
            error("unexpected building entry service: " .. service)
        end,
    }
    game.ui = {
        say_text = function(text, more, speaker, profile)
            events[#events + 1] = {
                text = text, more = more, speaker = speaker, profile = profile,
            }
            return true
        end,
    }

    local function visit(spec, status, roll, expected)
        events = {}
        current_roll = roll
        game.location = { type = "building", id = spec.id }
        game.field = { package_run_status = status }
        game.state = { pending_world_effect = true }
        local result = BuildingEntry.present_entry()
        local expected_result = status == E.PackageRunStatus.NONE and
            (spec ~= wanderer or roll < 75) and "enter_scene" or "field_return"
        assert(result == expected_result, spec.id .. ": unexpected result " .. tostring(result))
        assert(#events == #expected, spec.id .. ": unexpected number of events " .. #events)
        for i, want in ipairs(expected) do
            local got = events[i]
            if type(want) == "string" then
                assert(got.service == want, spec.id .. ": unexpected service at event " .. i)
            else
                assert(got.text == want[1], spec.id .. ": unexpected dialogue at event " .. i)
                assert(got.more == want[2], spec.id .. ": unexpected MORE at event " .. i)
                assert(got.speaker == spec.speaker_id and got.profile == spec.text_profile)
            end
        end
    end

    for _, roll in ipairs({ 0, 74 }) do
        visit(wanderer, E.PackageRunStatus.NONE, roll, {
            "random.bounded_100",
            { wanderer_text, false },
        })
        assert(game.state.pending_world_effect == true)
    end

    for _, roll in ipairs({ 75, 99 }) do
        visit(wanderer, E.PackageRunStatus.NONE, roll, {
            "random.bounded_100",
            fight_spawn,
            { wanderer_text, true },
            { fight_text, false },
        })
        assert(game.state.pending_world_effect == false)
    end

    local packages = {
        { status = E.PackageRunStatus.HANDOFF_DUE, key = "pickup" },
        { status = E.PackageRunStatus.PAYMENT_DUE, key = "dropoff" },
    }
    for _, package in ipairs(packages) do
        visit(wanderer, package.status, 75, {
            { wanderer[package.key], false },
        })
        assert(game.state.pending_world_effect == true)
    end

    visit(rhino, E.PackageRunStatus.HANDOFF_DUE, 75, {
        { rhino_text, true },
        { "<An ork politely approaches you.||Once told why you're here, he hands over the package.>", false },
    })
    visit(rhino, E.PackageRunStatus.PAYMENT_DUE, 75, {
        { rhino_text, true },
        { "<An ork maitre d' asks if he can seat you.||You give him the package and he pays you for your efforts.>", false },
    })
    visit(rhino, E.PackageRunStatus.NONE, 75, {
        { rhino_text, false },
    })

    local other = BuildingEntries[0].event_6
    for _, package in ipairs(packages) do
        visit(other, package.status, 75, {
            { other[package.key], false },
        })
    end
end

-- ROM 0x1D6290 -> 0x20990 -> 0x20C78: Scene 16 (Frag Grenade) corner booth event_30.
local s16_booth = Building.resolve_field_location_route(make_ctx(16, 30, {}, true))
assert(s16_booth.kind == "dialogue" and s16_booth.entry_dialogue_module == "field_events" and
    s16_booth.entry_text_profile == "jackals_lantern.old_man" and
    s16_booth.entry_speaker_id == "jackals_lantern_old_man" and s16_booth.entry_event_id == "opening")

print("building route tests passed: conditional variants and entry tasks")
