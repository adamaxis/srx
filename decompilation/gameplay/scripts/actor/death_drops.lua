-- ROM 0x16B98 selects one world pickup after an ordinary actor's down list.
-- The host supplies named facts and the source RNG; this module owns the
-- creature rules, gates, tables and weighted result; 0x133A6 collects.
local DeathDrops = {}
local Inventory = require("menu.rules.inventory")
local PlayerLayout = require("data.inventory").layouts.player

local MODE_RESOURCE_SCENE = "resource_scene"
local MODE_ORDINARY = "ordinary"
local RANDOM_BOUND = 100
local POSITION_TILE_OFFSET = 128
local POSITION_WORD_MODULUS = 65536
local Items = require("items")

local function source_code(item_id)
    return Items.by_id[item_id] and Items.by_id[item_id].source_inventory_code
end

local CLIP_COUNT_LIMIT = 20
local NUYEN_WORD_MODULUS = 4294967296

local function result(kind, weight, value)
    return { kind = kind, weight = weight, value = value }
end

local EQUIPPED = "equipped_item"
local NONE = "none"

-- ROM 0x16CF0: building table, used in world mode 2 by every rolling actor.
local BUILDING_TABLE = {
    result(EQUIPPED, 15), result("clips", 10, 3), result("item", 10, "medkit"),
    result("item", 10, "frag"), result(NONE, 55),
}
-- ROM 0x16D50: kind 7 with template word +0x2C == 0 (only Ghoul 1).
local GHOUL_TABLE = {
    result("nuyen", 20, 10), result("nuyen", 15, 15), result("nuyen", 10, 25),
    result(NONE, 55),
}
-- ROM 0x16CC8: ten scene pointers (scenes 0-9) into four shared street tables.
local SCENE_0 = {
    result(EQUIPPED, 15), result("clips", 10, 2), result("item", 10, "medkit"),
    result("nuyen", 10, 20), result(NONE, 55),
}
local SCENES_1_2 = {
    result("nuyen", 15, 25), result("item", 10, "medkit"),
    result("nuyen", 15, 10), result(NONE, 60),
}
local SCENES_3_5 = {
    result(EQUIPPED, 15), result("clips", 10, 2), result("nuyen", 10, 25),
    result("nuyen", 15, 50), result(NONE, 50),
}
local SCENES_4_9 = {
    result(EQUIPPED, 15), result("item", 10, "medkit"), result("nuyen", 10, 5),
    result("item", 15, "fetish"), result(NONE, 50),
}
local SCENE_TABLES = {
    [0] = SCENE_0, SCENES_1_2, SCENES_1_2, SCENES_3_5, SCENES_4_9, SCENES_3_5,
    SCENES_4_9, SCENES_4_9, SCENES_4_9, SCENES_4_9,
}

-- 0x16B98 branch reached by each ROM actor template (0x44BC copies the
-- sprite kind +0x0E and the +0x2C word that choose it).
local Rule = {
    LOCATION_TABLE = "location_table", -- scene or building table
    GHOUL_TABLE = "ghoul_table",       -- 0x16BA8: skips mode/FFFC0E gates
    GARGOYLE_HORN = "gargoyle_horn",   -- 0x16BAC: FFFC40 bit 0, no roll
    HELL_HOUND_PELT = "hell_hound_pelt", -- 0x16BC6: FFFC40 bit 1, no roll
    NEVER = "never",                   -- 0x16BF6: kind 14 Wendigo
}
DeathDrops.Rule = Rule

