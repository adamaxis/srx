-- ROM-spec unit tests for hired runner companion following, combat, spell AI, swap & enemy aggro.
local ROOT = os.getenv("SHADOWRUN_ROOT") or "."
package.path = ROOT .. "/decompilation/gameplay/scripts/?.lua;" ..
    ROOT .. "/decompilation/gameplay/scripts/?/init.lua;" .. package.path

local C = require("party_companions")
local pass, total = 0, 0
local function check(cond, msg)
    total = total + 1
    if cond then pass = pass + 1 else print("FAIL: " .. msg) end
end
local L0 = { slot = 0, x = 0x1000, y = 0x1000, heading = 0x0000 }

-- ROM 0x15CA4 octagonal distance & 0xB6E4/0xBFE2 catch-up speeds (31/20/15/10/8)
for _, t in ipairs({{0,0,0,0,0}, {0,0,0x100,0,0x100}, {0,0,0x100,0x100,0x180}, {100,100,90,105,13}}) do
    check(C.rom_distance(t[1], t[2], t[3], t[4]) == t[5], "rom_distance")
end
for _, s in ipairs({{0x460,31}, {0x360,20}, {0x200,15}, {0x100,10}, {0x0F0,8}}) do
    check(C.catchup_speed(s[1]) == s[2], "catchup_speed " .. s[1])
end
-- ROM 0x13E58 posture-indexed engagement ranges
for _, r in ipairs({{1,0x640,0x780}, {4,0x460,0x5A0}, {7,0x1E0,0x3C0}}) do
    local mn, mx = C.posture_range(r[1])
    check(mn == r[2] and mx == r[3], "posture_range " .. r[1])
end

-- Direction, horizontal flip, and ROM 0x14508 V-formation flanks
local d0, f0 = C.heading_to_direction(0x0000)
local d6, f6 = C.heading_to_direction(0xC000)
check(d0 == 0 and not f0 and d6 == 6 and f6, "heading_to_direction")
local dx1, dy1 = C.formation_offset(1, 0, 0x0000)
local dx2, dy2 = C.formation_offset(2, 0, 0x0000)
check(dy1 > 0 and dy2 > 0 and dx1 ~= dx2 and dx1 == -dx2, "V-formation flanks")

-- Blocked-tile fallback, arrival < 0x1E0, port anti-stranding teleport >= 0x1400
local fb = C.step({ leader = L0, companions = {
    { slot = 1, active = true, x = 0x1000, y = 0x1500, think_timer = 0, primary_blocked = true, opposite_blocked = false },
    { slot = 2, active = true, x = 0x1000, y = 0x1500, think_timer = 0, primary_blocked = true, opposite_blocked = true },
}}).companions
check(fb[1].target_x == 0x1000 - dx1 and fb[1].target_y == 0x1000 - dy1, "blocked primary -> opposite")
check(fb[2].target_x == 0x1000 and fb[2].target_y == 0x1000, "both blocked -> leader")
check(fb[1].moving and fb[1].anim_id == "walk" and fb[1].think_timer == C.THINK_RELOAD, "walk & think reload 20")

local cl = C.step({ leader = L0, companions = {{ slot = 1, active = true, x = 0x1000 + dx1, y = 0x1000 + dy1, think_timer = 0 }} }).companions
check(not cl[1].moving and cl[1].anim_id == "idle", "inside 0x1E0 idles")
local joined = C.step({ leader = L0, companions = {{
    slot = 1, active = true, x = L0.x - 0x3C, y = L0.y - 0x3C,
    target_x = L0.x - 0x3C, target_y = L0.y - 0x3C, newly_initialized = true,
}} }).companions
check(joined[1].x == 0x1000 + dx1 and joined[1].y == 0x1000 + dy1,
      "runner hired inside a building returns beside the leader")
local tp = C.step({ leader = { slot = 0, x = 0x3000, y = 0x3000, heading = 0 }, companions = {{ slot = 1, active = true, x = 0x1000, y = 0x1000, think_timer = 0 }} }).companions
check(tp[1].x == 0x3000 + dx1 and tp[1].y == 0x3000 + dy1, "port teleport >= 0x1400")

-- Combat targeting, posture gate, reload rule in Lua, melee advance & downed pose
local enemies = {{ id = "far_guard", x = 0x1500, y = 0x1000 }, { id = "near_guard", x = 0x1200, y = 0x1000 }}
local cb = C.step({ leader = L0, enemies = enemies, companions = {
    { slot = 1, active = true, x = 0x1000, y = 0x1000, posture = 1, has_ranged = true, ammo_rounds = 0, ammo_clips = 2, magazine_capacity = 12, action_cooldown = 0, quickness = 4 },
    { slot = 2, active = true, x = 0x1000, y = 0x1000, posture = 0, has_ranged = true, ammo_rounds = 10, action_cooldown = 0, quickness = 4 },
}}).companions
check(cb[1].combat_target_id == "near_guard" and cb[1].attack_requested and cb[1].attack_kind == "ranged", "engages nearest & fires ranged")
check(cb[1].reload_requested and cb[1].new_ammo_rounds == 12 and cb[1].new_ammo_clips == 1, "Lua reload rule reloads empty clip")
check(cb[1].anim_id == "weapon" and cb[1].action_cooldown >= 20, "weapon pose & cooldown")
check(not cb[2].attack_requested and cb[2].combat_target_id == "", "passive posture ignores enemies")

