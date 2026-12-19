-- party_companions.lua: ROM-accurate hired runner follower movement & combat AI.
-- ROM citations (behavior spec only):
--   0x138B8..0x13900: party companion AI think cadence (20 -> 21 frames), posture gate
--   0x13D0C / 0x13E58: combat engagement range bands (ranged 0x780, melee 0x3C0)
--   0x14508..0x1460C: V-formation behind leader (dist 0xE0, +-0x6000) & walkability fallback
--   0x1460E / 0x15CA4: arrival threshold 0x1E0 using octagonal distance
--   0xB6E4..0xB730: distance-tiered catch-up speed tables ($bd72..$bdd2)
local M = {}

M.THINK_RELOAD = 20
M.FOLLOW_OFFSET_DIST = 0xE0
M.FORMATION_ANGLE = 0x6000
M.ARRIVAL_THRESHOLD = 0x1E0
M.TELEPORT_THRESHOLD = 0x1400
M.RANGED_MAX_DIST = 0x0780
M.MELEE_MAX_DIST = 0x03C0
M.ANIM_TICKS_PER_FRAME = 4

local TWO_PI = math.pi * 2.0
local UNITS_PER_TURN = 65536.0

function M.rom_distance(x1, y1, x2, y2)
    local dx = math.abs(x1 - x2)
    local dy = math.abs(y1 - y2)
    if dx < dy then
        dx, dy = dy, dx
    end
    return dx + ((dy + 1) // 2)
end

function M.heading_to_direction(heading)
    local h = heading % 65536
    local dir = ((h + 0x1000) // 0x2000) % 8
    return dir, dir >= 5
end

function M.heading_between(x1, y1, x2, y2)
    local dx = x2 - x1
    local dy = y2 - y1
    if dx == 0 and dy == 0 then
        return 0x8000
    end
    local rad = math.atan(dx, -dy)
    if rad < 0 then
        rad = rad + TWO_PI
    end
    return math.floor(rad * UNITS_PER_TURN / TWO_PI + 0.5) % 65536
end

function M.formation_offset(slot, leader_slot, leader_heading)
    local left = (slot == 0) or (slot == 1 and leader_slot == 0)
    local angle = (leader_heading + (left and -M.FORMATION_ANGLE or M.FORMATION_ANGLE)) % 65536
    local rad = angle * TWO_PI / UNITS_PER_TURN
    local dx = math.floor(math.sin(rad) * M.FOLLOW_OFFSET_DIST + 0.5)
    local dy = math.floor(-math.cos(rad) * M.FOLLOW_OFFSET_DIST + 0.5)
    return dx, dy
end

function M.catchup_speed(dist)
    if dist >= 0x460 then
        return 28
    elseif dist >= 0x360 then
        return 20
    elseif dist >= 0x200 then
        return 15
    elseif dist >= 0x100 then
        return 10
    end
    return 8
end

local function clamp_u16(v)
    return math.max(0, math.min(65535, v))
end

local function step_toward(x, y, tx, ty, speed)
    local dx = tx - x
    local dy = ty - y
    local dist = math.sqrt(dx * dx + dy * dy)
    if dist <= speed or dist < 1.0 then
        return tx, ty
    end
    local nx = x + math.floor(dx * speed / dist + (dx >= 0 and 0.5 or -0.5))
    local ny = y + math.floor(dy * speed / dist + (dy >= 0 and 0.5 or -0.5))
    return clamp_u16(nx), clamp_u16(ny)
end

local function pick_enemy(c, enemies)
    local best, best_d = nil, nil
    for _, e in ipairs(enemies) do
        if e.id == c.combat_target_id then
            return e
        end
        local d = M.rom_distance(c.x, c.y, e.x, e.y)
        if best == nil or d < best_d then
            best, best_d = e, d
        end
    end
    return best
end

function M.step(ctx)
    local leader = ctx.leader
    local enemies = ctx.enemies or {}
    local results = {}
    for i, c in ipairs(ctx.companions or {}) do
        if not c.active then
            results[i] = { active = false }
        elseif c.dead or c.down then
            local dir, flip = M.heading_to_direction(c.heading or 0x8000)
            results[i] = {
                active = true, x = c.x, y = c.y, heading = c.heading or 0x8000,
                direction = dir, flip_x = flip, think_timer = 0,
                target_x = c.x, target_y = c.y, anim_id = "down",
                anim_frame = 0, anim_tick = 0, moving = false,
                action_cooldown = 0, combat_target_id = "", attack_requested = false,
            }
        else
            local timer = (c.think_timer or 0) - 1
            local cooldown = math.max(0, (c.action_cooldown or 0) - 1)
            local tx, ty = c.target_x or 0, c.target_y or 0
            local nx, ny = c.x, c.y
            local heading = c.heading or leader.heading
            local anim_id, anim_frame, anim_tick = "idle", 0, 0
            local moving = false
            local target_id = ""
            local attack_requested = false
            local attack_x, attack_y = 0, 0

            local enemy = (#enemies > 0 and (c.posture or 0) > 0) and pick_enemy(c, enemies) or nil
            if enemy ~= nil then
                target_id = enemy.id
                tx, ty = enemy.x, enemy.y
                local edist = M.rom_distance(c.x, c.y, enemy.x, enemy.y)
                local max_range = c.has_ranged and M.RANGED_MAX_DIST or M.MELEE_MAX_DIST
                heading = M.heading_between(c.x, c.y, enemy.x, enemy.y)
                if edist > max_range then
                    nx, ny = step_toward(c.x, c.y, enemy.x, enemy.y, M.catchup_speed(edist))
                    moving = (nx ~= c.x or ny ~= c.y)
                    if moving then
                        anim_id = "walk"
                        anim_tick = ((c.anim_tick or 0) + 1) % M.ANIM_TICKS_PER_FRAME
                        anim_frame = anim_tick == 0 and (((c.anim_frame or 0) + 1) % 4) or (c.anim_frame or 0)
                    end
                elseif cooldown <= 0 then
                    attack_requested = true
                    attack_x, attack_y = enemy.x, enemy.y
                    anim_id = c.has_ranged and "weapon" or "strike"
                    cooldown = math.max(20, 50 - (c.quickness or 2) * 3)
                end
            else
                local leader_dist = M.rom_distance(c.x, c.y, leader.x, leader.y)
                if timer < 0 or (tx == 0 and ty == 0) or leader_dist >= M.ARRIVAL_THRESHOLD then
                    if timer < 0 or (tx == 0 and ty == 0) then
                        timer = M.THINK_RELOAD
                    end
                    local dx, dy = M.formation_offset(c.slot, leader.slot, leader.heading)
                    if not c.primary_blocked then
                        tx, ty = clamp_u16(leader.x + dx), clamp_u16(leader.y + dy)
                    elseif not c.opposite_blocked then
                        tx, ty = clamp_u16(leader.x - dx), clamp_u16(leader.y - dy)
                    else
                        tx, ty = leader.x, leader.y
                    end
                end
                local dist = M.rom_distance(c.x, c.y, tx, ty)
                if dist >= M.TELEPORT_THRESHOLD then
                    nx, ny, heading = tx, ty, leader.heading
                elseif dist >= M.ARRIVAL_THRESHOLD then
                    heading = M.heading_between(c.x, c.y, tx, ty)
                    nx, ny = step_toward(c.x, c.y, tx, ty, M.catchup_speed(dist))
                    moving = (nx ~= c.x or ny ~= c.y)
                    if moving then
                        anim_id = "walk"
                        anim_tick = ((c.anim_tick or 0) + 1) % M.ANIM_TICKS_PER_FRAME
                        anim_frame = anim_tick == 0 and (((c.anim_frame or 0) + 1) % 4) or (c.anim_frame or 0)
                    end
                end
            end

            local dir, flip = M.heading_to_direction(heading)
            results[i] = {
                active = true, x = nx, y = ny, heading = heading,
                direction = dir, flip_x = flip, think_timer = timer,
                target_x = tx, target_y = ty, anim_id = anim_id,
                anim_frame = anim_frame, anim_tick = anim_tick, moving = moving,
                action_cooldown = cooldown, combat_target_id = target_id,
                attack_requested = attack_requested,
                attack_target_x = attack_x, attack_target_y = attack_y,
            }
        end
    end
    return { companions = results }
end

return M
