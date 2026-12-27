-- party_companions.lua: ROM-accurate hired runner follower movement, combat & spell AI.
-- ROM citations (behavior spec only):
--   0x138B8..0x13900: think cadence (20 -> 21 frames), posture gate
--   0x13A92..0x13D0A, 0x10660: Mage/Shaman spell AI (Heal Wounds < 4 phys, offensive bolts, drain check)
--   0x13D7A..0x13E7B: posture-indexed ranges (0..2: 0x640..0x780, 3..5: 0x460..0x5A0, 6..8: 0x1E0..0x3C0)
--   0x14446..0x144E6: enemy party target selection (sticky active non-down non-dead visible, else random)
--   0x14508..0x1460C, 0x15CA4: V-formation (0xE0, +-0x6000), fallback, 0x1E0 arrival, octagonal distance
--   0xB6E4..0xB730: catch-up speed tables (0xBFE2=31, 0xBD72..0xBDD2=20/15/10/8)
local M = {
    THINK_RELOAD = 20, FOLLOW_OFFSET_DIST = 0xE0, FORMATION_ANGLE = 0x6000,
    ARRIVAL_THRESHOLD = 0x1E0, TELEPORT_THRESHOLD = 0x1400, -- port anti-stranding safeguard
    MELEE_REACH = 0x0200, ANIM_TICKS_PER_FRAME = 4,
}
local TWO_PI, UNITS_PER_TURN = math.pi * 2.0, 65536.0
local AI_SPELLS = {
    flame_dart = { base_drain = 1, diff_mod = 1, offensive = true },
    flame_bolt = { base_drain = 3, diff_mod = 1, offensive = true },
    mana_zap = { base_drain = 1, diff_mod = 0, offensive = true },
    mana_blast = { base_drain = 3, diff_mod = 0, offensive = true },
    heal_wounds = { base_drain = 3, diff_mod = 0, heal = true },
}
function M.rom_distance(x1, y1, x2, y2)
    local dx, dy = math.abs(x1 - x2), math.abs(y1 - y2)
    if dx < dy then dx, dy = dy, dx end
    return dx + ((dy + 1) // 2)
end
function M.heading_to_direction(heading)
    local dir = (((heading % 65536) + 0x1000) // 0x2000) % 8
    return dir, dir >= 5
end
function M.heading_between(x1, y1, x2, y2)
    local dx, dy = x2 - x1, y2 - y1
    if dx == 0 and dy == 0 then return 0x8000 end
    local rad = math.atan(dx, -dy)
    if rad < 0 then rad = rad + TWO_PI end
    return math.floor(rad * UNITS_PER_TURN / TWO_PI + 0.5) % 65536
end
function M.formation_offset(slot, leader_slot, leader_heading)
    local left = (slot == 0) or (slot == 1 and leader_slot == 0)
    local angle = (leader_heading + (left and -M.FORMATION_ANGLE or M.FORMATION_ANGLE)) % 65536
    local rad = angle * TWO_PI / UNITS_PER_TURN
    return math.floor(math.sin(rad) * M.FOLLOW_OFFSET_DIST + 0.5),
           math.floor(-math.cos(rad) * M.FOLLOW_OFFSET_DIST + 0.5)
end
function M.catchup_speed(dist)
    if dist >= 0x460 then return 31 end
    if dist >= 0x360 then return 20 end
    if dist >= 0x200 then return 15 end
    if dist >= 0x100 then return 10 end
    return 8
end
function M.posture_range(posture)
    local p = posture or 0
    if p >= 6 then return 0x01E0, 0x03C0 end
    if p >= 3 then return 0x0460, 0x05A0 end
    return 0x0640, 0x0780
end
function M.expected_spell_drain(spell_id, force, willpower)
    local def = AI_SPELLS[spell_id]
    if not def then return 99 end
    local diff = math.max(2, ((force + 1) // 2) + def.diff_mod)
    local pct = (7 - diff) > 0 and ((7 - diff) * 20) or 10
    return def.base_drain - ((((willpower or 1) * pct + 50) // 100) // 2)
end
function M.can_afford_spell(spell_id, force, willpower, mental_meter)
    local m = mental_meter or 0
    return m > 1 and M.expected_spell_drain(spell_id, force, willpower) < m
end
function M.choose_spell(c, party_meters, rng)
    if (c.archetype_index or 2) >= 2 then return nil end
    local mental = c.mental_meter or 0
    if (c.active_spell_id or "") == "" and mental < 5 then return nil end
    local heal_entry, offensive = nil, {}
    for _, sp in ipairs(c.known_spells or {}) do
        local def = AI_SPELLS[sp.id]
        if def and def.heal then
            heal_entry = sp
        elseif def and def.offensive and M.can_afford_spell(sp.id, sp.force or 1, c.willpower, mental) then
            offensive[#offensive + 1] = sp
        end
    end
    if heal_entry and M.can_afford_spell("heal_wounds", heal_entry.force or 1, c.willpower, mental) then
        for _, pm in ipairs(party_meters or {}) do
            if pm.active and not pm.dead and (pm.physical_meter or 0) < 4 then
                return { id = "heal_wounds", force = heal_entry.force or 1, heal = true, target_slot = pm.slot }
            end
        end
    end
    if #offensive == 0 then return nil end
    local pick = offensive[(type(rng) == "function" and (rng(#offensive) % #offensive) or 0) + 1]
    return { id = pick.id, force = pick.force or 1, heal = false }
end
function M.choose_swap_slot(active_slot, slots, suppression_override)
    local n = #(slots or {})
    if n == 0 or active_slot < 0 or active_slot >= n then
        return { switched = false, next_slot = active_slot }
    end
    for step = 1, n - 1 do
        local cand = (active_slot + step) % n
        local s = slots[cand + 1]
        if s and s.active and (suppression_override or (not s.down and not s.dead)) then
            return { switched = true, next_slot = cand }
        end
    end
    return { switched = false, next_slot = active_slot }
end
function M.select_enemy_party_target(current_slot, party_slots, rng)
    local valid = {}
    for _, p in ipairs(party_slots or {}) do
        if p.active and not p.dead and not p.down and p.visible ~= false then
            if p.slot == current_slot then return current_slot end
            valid[#valid + 1] = p.slot
        end
    end
    if #valid == 0 then return nil end
    return valid[(type(rng) == "function" and (rng(#valid) % #valid) or 0) + 1]
end
local function clamp_u16(v) return math.max(0, math.min(65535, v)) end
local function step_toward(x, y, tx, ty, speed)
    local dx, dy = tx - x, ty - y
    local dist = math.sqrt(dx * dx + dy * dy)
    if dist <= speed or dist < 1.0 then return tx, ty end
    return clamp_u16(x + math.floor(dx * speed / dist + (dx >= 0 and 0.5 or -0.5))),
           clamp_u16(y + math.floor(dy * speed / dist + (dy >= 0 and 0.5 or -0.5)))
end
local function advance_walk(c)
    local tick = ((c.anim_tick or 0) + 1) % M.ANIM_TICKS_PER_FRAME
    return "walk", tick == 0 and (((c.anim_frame or 0) + 1) % 4) or (c.anim_frame or 0), tick
end
local function pick_enemy(c, enemies)
    local best, best_d = nil, nil
    for _, e in ipairs(enemies) do
        if e.id == c.combat_target_id then return e end
        local d = M.rom_distance(c.x, c.y, e.x, e.y)
        if best == nil or d < best_d then best, best_d = e, d end
    end
    return best
end
function M.step(ctx)
    local leader, enemies, party_meters, results = ctx.leader, ctx.enemies or {}, ctx.party_meters or {}, {}
    for i, c in ipairs(ctx.companions or {}) do
        if not c.active then
            results[i] = { active = false }
        elseif c.dead or c.down then
            local dir, flip = M.heading_to_direction(c.heading or 0x8000)
            results[i] = {
                active = true, x = c.x, y = c.y, heading = c.heading or 0x8000, direction = dir, flip_x = flip,
                think_timer = 0, target_x = c.x, target_y = c.y, anim_id = "down", anim_frame = 0, anim_tick = 0,
                moving = false, action_cooldown = 0, combat_target_id = "", attack_requested = false,
                attack_kind = "none", reload_requested = false,
            }
        else
            local timer, cooldown = (c.think_timer or 0) - 1, math.max(0, (c.action_cooldown or 0) - 1)
            local tx, ty, nx, ny = c.target_x or 0, c.target_y or 0, c.x, c.y
            local heading, anim_id, anim_frame, anim_tick = c.heading or leader.heading, "idle", 0, 0
            local moving, target_id, attack_requested, attack_kind = false, "", false, "none"
            local attack_x, attack_y, reload_requested = 0, 0, false
            local new_rounds, new_clips = c.ammo_rounds or 0, c.ammo_clips or 0
            local spell_id, spell_force, spell_target_slot, spell_drain = "", 0, -1, 0
            local melee_damage = math.max(1, (c.strength or 2) // 2)
            local enemy = (#enemies > 0 and (c.posture or 0) > 0) and pick_enemy(c, enemies) or nil
            if enemy ~= nil then
                target_id, tx, ty = enemy.id, enemy.x, enemy.y
                local edist = M.rom_distance(c.x, c.y, enemy.x, enemy.y)
                local _, posture_max = M.posture_range(c.posture)
                local spell = M.choose_spell(c, party_meters, ctx.rng)
                local can_shoot = c.has_ranged and (new_rounds > 0 or new_clips > 0)
                local max_range = (spell or can_shoot) and posture_max or M.MELEE_REACH
                heading = M.heading_between(c.x, c.y, enemy.x, enemy.y)
                if spell and spell.heal and cooldown <= 0 then
                    attack_requested, attack_kind, anim_id = true, "spell", "cast"
                    spell_id, spell_force, spell_target_slot = spell.id, spell.force, spell.target_slot
                    spell_drain = math.max(0, M.expected_spell_drain(spell.id, spell.force, c.willpower))
                    cooldown = math.max(20, 50 - (c.quickness or 2) * 3)
                elseif edist > max_range then
                    nx, ny = step_toward(c.x, c.y, enemy.x, enemy.y, M.catchup_speed(edist))
                    moving = (nx ~= c.x or ny ~= c.y)
                    if moving then anim_id, anim_frame, anim_tick = advance_walk(c) end
                elseif cooldown <= 0 then
                    attack_requested, attack_x, attack_y = true, enemy.x, enemy.y
                    cooldown = math.max(20, 50 - (c.quickness or 2) * 3)
                    if spell then
                        attack_kind, spell_id, spell_force, anim_id = "spell", spell.id, spell.force, "cast"
                        spell_drain = math.max(0, M.expected_spell_drain(spell.id, spell.force, c.willpower))
                    elseif can_shoot then
                        attack_kind, anim_id = "ranged", "weapon"
                        if new_rounds == 0 and new_clips > 0 then
                            reload_requested, new_clips, new_rounds = true, new_clips - 1, c.magazine_capacity or 10
                        end
                    else
                        attack_kind, anim_id = "melee", "strike"
                    end
                end
            else
                if c.newly_initialized == true or timer < 0 or (tx == 0 and ty == 0) or M.rom_distance(c.x, c.y, leader.x, leader.y) >= M.ARRIVAL_THRESHOLD then
                    if timer < 0 or (tx == 0 and ty == 0) then timer = M.THINK_RELOAD end
                    local dx, dy = M.formation_offset(c.slot, leader.slot, leader.heading)
                    if not c.primary_blocked then tx, ty = clamp_u16(leader.x + dx), clamp_u16(leader.y + dy)
                    elseif not c.opposite_blocked then tx, ty = clamp_u16(leader.x - dx), clamp_u16(leader.y - dy)
                    else tx, ty = leader.x, leader.y end
                end
                local dist = M.rom_distance(c.x, c.y, tx, ty)
                if c.newly_initialized == true or dist >= M.TELEPORT_THRESHOLD then
                    nx, ny, heading = tx, ty, c.newly_initialized == true and heading or leader.heading
                elseif dist >= M.ARRIVAL_THRESHOLD then
                    heading = M.heading_between(c.x, c.y, tx, ty)
                    nx, ny = step_toward(c.x, c.y, tx, ty, M.catchup_speed(dist))
                    moving = (nx ~= c.x or ny ~= c.y)
                    if moving then anim_id, anim_frame, anim_tick = advance_walk(c) end
                end
            end
            local dir, flip = M.heading_to_direction(heading)
            results[i] = {
                active = true, x = nx, y = ny, heading = heading, direction = dir, flip_x = flip,
                think_timer = timer, target_x = tx, target_y = ty, anim_id = anim_id, anim_frame = anim_frame,
                anim_tick = anim_tick, moving = moving, action_cooldown = cooldown, combat_target_id = target_id,
                attack_requested = attack_requested, attack_kind = attack_kind, attack_target_x = attack_x,
                attack_target_y = attack_y, reload_requested = reload_requested, new_ammo_rounds = new_rounds,
                new_ammo_clips = new_clips, melee_damage = melee_damage, spell_id = spell_id,
                spell_force = spell_force, spell_target_slot = spell_target_slot, spell_drain = spell_drain,
            }
        end
    end
    return { companions = results }
end
return M
