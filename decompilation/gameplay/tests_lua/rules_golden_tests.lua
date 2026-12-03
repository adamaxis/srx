local Combat = require("combat")
local E = require("enums")
local Items = require("items")
local Magic = require("magic")
local Delay = require("actor.delay")
local Weapons = require("data.weapons")
local MatrixCombat = require("menu.rules.matrix_combat")
local Programs = require("menu.rules.matrix_programs")
local FirstAid = require("menu.rules.first_aid")

game = { actors = {}, modules = { combat = Combat, items = Items, magic = Magic } }

local function dice(faces)
    local i = 0
    return function()
        i = i + 1
        return (faces[i] or 1) - 1
    end
end

local function combatant(o)
    return {
        is_party_member = o.party == true,
        physical_meter = o.phys or 10, mental_meter = o.ment or 10,
        posture_reduction_percent = o.posture or 0,
        equipped_action_id = o.action, equipped_armor_id = o.armor,
        force = o.force or 0, spell_trial_cap = o.cap or 0,
        attributes = { body = o.body or 1, quickness = o.q or 1,
            strength = o.str or 1, intelligence = o.i or 1, willpower = o.w or 1 },
        skills = { firearms = o.fa or 0, pistols = o.pi or 0, smgs = 0,
            shotguns = 0, melee_combat = o.melee or 0, sorcery = o.sorc or 0 },
        cyberware = { cybereyes = o.eyes == true, hand_razors = o.razors == true,
            spurs = o.spurs == true, smartlink = false,
            melee_strength_bonus = 0, melee_defense_bonus = 0 },
        combat_traits = { ignores_cover_condition_penalty = false,
            adds_two_condition_difficulty = false, is_special_spell_target = false,
            takes_fixed_meter_damage = o.fixed == true,
            qualifies_for_party_support_bonus = false, is_ghoul_bounty_target = false },
        actor_facts = { lifecycle = { active = true, thinking_enabled = true,
            ai_runner = false, downed = false, group_leader = false, dead = false },
            interaction = { no_coverage_difficulty_bonus = false, unseen = false,
                defense_difficulty_reduction = false } },
        action_profile_options = { primary = false, secondary = false },
        inventory = o.inv or {},
        weapon_action_policies = o.action and {
            [o.action] = { skill_group = o.group or "pistols",
                difficulty_adjustment = 0, benefits_from_targeting_assist = false },
        } or {},
    }
end

local function gun_seed()
    local a = combatant { party = true, action = "warhawk", fa = 3, pi = 4, q = 4, i = 4, w = 4 }
    return Combat.resolve_weapon_attack_seed({ combatant = a, projectile_action_id = "warhawk",
        ai_random_bound = dice({ 4, 4, 4, 4 }), ai_target_candidates = {} })
end

local function gun_hit()
    local a = combatant { party = true, action = "warhawk", fa = 3, pi = 4, q = 4, i = 4, w = 4 }
    local d = combatant { body = 3, q = 3, i = 3, w = 3, armor = "armor_jacket" }
    local r = Combat.resolve_weapon_hit({ combatant = a, projectile_action_id = "warhawk",
        ai_random_bound = dice({ 6, 4, 1, 1, 1, 1, 1, 1, 1 }), ai_target_candidates = {} },
        { attack_successes = 4 }, { id = "t", combatant = d })
    return r.physical_meter
end

local function spell_impact()
    local a = combatant { party = true, force = 5, cap = 8, sorc = 8 }
    local d = combatant { body = 4, q = 4, i = 4, w = 4 }
    local r = Combat.resolve_spell_impact({ combatant = a, ai_random_bound = dice({ 6, 3, 2, 2, 2, 2 }) },
        { spell_id = "flame_bolt", successes = 3, target_id = "t" }, { id = "t", combatant = d })
    return r.effect_value, r.outcome, r.physical_meter
end

local function melee()
    local a = combatant { party = true, melee = 4, str = 5, q = 4, i = 4, w = 4 }
    local d = combatant { body = 1, q = 3, i = 3, w = 3, melee = 0 }
    local r = Combat.resolve_reaction({ combatant = a, ai_random_bound = dice({
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5 }) },
        { id = "t", combatant = d })
    return r.mental_meter, r.physical_meter, r.physical
end

local function grenade()
    local d = combatant { body = 4, q = 4, i = 4, w = 4, armor = "armor_vest" }
    local r = Combat.resolve_throwable_hit({ ai_random_bound = dice({
        3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3 }) },
        { item_id = "frag", throwing_modifier = 4 }, { id = "t", combatant = d })
    return r.physical_meter
end

local function creature_bite()
    local a, d = combatant { body = 3, q = 3, i = 3, w = 3 }, combatant { body = 3 }
    local r = Combat.resolve_default_bonus_action({ combatant = a, ai_random_bound = dice({
        4, 4, 4, 4, 4, 4, 6, 1, 6, 1, 6, 1 }) }, { id = "t", combatant = d })
    return r.initial_successes, r.continuation_successes, r.outcome, r.physical_meter