-- One drop record per named creature, keyed by the ROM template name that
-- prefixes its profile id (template +0x0A). The 0x5A row drops the live
-- item action (+0x56 >= 0, +0x57 in 1..14); casters and unarmed get none.
local Creature = {}
DeathDrops.Creature = Creature
local CREATURES = {}
DeathDrops.creatures = CREATURES
for name, template in pairs({
    PEDESTRIAN = "pedestrian", CORP_GUARD = "corp_guard", GUARD_1 = "guard1",
    BODYGUARD = "bodyguard", LONE_STAR_11 = "lone11", LONE_STAR_12 = "lone12",
    LONE_STAR_13 = "lone13", LONE_STAR_DETECTIVE = "lone_detectiv",
    LONE_STAR_MAGE = "lonemage", EYE_FIVER_1 = "eye5r_1",
    EYE_FIVER_2 = "eye5r_2", MAFIA_EYE_FIVER = "mafia_eye5r",
    STRIKE_TEAM = "strike_team", WEENR_1 = "weenr1", WEENR_2 = "weenr2",
    YAKUZA_WEENR = "yakuza_weenr", ORK_GANGER = "ork_ganger",
    BANDERSNATCH = "bandersnatch", VAMPIRE = "vampire",
    GATOR_SHAMAN = "gator_shaman", RAT_SHAMAN = "rat_shaman",
    INDIAN_WARRIOR = "indian_warior", ELVEN_MAGE = "elven_mage",
    THON = "thon", GHOUL_1 = "ghoul1", HELL_HOUND = "hell_hound",
    GARGOYLE = "gargoyle", WENDIGO = "wendigo",
}) do
    Creature[name] = template
    CREATURES[template] = { rule = Rule.LOCATION_TABLE }
end
CREATURES[Creature.GHOUL_1].rule = Rule.GHOUL_TABLE
CREATURES[Creature.GARGOYLE].rule = Rule.GARGOYLE_HORN
CREATURES[Creature.HELL_HOUND].rule = Rule.HELL_HOUND_PELT
CREATURES[Creature.WENDIGO].rule = Rule.NEVER
local FALLBACK_RULES = { gargoyle = Rule.GARGOYLE_HORN,
    hell_hound = Rule.HELL_HOUND_PELT, wendigo = Rule.NEVER }
function DeathDrops.creature_for_profile(profile_id)
    if type(profile_id) ~= "string" then return nil end
    return profile_id:match("^(.-)_k%x%x_%l+%x%x$")
end

local function rule_for(context, facts)
    local record = CREATURES[DeathDrops.creature_for_profile(context.profile_id)]
    if record ~= nil then return record.rule end
    return FALLBACK_RULES[facts.actor_kind] or Rule.LOCATION_TABLE
end

-- 0x16C84: +0x57 is a 1-based inventory code, stored as the 0-based pickup
-- code that 0x1343C increments again, so the ROM drops the next item.
local function own_weapon_drop(context)
    if context.action_kind ~= "item" then return nil end
    local item = Items.by_id[context.action_item_id]
    return item and item.own_weapon_drop and
        item.own_weapon_drop.item_id or nil
end

local function weighted_entry(entries, roll)
    if type(roll) ~= "number" or roll < 0 or roll >= 100 then return nil end
    local remaining = roll
    for _, entry in ipairs(entries) do
        if remaining < entry.weight then return entry end
        remaining = remaining - entry.weight
    end
    return nil
end

local function add_scene_tile(position)
    if type(position) ~= "number" then return nil end
    return (position + POSITION_TILE_OFFSET) % POSITION_WORD_MODULUS
end

function DeathDrops.resolve(context)
    if type(context) ~= "table" or type(context.death_drop) ~= "table" or
       context.death_drop.pickup_slot_available ~= true then
        return nil
    end
    local facts = context.death_drop
    local position = context.world_position
    if type(position) ~= "table" or add_scene_tile(position.x) == nil or
       add_scene_tile(position.y) == nil then
        return nil
    end

    local reward
    local rule = rule_for(context, facts)
    local flags = facts.special_drop_flags or {}
    if rule == Rule.GARGOYLE_HORN or rule == Rule.HELL_HOUND_PELT then
        if flags[rule] ~= true then return nil end
        reward = result(rule, 100)
    elseif rule == Rule.NEVER then
        return nil
    else
        if rule == Rule.LOCATION_TABLE and (facts.pending_scene_record == true or
           (facts.field_mode ~= MODE_ORDINARY and
            facts.field_mode ~= MODE_RESOURCE_SCENE)) then
            return nil
        end
        local entries = SCENE_TABLES[facts.region_index]
        if facts.field_mode == MODE_RESOURCE_SCENE then
            entries = BUILDING_TABLE
        elseif rule == Rule.GHOUL_TABLE then
            entries = GHOUL_TABLE
        end
        if entries == nil or type(context.ai_random_bound) ~= "function" then
            return nil
        end
        local roll = context.ai_random_bound(RANDOM_BOUND)
        reward = weighted_entry(entries, roll)
    end

    if reward == nil or reward.kind == NONE then return nil end
    if reward.kind == EQUIPPED then
        local item_id = own_weapon_drop(context)
        if item_id == nil then return nil end
        reward = result("item", 100, item_id)
    end

    local request = {
        kind = reward.kind,
        world_x = add_scene_tile(position.x),
        world_y = add_scene_tile(position.y),
    }
    if reward.kind == "item" then
        if source_code(reward.value) == nil then return nil end
        request.item_id = reward.value
    elseif reward.kind == "clips" or reward.kind == "nuyen" then
        request.amount = reward.value
    elseif reward.kind == "hell_hound_pelt" then
        request.linked_actor_id = context.actor_id
    end
    return request
