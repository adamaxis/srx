package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local Lodge = require("council_medicine_lodge")
local ShopCatalog = require("data.shop_catalog")
local Items = require("data.items")
local Spells = require("data.spells")
local location_id, selected_choice = "council_medicine_lodge", nil
local prompts, speeches = {}, {}
game = {
    state = { aragorn_freed_told = false, runner_information_bit_4 = false },
    location = { type = "building", id = location_id },
    field = { package_run_status = "none" },
    ui = {
        prompt_text_key = function(id, text_key, choices)
            prompts[#prompts + 1] = { id = id, text_key = text_key, choices = choices }
            assert(selected_choice ~= nil, "unexpected prompt: " .. id)
            for _, choice in ipairs(choices) do if choice == selected_choice then selected_choice = nil; return choice end end
            error("choice " .. selected_choice .. " is not available at " .. id)
        end,
        say = function(text_key) speeches[#speeches + 1] = text_key end,
    },
}
local function reset(choice) selected_choice, prompts, speeches = choice, {}, {} end
reset("hire_shaman")
assert(Lodge.present_field_exit_prompt() == "field_return")
assert(#prompts == 1 and prompts[1].text_key == "council_medicine_lodge.entry.default" and
       prompts[1].choices[1] == "hire_shaman" and prompts[1].choices[2] == "browse_store" and
       prompts[1].choices[3] == "talk_later")
assert(game.state.runner_information_bit_4 == true,
       "command 0xF0 did not set the runner-information flag")
assert(#speeches == 1 and speeches[1] == "hire_shaman_response")
game.state.aragorn_freed_told, game.state.runner_information_bit_4 = true, false
reset("wise_one")
assert(Lodge.present_field_exit_prompt() == "medicine_lodge_wise_one_followup")
assert(prompts[1].choices[3] == "wise_one" and #speeches == 1 and speeches[1] == "wise_one_followup")
game.state.aragorn_freed_told = false
for _, route in ipairs({ { "browse_store", "medicine_lodge_store_requested", 0 },
                         { "talk_later", "field_return", 1, "farewell" } }) do
    reset(route[1])
    assert(Lodge.present_field_exit_prompt() == route[2])
    assert(#speeches == route[3] and (route[4] == nil or speeches[1] == route[4]))
end
for _, route in ipairs({ { "handoff_due", "package_handoff" },
                         { "payment_due", "package_payment" } }) do
    game.field.package_run_status = route[1]
    reset(nil)
    assert(Lodge.present_field_exit_prompt() == "field_return")
    assert(#prompts == 0 and #speeches == 1 and speeches[1] == route[2])
end
game.field.package_run_status, game.location.id = "none", "another_building"
assert(not pcall(Lodge.present_field_exit_prompt),
       "the Medicine Lodge prompt accepted the wrong location")
-- ROM 0x1AAAA7 selects the headings; mode-three rows are at 0x1AAF40, 0x1AAEF8, and 0x1AAEB0.
local expected_inventory = {
    { "magic_spells", "progression_offers", {
        { "hellblast", "Hellblast", 1000 }, { "invisibility", "Invisibility", 1000 },
        { "heal_wounds", "Heal Wounds", 1000 }, { "sleep", "Sleep", 1000 },
        { "rockskin", "Rockskin", 1000 },
    } },
    { "magic_items", "offers", {
        { "fetish", "Fetish", 500 }, { "protection_talisman", "Protection Talisman", 35000 },
    } },
    { "magic_foci", "offers", {
        { "invisibility_focus", "Invisibility Spell Focus", 4000 },
        { "invisibility_focus", "Invisibility Spell Focus", 8000 },
        { "sleep_focus", "Sleep Spell Focus", 4000 },
        { "sleep_focus", "Sleep Spell Focus", 8000 },
        { "confusion_focus", "Confusion Spell Focus", 4000 },
        { "confusion_focus", "Confusion Spell Focus", 8000 },
    } },
}
local store = assert(ShopCatalog.catalog.medicine_lodge)
assert(#store.groups == 4 and store.groups[4].id == "sell" and #store.groups[4].offers == 0)
for group_index, expected_group in ipairs(expected_inventory) do
    local group = assert(store.groups[group_index])
    assert(group.id == expected_group[1], expected_group[1] .. " group differs")
    local offers, expected_rows = group[expected_group[2]], expected_group[3]
    assert(#offers == #expected_rows, expected_group[1] .. " inventory count differs")
    for index, expected in ipairs(expected_rows) do
        local offer, id, definition, price = offers[index]
        if expected_group[1] == "magic_spells" then
            id = Spells.catalog_order[offer.action_code]
            definition, price = Spells.by_id[id], offer.base_cost
        else
            id = Items.catalog_order[offer.type + 1]
            definition = Items.by_id[id]
            local price_tenths = offer.quantity == 0 and 10 or offer.quantity
            price = (definition.purchase_base * price_tenths) // 10
        end
        assert(definition ~= nil and id == expected[1] and definition.name == expected[2] and price == expected[3], expected_group[1] .. " row " .. index .. " differs")
    end
end
print("Council Medicine Lodge tests passed: prompts and named inventory prices")