end

local function delay(q, i, mod, mode)
    return Delay.calculate(q, i, mod, mode)
end

local function weapon_tn(id, bits, smartlink, goggles)
    return Weapons.get(id):tn_modifier(bits, smartlink, goggles)
end

local function deck()
    return { mpcp = 6, hardening = 2, response = 3, bod = 4, evasion = 4,
        masking = 3, sensor = 3, persona = 8,
        ratings = { [0] = 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4 } }
end
local function decker() return { d81c = 3, computer = 5, physical = 10 } end
local function matrix_pool(mode)
    local d = deck(); local c = decker()
    return MatrixCombat.pool(d, c, mode, false), MatrixCombat.pool(d, c, mode, true)
end
local function matrix_attack()
    local d, c = deck(), decker()
    local n = { ic_code = 2, ic_rating = 4, ic_rating2 = 4, ic_condition = 6,
        ic_reaction = 3, security = 5, colour = 1 }
    local state, calls, seq = { alert = 0, mirrors = 0, smoke = 0, shield = 0,
        mode = 0, passive = 0 }, {}, { 5, 1 }
    local result = MatrixCombat.ic_attack(d, c, n, state, function(pool, tn)
        calls[#calls + 1] = pool .. "@" .. tn; return table.remove(seq, 1) or 0
    end)
    return table.concat(calls, ","), d.persona, result.persona
end
local function matrix_intervals()
    local n = { ic_condition = 6, ic_reaction = 3, security = 5 }
    return MatrixCombat.ic_interval(n, 0), MatrixCombat.ic_interval(n, -1),
        MatrixCombat.ic_interval(n, 1)
end
local function matrix_degrade()
    local n = { ic_condition = 6, ic_reaction = 3, security = 5 }
    MatrixCombat.degrade(n, 5); return n.security
end
local function medic()
    local d = { persona = 6, ratings = { [4] = 3 } }
    local result = Programs.medic(d, function(_, tn) return tn == 5 and 2 or 0 end)
    return result.healed, d.persona
end
local function first_aid(physical, body)
    return FirstAid.difficulty({ physical = physical, attributes = { body = body } })
end

local A = E.Accessory
local cases = {
    { "gun_seed", gun_seed, { 4 } },
    { "gun_hit", gun_hit, { 9 } },
    { "spell_impact", spell_impact, { 8, "effect_applied", 2 } },
    { "melee", melee, { 5, 10, false } },
    { "grenade", grenade, { 1 } },
    { "creature_bite", creature_bite, { 6, 3, "effect_applied", 5 } },
    { "delay_q6_i6_mode0", function() return delay(6, 6, 0, 0) end, { 86 } },
    { "delay_q6_i6_mode1", function() return delay(6, 6, 0, 1) end, { 43 } },
    { "delay_q3_i3_mode2", function() return delay(3, 3, 0, 2) end, { 196 } },
    { "delay_q7_i6_mod12", function() return delay(7, 6, 12, 0) end, { 38 } },
    { "delay_q0_i0", function() return delay(0, 0, 0, 0) end, { 106 } },
    { "tn_ak97_auto", function() return weapon_tn("ak_97", 0, false, false) end, { 3 } },
    { "tn_ak97_accessories", function() return weapon_tn("ak_97",
        (1 << A.GAS_VENT_3) | (1 << A.LASER_SIGHT), false, false) end, { -1 } },
    { "tn_streetline_smartlink", function() return weapon_tn("streetline",
        1 << A.SMARTGUN, true, false) end, { -2 } },
    { "matrix_pool_balanced", function() return matrix_pool(0) end, { 7, 6 } },
    { "matrix_pool_defend", function() return matrix_pool(1) end, { 4, 6 } },
    { "matrix_ic_attack", matrix_attack, { "5@4,12@5", 6, -2 } },
    { "matrix_intervals", matrix_intervals, { 460, 480, 440 } },
    { "matrix_degrade", matrix_degrade, { 3 } },
    { "matrix_medic", medic, { 2, 8 } },
    { "first_aid_phys10_body3", function() return first_aid(10, 3) end, { 3 } },
    { "first_aid_phys6_body6", function() return first_aid(6, 6) end, { 4 } },
    { "first_aid_phys2_body9", function() return first_aid(2, 9) end, { 5 } },
    { "first_aid_phys2_body2", function() return first_aid(2, 2) end, { 8 } },
}

for _, case in ipairs(cases) do
    local actual = { case[2]() }
    assert(#actual == #case[3], case[1] .. ": result count differs")
    for i, expected in ipairs(case[3]) do
        assert(actual[i] == expected, case[1] .. ": expected " .. tostring(expected) ..
            ", got " .. tostring(actual[i]))
    end
end
print("rules golden pins passed: " .. #cases .. " cases")
