package.path = "decompilation/gameplay/scripts/?.lua;" .. package.path
local DeathDrops = require("actor.death_drops")
local ITEM_IDS = require("data.items").catalog_order
local X, Y, TILE = 8192, 9216, 128
local passed, total = 0, 0
local function check(condition, message)
    total = total + 1
    if condition then passed = passed + 1 else print("FAIL " .. message) end
end

local function key(request)
    if request == nil then return "none" end
    if request.kind == "item" then return "item:" .. request.item_id end
    return request.amount and request.kind .. ":" .. request.amount or request.kind
end

-- The live action named by a profile suffix (template +0x56/+0x57).
local function action_of(profile_id)
    local kind, code = profile_id:match("_(%l+)(%x%x)$")
    if kind == "item" then return "item", ITEM_IDS[tonumber(code, 16)] end
    return kind == "spell" and "spell" or "none", nil
end

local function context(profile_id, mode, region, roll, changes)
    local action_kind, action_item_id = action_of(profile_id)
    local value = {
        actor_id = "drop-table-actor", profile_id = profile_id,
        action_kind = action_kind, action_item_id = action_item_id,
        world_position = { x = X, y = Y },
        death_drop = { field_mode = mode, actor_kind = "other", region_index = region,
            pending_scene_record = false, pickup_slot_available = true,
            special_drop_flags = { gargoyle_horn = false, hell_hound_pelt = false } },
        rolls = 0 }
    value.ai_random_bound = function(bound)
        check(bound == 100, "death table requests the source 0-99 roll")
        value.rolls = value.rolls + 1
        return roll
    end
    for name, replacement in pairs(changes or {}) do value.death_drop[name] = replacement end
    return value
end

-- ROM templates (0x44BC; drop_spec section 4): rule and what the 15% 0x5A row
-- really drops. 0x16C84 stores the 1-based +0x57 and 0x1343C adds one more.
local L = "location_table"
local CREATURE_SPEC = {
    { "pedestrian_k0b_none00", L }, { "corp_guard_k05_item06", L, "predator" },
    { "guard1_k05_item03", L, "security_500" }, { "bodyguard_k05_item07", L, "ak_97" },
    { "lone11_k05_item03", L, "security_500" }, { "lone11_k0b_item03", L, "security_500" },
    { "lone12_k05_item07", L, "ak_97" }, { "lone13_k05_item0a", L, "allegiance" },
    { "lone_detectiv_k05_item07", L, "ak_97" }, { "lonemage_k0a_spell01", L },
    { "eye5r_1_k07_item01", L, "model_101t" }, { "eye5r_2_k07_item04", L, "warhawk" },
    { "mafia_eye5r_k07_item0c", L, "frag" }, { "strike_team_k07_item06", L, "predator" },
    { "strike_team_k07_item08", L, "hk227_s" }, { "weenr1_k08_none00", L },
    { "weenr2_k08_item01", L, "model_101t" }, { "yakuza_weenr_k08_item0a", L, "allegiance" },
    { "ork_ganger_k04_none00", L }, { "bandersnatch_k04_none00", L },
    { "vampire_k09_none00", L }, { "gator_shaman_k09_spell02", L },
    { "rat_shaman_k0b_spell05", L }, { "indian_warior_k0b_item05", L, "max_power" },
    { "elven_mage_k06_spell09", L }, { "thon_k0f_spell01", L },
    { "ghoul1_k07_none00", "ghoul_table" }, { "hell_hound_k0c_none00", "hell_hound_pelt" },
    { "gargoyle_k0d_none00", "gargoyle_horn" }, { "wendigo_k0e_none00", "never" },
}

local function collect(request)
    local runner = { inventory_item_codes = { 1, 0, 0, 0, 0, 0, 0, 0 }, clips = 0, nuyen = 100 }
    local phase = DeathDrops.needs_pickup_phase_roll(request, runner.inventory_item_codes)
    return DeathDrops.collect_pickup(request, runner, phase and 0 or nil)
end

local creature_count = 0
for _ in pairs(DeathDrops.creatures) do
    creature_count = creature_count + 1