local ml = C.step({ leader = L0, enemies = {{ id = "far_guard", x = 0x1500, y = 0x1000 }}, companions = {
    { slot = 1, active = true, x = 0x1000, y = 0x1000, posture = 1, has_ranged = false, strength = 6, action_cooldown = 0 },
}}).companions
check(ml[1].moving and not ml[1].attack_requested and ml[1].x > 0x1000 and ml[1].melee_damage == 3, "melee advances & Lua damage")

local dn = C.step({ leader = { slot = 0, x = 0x2000, y = 0x2000, heading = 0 }, companions = {
    { slot = 1, active = true, down = true, x = 0x1000, y = 0x1000, heading = 0x8000 },
}}).companions
check(dn[1].anim_id == "down" and dn[1].x == 0x1000 and not dn[1].moving, "downed holds position in down pose")

-- ROM 0x13A92..0x13D0A + 0x10660 follower spellcasting AI (Walking Bear / Freya)
check(C.expected_spell_drain("heal_wounds", 4, 2) == 2 and C.expected_spell_drain("heal_wounds", 4, 4) == 1, "ROM 0x10660 drain calc")
check(not C.can_afford_spell("heal_wounds", 4, 2, 2) and not C.can_afford_spell("mana_zap", 1, 4, 1), "ROM 0x13CDE drain guard")
local freya_spells = {{ id = "mana_blast", force = 3 }, { id = "heal_wounds", force = 4 }}
local sp_heal = C.step({
    leader = L0, enemies = enemies,
    party_meters = {{ slot = 0, active = true, dead = false, physical_meter = 3 }, { slot = 1, active = true, dead = false, physical_meter = 10 }},
    companions = {{ slot = 1, active = true, x = 0x1000, y = 0x1000, posture = 3, archetype_index = 0, willpower = 5, mental_meter = 8, known_spells = freya_spells, action_cooldown = 0 }},
}).companions
check(sp_heal[1].attack_requested and sp_heal[1].attack_kind == "spell" and sp_heal[1].spell_id == "heal_wounds" and sp_heal[1].spell_target_slot == 0, "Freya prioritizes Heal Wounds when party phys < 4")

local sp_off = C.step({
    leader = L0, enemies = {{ id = "near_guard", x = 0x1200, y = 0x1000 }},
    party_meters = {{ slot = 0, active = true, dead = false, physical_meter = 10 }},
    companions = {
        { slot = 1, active = true, x = 0x1000, y = 0x1000, posture = 3, archetype_index = 1, willpower = 5, mental_meter = 8, known_spells = {{ id = "mana_zap", force = 1 }}, action_cooldown = 0 },
        { slot = 2, active = true, x = 0x1000, y = 0x1000, posture = 3, archetype_index = 1, willpower = 5, mental_meter = 4, known_spells = {{ id = "mana_zap", force = 1 }}, has_ranged = true, ammo_rounds = 6, action_cooldown = 0 },
    },
}).companions
check(sp_off[1].attack_kind == "spell" and sp_off[1].spell_id == "mana_zap" and sp_off[1].anim_id == "cast", "Walking Bear casts offensive Mana Zap")
check(sp_off[2].attack_kind == "ranged" and sp_off[2].anim_id == "weapon", "mental < 5 falls back to weapon (ROM 0x13AAC)")

-- Lua swap eligibility & ROM 0x14446..0x144E6 enemy party targeting
local sw1 = C.choose_swap_slot(0, {{ active = true }, { active = true, down = true }, { active = true }}, false)
check(sw1.switched and sw1.next_slot == 2, "swap skips downed slot 1 to slot 2")
local sw2 = C.choose_swap_slot(0, {{ active = true }, { active = true, down = true }, { active = false }}, false)
check(not sw2.switched and sw2.next_slot == 0, "swap refuses when no eligible companion")

local party_t = {{ slot = 0, active = true }, { slot = 1, active = true }, { slot = 2, active = true, down = true }}
check(C.select_enemy_party_target(1, party_t, function() return 0 end) == 1, "enemy aggro sticks to living companion")
check(C.select_enemy_party_target(2, party_t, function() return 1 end) == 1, "enemy retargets when previous target downed")
check(C.select_enemy_party_target(nil, {{ slot = 0, active = true, down = true }}, function() return 0 end) == nil, "no target when party wiped")

print(string.format("party_companions_tests: %d/%d passed", pass, total))
assert(pass == total, "party_companions_tests failed")
