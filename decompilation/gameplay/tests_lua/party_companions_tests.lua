-- ROM-spec unit tests for hired runner companion following and combat AI.
local ROOT = os.getenv("SHADOWRUN_ROOT") or "."
package.path = ROOT .. "/decompilation/gameplay/scripts/?.lua;" ..
    ROOT .. "/decompilation/gameplay/scripts/?/init.lua;" .. package.path

local C = require("party_companions")
local pass, total = 0, 0

local function check(cond, msg)
    total = total + 1
    if cond then
        pass = pass + 1
    else
        print("FAIL: " .. msg)
    end
end

-- ROM 0x15CA4 octagonal distance: max(|dx|,|dy|) + ((min(|dx|,|dy|) + 1) // 2)
check(C.rom_distance(0, 0, 0, 0) == 0, "dist(0,0)==0")
check(C.rom_distance(0, 0, 0x100, 0) == 0x100, "cardinal dist")
check(C.rom_distance(0, 0, 0x100, 0x100) == 0x180, "diagonal dist 0x100,0x100 -> 0x180")
check(C.rom_distance(100, 100, 90, 105) == 13, "signed dist (-10,5) -> 10 + 3 = 13")

-- ROM 0xB6E4 catch-up speed bands
check(C.catchup_speed(0x460) == 28, "speed >= 0x460 is 28")
check(C.catchup_speed(0x360) == 20, "speed >= 0x360 is 20")
check(C.catchup_speed(0x200) == 15, "speed >= 0x200 is 15")
check(C.catchup_speed(0x100) == 10, "speed >= 0x100 is 10")
check(C.catchup_speed(0x0F0) == 8, "speed < 0x100 is 8")

-- Direction + horizontal flip for dynamic actor art (dir >= 5)
local d0, f0 = C.heading_to_direction(0x0000)
local d6, f6 = C.heading_to_direction(0xC000)
check(d0 == 0 and not f0, "north is dir 0, unflipped")
check(d6 == 6 and f6, "west is dir 6, flipped")

-- ROM 0x14508 V-formation flanks around leader heading north (0x0000)
local dx1, dy1 = C.formation_offset(1, 0, 0x0000)
local dx2, dy2 = C.formation_offset(2, 0, 0x0000)
check(dy1 > 0 and dy2 > 0, "both flanks trail behind north-facing leader")
check(dx1 ~= dx2 and dx1 == -dx2, "slot 1 and slot 2 mirror left/right flanks")

-- Blocked-tile fallback & arrival threshold via C.step()
local out_fb = C.step({
    leader = { slot = 0, x = 0x1000, y = 0x1000, heading = 0x0000 },
    companions = {
        { slot = 1, active = true, x = 0x1000, y = 0x1500, think_timer = 0,
          primary_blocked = true, opposite_blocked = false },
        { slot = 2, active = true, x = 0x1000, y = 0x1500, think_timer = 0,
          primary_blocked = true, opposite_blocked = true },
    },
}).companions
check(out_fb[1].target_x == 0x1000 - dx1 and out_fb[1].target_y == 0x1000 - dy1,
    "blocked primary falls back to opposite flank")
check(out_fb[2].target_x == 0x1000 and out_fb[2].target_y == 0x1000,
    "both flanks blocked falls back to leader")
check(out_fb[1].moving and out_fb[1].anim_id == "walk",
    "far companion walks toward formation target")
check(out_fb[1].think_timer == C.THINK_RELOAD, "think timer reloads to 20")

-- Arrival threshold (< 0x1E0 stops)
local out_close = C.step({
    leader = { slot = 0, x = 0x1000, y = 0x1000, heading = 0x0000 },
    companions = {
        { slot = 1, active = true, x = 0x1000 + dx1, y = 0x1000 + dy1, think_timer = 0 },
    },
}).companions
check(not out_close[1].moving and out_close[1].anim_id == "idle",
    "companion inside 0x1E0 arrival threshold idles")

-- Teleport catch-up (>= 0x1400 snaps to target)
local out_tp = C.step({
    leader = { slot = 0, x = 0x3000, y = 0x3000, heading = 0x0000 },
    companions = {
        { slot = 1, active = true, x = 0x1000, y = 0x1000, think_timer = 0 },
    },
}).companions
check(out_tp[1].x == 0x3000 + dx1 and out_tp[1].y == 0x3000 + dy1,
    "companion >= 0x1400 away teleports to formation slot")

-- ROM 0x13D0C / 0x13E58 combat targeting, posture gate, ranged/melee bands
local enemies = {
    { id = "far_guard", x = 0x1500, y = 0x1000 },
    { id = "near_guard", x = 0x1200, y = 0x1000 },
}
local out_combat = C.step({
    leader = { slot = 0, x = 0x1000, y = 0x1000, heading = 0x0000 },
    enemies = enemies,
    companions = {
        { slot = 1, active = true, x = 0x1000, y = 0x1000, posture = 1,
          has_ranged = true, action_cooldown = 0, quickness = 4 },
        { slot = 2, active = true, x = 0x1000, y = 0x1000, posture = 0,
          has_ranged = true, action_cooldown = 0, quickness = 4 },
    },
}).companions
check(out_combat[1].combat_target_id == "near_guard" and out_combat[1].attack_requested,
    "aggressive companion engages nearest hostile and fires")
check(out_combat[1].anim_id == "weapon" and out_combat[1].action_cooldown >= 20,
    "ranged attack uses weapon pose and sets cooldown")
check(not out_combat[2].attack_requested and out_combat[2].combat_target_id == "",
    "passive posture (0) ignores enemies")

-- Melee companion closes distance when enemy is beyond 0x03C0
local out_melee = C.step({
    leader = { slot = 0, x = 0x1000, y = 0x1000, heading = 0x0000 },
    enemies = { { id = "far_guard", x = 0x1500, y = 0x1000 } },
    companions = {
        { slot = 1, active = true, x = 0x1000, y = 0x1000, posture = 1,
          has_ranged = false, action_cooldown = 0 },
    },
}).companions
check(out_melee[1].moving and not out_melee[1].attack_requested and out_melee[1].x > 0x1000,
    "melee companion advances toward hostile beyond 0x03C0")

-- Downed/dead companion holds position with down anim
local out_down = C.step({
    leader = { slot = 0, x = 0x2000, y = 0x2000, heading = 0x0000 },
    companions = {
        { slot = 1, active = true, down = true, x = 0x1000, y = 0x1000, heading = 0x8000 },
    },
}).companions
check(out_down[1].anim_id == "down" and out_down[1].x == 0x1000 and not out_down[1].moving,
    "downed companion stays put in down pose")

print(string.format("party_companions_tests: %d/%d passed", pass, total))
assert(pass == total, "party_companions_tests failed")