end
check(creature_count == 28, "one drop record per named ROM creature template")
for _, row in ipairs(CREATURE_SPEC) do
    local profile, rule, weapon = row[1], row[2], row[3]
    local record = DeathDrops.creatures[DeathDrops.creature_for_profile(profile)]
    check(record ~= nil and record.rule == rule, profile .. " uses the ROM " .. rule .. " branch")
    -- Building-table roll 0 is the 0x5A own-weapon row; specials ignore it.
    local value = context(profile, "resource_scene", nil, 0,
        { special_drop_flags = { gargoyle_horn = true, hell_hound_pelt = true } })
    local request = DeathDrops.resolve(value)
    local expected = weapon and "item:" .. weapon or
        ((rule == "gargoyle_horn" or rule == "hell_hound_pelt") and rule or "none")
    check(key(request) == expected, profile .. " forced drop is " .. expected .. ", got " .. key(request))
    if request ~= nil then
        check(request.world_x == X + TILE and request.world_y == Y + TILE,
              profile .. " pickup sits one scene tile from the corpse")
        local got = collect(request)
        check(got ~= nil and got.collected == true and (got.item_id == nil or
              got.item_id == weapon), profile .. " forced drop can be picked up")
    end
end

local function check_distribution(label, profile, mode, region, expected, changes)
    local counts = {}
    for roll = 0, 99 do
        local outcome = key(DeathDrops.resolve(context(profile, mode, region, roll, changes)))
        counts[outcome] = (counts[outcome] or 0) + 1
    end
    for outcome, amount in pairs(expected) do
        check(counts[outcome] == amount, label .. " selects " .. outcome .. " for " ..
              amount .. " of 100 source rolls, got " .. tostring(counts[outcome]))
    end
end

local GUARD = "corp_guard_k05_item06"
check_distribution("building table 0x16CF0", GUARD, "resource_scene", nil, {
    ["item:predator"] = 15, ["clips:3"] = 10, ["item:medkit"] = 10,
    ["item:frag"] = 10, none = 55 })
check_distribution("scene 0 table 0x16D04", GUARD, "ordinary", 0, {
    ["item:predator"] = 15, ["clips:2"] = 10, ["item:medkit"] = 10,
    ["nuyen:20"] = 10, none = 55 })
for _, region in ipairs({ 1, 2 }) do
    check_distribution("scene " .. region .. " table 0x16D18", GUARD, "ordinary", region, {
        ["nuyen:25"] = 15, ["item:medkit"] = 10, ["nuyen:10"] = 15, none = 60 })
end
for _, region in ipairs({ 3, 5 }) do
    check_distribution("scene " .. region .. " table 0x16D28", GUARD, "ordinary", region, {
        ["item:predator"] = 15, ["clips:2"] = 10, ["nuyen:25"] = 10,
        ["nuyen:50"] = 15, none = 50 })
end
for _, region in ipairs({ 4, 6, 7, 8, 9 }) do
    check_distribution("scene " .. region .. " table 0x16D3C", GUARD, "ordinary", region, {
        ["item:predator"] = 15, ["item:medkit"] = 10, ["nuyen:5"] = 10,
        ["item:fetish"] = 15, none = 50 })
end
check_distribution("spellcaster own-weapon row", "lonemage_k0a_spell01", "ordinary", 0, {
    none = 70, ["clips:2"] = 10, ["item:medkit"] = 10, ["nuyen:20"] = 10 })
local GHOUL_ROWS = { ["nuyen:10"] = 20, ["nuyen:15"] = 15, ["nuyen:25"] = 10, none = 55 }
check_distribution("ghoul table 0x16D50", "ghoul1_k07_none00", "ordinary", 0, GHOUL_ROWS)
check_distribution("ghoul table skips the mode/FFFC0E gates", "ghoul1_k07_none00",
    "unsupported", nil, GHOUL_ROWS, { pending_scene_record = true })
check_distribution("ghoul in a building uses 0x16CF0", "ghoul1_k07_none00",
    "resource_scene", nil, { ["clips:3"] = 10, ["item:medkit"] = 10,
    ["item:frag"] = 10, none = 70 })
check(DeathDrops.resolve(context(GUARD, "ordinary", 10, 0)) == nil,
      "scenes past the ten-entry pointer table do not drop")

local function no_roll(profile, changes)
    local value = context(profile, "ordinary", 0, 0, changes)
    local request = DeathDrops.resolve(value)
    check(value.rolls == 0, profile .. " gated or special branch consumes no source roll")
    return request
