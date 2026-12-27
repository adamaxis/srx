-- Reusable ~ console commands for story tests. These change only the runner's
-- combat setup; quest flags and key items remain the story's responsibility.
local E = require("enums")
local Weapons = require("data.weapons")
local Items = require("data.items")
local Inv = require("menu.rules.inventory")
local Karma = require("karma")

local Debug = {}
local invulnerable = false

local function best_equipment()
    -- ROM item table 0xD4540: strongest firearm by damage, then power.
    local gun, armor
    for _, id in ipairs(Items.catalog_order) do
        local item = Items.by_id[id]
        local w = Weapons.by_id[id]
        if item.kind == E.ItemKind.FIREARM and
           (gun == nil or w.damage_effect > gun.damage_effect or
            (w.damage_effect == gun.damage_effect and
             w.power_rating > gun.power_rating)) then
            gun = w
        end
        if item.armor and
           (armor == nil or
            (item.armor.primary_modifier > armor.armor.primary_modifier and
             item.armor.secondary_modifier >= armor.armor.secondary_modifier)) then
            armor = item
        end
    end
    return gun, armor
end

-- Debug.max_runner{ weapon = "predator", armor = "light_combat_armor",
--                   attributes = { body = 5 }, skills = { firearms = 6 },
--                   karma = 0, clips = 10 }
function Debug.max_runner(overrides)
    overrides = overrides or {}
    for key in pairs(overrides) do
        assert(key == "weapon" or key == "armor" or key == "attributes" or
               key == "skills" or key == "karma" or key == "clips" or
               key == "magic", "unknown max_runner override: " .. tostring(key))
    end
    local gun, armor = best_equipment()
    if overrides.weapon ~= nil then
        local item = Items.by_id[overrides.weapon]
        assert(item and item.kind == E.ItemKind.FIREARM,
               "unknown firearm: " .. tostring(overrides.weapon))
        gun = Weapons.by_id[overrides.weapon]
    end
    if overrides.armor ~= nil then
        armor = Items.by_id[overrides.armor]
        assert(armor and armor.armor,
               "unknown armor: " .. tostring(overrides.armor))
    end

    local party = game.party()
    local r = party[game.active_slot()]
    -- Replace the current weapon and armor, keeping every other carried item.
    local weapon = { id = gun.id }
    local coat = { id = armor.id, armor_marker_id = armor.id }
    local kept = {}
    for _, item in ipairs(r.equipment or {}) do
        if Inv.same_cell(r.equipped_weapon_cell, item.cell) and weapon.cell == nil then
            weapon.cell = item.cell
        elseif Items.by_id[item.id].kind == E.ItemKind.ARMOR and coat.cell == nil then
            coat.cell = item.cell
        else
            kept[#kept + 1] = item
        end
    end
    r.equipment = kept
    for _, item in ipairs({ weapon, coat }) do
        local cell = item.cell or assert(Inv.free_cell(r),
            "no inventory cell for debug loadout")
        Inv.set_cell(r, cell, item)
    end
    r.equipped_weapon_id = gun.id
    r.equipped_weapon_cell = { column = weapon.cell.column, row = weapon.cell.row }
    r.equipped_weapon_state = nil
    r.selected_spell_id = nil
    r.equipped_armor_id = armor.id

    -- Highest upgrade ceiling for each attribute across races (ROM 0xC22A6).
    for _, maxima in pairs(Karma.ATTRIBUTE_MAXIMA) do
        for name, maximum in pairs(maxima) do
            r.attributes[name] = math.max(r.attributes[name], maximum)
        end
    end
    for _, skill in pairs(E.RunnerSkill) do
        r.skills[skill] = Karma.SKILL_LIMIT - 1
    end
    for _, group in ipairs({ "attributes", "skills" }) do
        for name, value in pairs(overrides[group] or {}) do
            assert(r[group][name] ~= nil, "unknown " .. group .. " field: " .. tostring(name))
            r[group][name] = value
        end
    end

    r.physical = 10
    r.stun = 10
    r.runner_facts.lifecycle.dead = false
    r.runner_facts.lifecycle.downed = false
    r.magic = overrides.magic or 6 -- ROM +0x7F magic progression ceiling.
    r.karma = overrides.karma or 255
    r.rounds = gun.magazine_capacity
    r.clips = overrides.clips or 20
    game.commit_party(party)

    if E.RunnerClass.CASTERS[r.character_class] then
        local spells = {}
        local order = require("data.spells").catalog_order
        for index = #order, 1, -1 do
            spells[#spells + 1] = { id = order[index], force_limit = 4 }
        end
        game.set_spell_table(spells)
    end

    local actual = game.party()[game.active_slot()]
    assert(actual.equipped_weapon_id == gun.id, "debug weapon was not equipped")
    assert(actual.equipped_armor_id == armor.id, "debug armor was not equipped")
    return "ok"
end

function Debug.invincible(enabled)
    invulnerable = enabled ~= false
    return "ok"
end

function Debug.is_invincible()
    return invulnerable
end

_G.Debug = Debug
return Debug
