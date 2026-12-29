dofile("decompilation/gameplay/tests_lua/dialogue_test_env.lua")

local Building = require("route_test_support").wrap(require("building"))
local Entries = require("data.building_entries")
local doors = {
    { "event_3", "south_industrial_frontage", 26, "exit_prompt" },
    { "event_5", "jackals_lantern_frontage", 19, "greeter" },
    { "event_7", "rats_nest_shelter", 26, "exit_prompt" },
    { "event_9", "redmond_halloweener_shack", 26, "exit_prompt" },
}

local links = {}
for _, door in ipairs(doors) do
    links[#links + 1] = {
        source_scene = 2, source_event = door[1],
        route_kind = "area_event", script = "area_event_table",
        destination_scene = door[3], route_priority = 0,
        source_route_policy = "resume_source_route",
    }
end
game = {
    modules = {
        world_content_data = {
            entities = {
                source_test = { id = "source_test", links = links },
            },
            areas = { [2] = { { entity_id = "source_test" } } },
        },
    },
}

for _, door in ipairs(doors) do
    local route = Building.resolve_field_location_route({
        scene_id = 2, event_code = door[1], building_interaction_mode = true,
        event_table_available = true,
        event_table = {
            [tonumber(door[1]:match("%d+")) + 1] = door[3],
        },
    })
    local entry = Entries[2][door[1]]
    assert(entry.id == door[2] and entry.mode == door[4],
        "Redmond door classification changed for " .. door[1])
    if door[4] == "greeter" then
        assert(route.entry_dialogue_module == "building_entry" and
               route.entry_location_id == door[2] and
               route.entry_continue_result_id == "enter_scene",
            "Jackal's Lantern did not get its ROM greeter entry")
    else
        assert(route.field_exit_prompt.module == "building_entry" and
               route.field_exit_prompt.location_id == door[2],
            "Redmond street door did not get its ROM exit prompt")
    end
end

print("Redmond building entry tests passed: 4 ROM-classified doors")