end
check(no_roll(GUARD, { field_mode = "unsupported" }) == nil, "world modes 1/3 do not drop")
check(no_roll(GUARD, { pending_scene_record = true }) == nil, "FFFC0E scenes block ordinary drops")
check(no_roll(GUARD, { pickup_slot_available = false }) == nil, "a full pickup pool blocks drops")
check(no_roll("wendigo_k0e_none00") == nil, "Wendigo never drops")
check(no_roll("gargoyle_k0d_none00") == nil, "Gargoyle Horn stays gated by FFFC40 bit 0")
check(no_roll("hell_hound_k0c_none00") == nil, "Hell Hound Pelt stays gated by FFFC40 bit 1")
local hound = context("hell_hound_k0c_none00", "unsupported", nil, 0,
    { special_drop_flags = { hell_hound_pelt = true } })
local pelt = DeathDrops.resolve(hound)
check(pelt ~= nil and pelt.linked_actor_id == hound.actor_id and hound.rolls == 0,
      "Hell Hound Pelt links its corpse in any world mode without a roll")
check(key(no_roll("dynamic_k0d_none00", { actor_kind = "gargoyle",
    special_drop_flags = { gargoyle_horn = true } })) == "gargoyle_horn",
      "an unlisted profile falls back to the host sprite-kind rule")

local inventory = { 1, 0, 0, 0, 0, 0, 0, 0 }
local ItemCatalog = require("items")
ItemCatalog.by_id.pickup_profile_probe = {
    source_inventory_code = 0xF0,
    pickup_phase = { minimum = 2, maximum = 6 },
}
ItemCatalog.by_id.fixed_phase_probe = { source_inventory_code = 0xF1 }
check(DeathDrops.needs_pickup_phase_roll(
          { kind = "item", item_id = "pickup_profile_probe" }, inventory),
      "an item with a pickup phase profile requests its roll")
check(not DeathDrops.needs_pickup_phase_roll(
          { kind = "item", item_id = "fixed_phase_probe" }, inventory),
      "an item without a pickup phase profile needs no roll")
local probe_inventory = { 1, 0, 0, 0, 0, 0, 0, 0 }
local profiled_pickup = DeathDrops.collect_pickup(
    { kind = "item", item_id = "pickup_profile_probe" },
    { inventory_item_codes = probe_inventory }, 4)
check(profiled_pickup ~= nil and profiled_pickup.phase == 6,
      "the declared pickup profile supplies its exact minimum and maximum")
local item_result = DeathDrops.collect_pickup({ kind = "item", item_id = "frag" },
    { inventory_item_codes = inventory }, 3)
check(item_result ~= nil and item_result.collected and item_result.phase == 5 and
      item_result.inventory_item_codes[1] == 1 and item_result.inventory_item_codes[2] == 13 and
      item_result.inventory_phase_bytes[2] == 5, "inventory model inserts picked item and phase at the first empty slot")
local full = { 1, 1, 1, 1, 1, 1, 1, 1 }
check(not DeathDrops.needs_pickup_phase_roll({ kind = "item", item_id = "frag" }, full),
      "a full inventory does not consume a phase roll")
local retained = DeathDrops.collect_pickup({ kind = "item", item_id = "frag" },
    { inventory_item_codes = full }, nil)
check(retained ~= nil and retained.collected == false,
      "a full inventory refuses the pickup so it can remain in the world")
local clips = DeathDrops.collect_pickup({ kind = "clips", amount = 3 }, { clips = 17 })
check(clips ~= nil and clips.collected and clips.value == 20, "clips reaching twenty are taken")
local overflow = DeathDrops.collect_pickup({ kind = "clips", amount = 3 }, { clips = 19 })
check(overflow ~= nil and overflow.collected == false and overflow.value == 20,
      "0x133CA clamps overflowing clips to twenty and leaves the pickup")
local nuyen_result = DeathDrops.collect_pickup({ kind = "nuyen", amount = 25 }, { nuyen = 100 })
check(nuyen_result ~= nil and nuyen_result.value == 125, "nuyen pickup adds its source amount")

print(string.format("death_drops tests: %d/%d passed", passed, total))
if passed ~= total then os.exit(1) end