end

function DeathDrops.needs_pickup_phase_roll(pickup, inventory_item_codes)
    if type(pickup) ~= "table" or pickup.kind ~= "item" or
       type(pickup.item_id) ~= "string" then return false end
    local definition = Items.by_id[pickup.item_id]
    return definition ~= nil and definition.pickup_phase ~= nil and
           Inventory.add_source_item(inventory_item_codes, nil, nil, nil,
                                     PlayerLayout)
end

function DeathDrops.collect_pickup(pickup, runner, phase_roll)
    if type(pickup) ~= "table" or type(runner) ~= "table" then
        return nil
    end
    if pickup.kind == "item" then
        local phase_bytes = runner.inventory_phase_bytes or
            { 0, 0, 0, 0, 0, 0, 0, 0 }
        local definition = Items.by_id[pickup.item_id]
        local item_code = source_code(pickup.item_id)
        if item_code == nil or definition == nil then return nil end
        if not Inventory.add_source_item(runner.inventory_item_codes,
            nil, nil, nil, PlayerLayout) then
            return { collected = false, kind = "item" }
        end
        local phase = 0
        if definition.pickup_phase ~= nil then
            local profile = definition.pickup_phase
            local range = profile.maximum - profile.minimum + 1
            if type(phase_roll) ~= "number" or phase_roll < 0 or
               phase_roll >= range then
                return nil
            end
            phase = phase_roll + profile.minimum
        end
        if not Inventory.add_source_item(runner.inventory_item_codes,
            phase_bytes, item_code, phase, PlayerLayout) then
            return { collected = false, kind = "item" }
        end
        return { collected = true, kind = "item",
                 item_id = pickup.item_id, phase = phase,
                 inventory_item_codes = runner.inventory_item_codes,
                 inventory_phase_bytes = phase_bytes }
    elseif pickup.kind == "clips" then
        local current = runner.clips
        local amount = pickup.amount
        if type(current) ~= "number" or type(amount) ~= "number" or
           current < 0 or current > 255 or amount < 0 or amount > 255 then
            return nil
        end
        local updated = (current + amount) % 256
        local compared_value = updated >= 128 and updated - 256 or updated
        -- 0x133CA: an overflowing pickup sets 20 clips but stays on the ground.
        return { collected = compared_value <= CLIP_COUNT_LIMIT, kind = "clips",
                 value = compared_value <= CLIP_COUNT_LIMIT and updated or
                     CLIP_COUNT_LIMIT }
    elseif pickup.kind == "nuyen" then
        local current = runner.nuyen
        local amount = pickup.amount
        if type(current) ~= "number" or type(amount) ~= "number" or
           current < 0 or current >= NUYEN_WORD_MODULUS or
           amount < 0 or amount > 4095 then
            return nil
        end
        return { collected = true, kind = "nuyen",
                 value = (current + amount) % NUYEN_WORD_MODULUS }
    elseif pickup.kind == "gargoyle_horn" or
           pickup.kind == "hell_hound_pelt" then
        return { collected = true, kind = pickup.kind,
                 linked_actor_id = pickup.linked_actor_id }
    end
    return nil
end

return DeathDrops
