-- rules/matrix_programs.lua: Rebound, Medic, Sleaze, Deception, Relocate, Analyze + trace bar, ROM-traced 2026-10-15.
-- state = 0x17C84 d1 result-panel code; fail = 0x19B34 fail animation. Same table views as matrix_combat. ic_type(node, alert) = 0x19BAE raw type. [C unless marked]
local MX = require("menu.rules.matrix")
local C = require("menu.rules.matrix_combat")
local M = {}
local P = require("enums").MatrixProgramId
M.P = P
local function itype(node, st) return MX.ic_type(node, st.alert, true, true) end

-- Rebound 0x1B8BC: fail -> state 7, unload, FFF0B6 = FF, sfx 0x20. Success -> charges FFF0D9 = successes.
function M.rebound(deck, decker, node, st, roll)
    local s = C.decker_test(deck, decker, node, st, P.REBOUND, roll)
    if s <= 0 then return { state = 7, unload = true } end
    st.rebound = s; return { active = true, charges = s }
end
-- 0x56658 on an incoming IC attack (hits FFF0A4): charges > hits -> -1 charge, reflect; == -> reflect + unload;
-- < -> unload, attack lands. Reflect = 0x5668C: attack(IC, hits >> 1).
function M.rebound_hit(node, st, hits, party)
    local c = st.rebound or 0
    if c > hits then st.rebound = c - 1; C.attack(node, st, hits >> 1, party); return "reflected" end
    st.rebound = 0
    if c == hits then C.attack(node, st, hits >> 1, party); return "reflected_unload" end
    return "failed_unload"
end
-- Medic 0x19C76: dice = Medic rating, TN by persona: >= 8 -> 4, >= 5 -> 5, else 6. Heal persona += successes (cap 10).
function M.medic(deck, roll)
    local tn = deck.persona >= 8 and 4 or deck.persona >= 5 and 5 or 6
    local s = roll(deck.ratings[P.MEDIC], tn)
    if s <= 0 then return { fail = true } end
    deck.persona = math.min(10, deck.persona + s); return { state = 6, healed = s }
end
-- Sleaze 0x19FD0: refused (state 11) once the encounter is on (FFDF84). Else test + opposed vs Evasion:
-- fail, net > 0 -> FFF0A9 = FF (sneaks past) and FFE16B = net; net 0 -> state 10.
function M.sleaze(deck, decker, node, st, roll, encounter)
    if encounter then return { state = 11 } end
    local s = C.decker_test(deck, decker, node, st, P.SLEAZE, roll)
    if s < 0 then return { fail = true, unload = true } end
    local net = C.opposed(deck, node, st, s, roll)
    if net > 0 then st.sleazed = true; st.sleaze = net; return { ok = true, frames = 0x78 } end
    return { state = 10 }
end
-- Deception 0x1A030: refused once encountered (11) / Barrier (1) or Black (8) immune (12), both arm FFDF84 (0x1B706).
-- No decker successes: 0x19B34 status 7, armed. Else the opposed net (FFF0AA) waits for the 0x1BB6A service
-- (FFE0CA 0x2D then 0x3C: resolves on call 107) and 0x1A09C: net > 0 crashes the IC (0x1A154, 6), else 10; unarmed.
M.DECEPTION_FRAMES, M.RELOCATE_FRAMES = 107, 85   -- Relocate 0x1BCE8: +0x13 to 13 every 2nd call, then FFE052 0x3C
function M.deception(deck, decker, node, st, roll, encounter)
    if encounter then return { state = 11, arm = true } end
    local t = itype(node, st); if t == 1 or t == 8 then return { state = 12, arm = true } end
    local s = C.decker_test(deck, decker, node, st, P.DECEPTION, roll)
    if s < 0 then return { state = 7, arm = true } end
    return { net = C.opposed(deck, node, st, s, roll), frames = M.DECEPTION_FRAMES }
end
-- Relocate 0x1A0C4: only vs Trace IC (types 6/7, else 12); no successes: status 7. Neither arms. Else 0x1A106 after
-- the service: net > 0 crashes the IC (trace rewind FFE0C8, 6); else 0x1B706 arms and 10.
function M.relocate(deck, decker, node, st, roll)
    local t = itype(node, st); if t ~= 6 and t ~= 7 then return { state = 12 } end
    local s = C.decker_test(deck, decker, node, st, P.RELOCATE, roll)
    if s < 0 then return { state = 7 } end
    return { net = C.opposed(deck, node, st, s, roll), frames = M.RELOCATE_FRAMES, relocate = true }
end
function M.bypass_resolve(node, pending)
    if pending.net > 0 then node.ic_condition = 0; return { state = 6, crashed = true } end
    return { state = 10, arm = pending.relocate }
end
-- Analyze 0x19D26 tests the runner, then 0x56064 compares the roll against
-- node security + 6. Return the semantic discovery result; the Matrix session
-- records it on the current node instead of exposing its source RAM slot.
function M.analyze(deck, decker, node, st, roll)
    local s = C.decker_test(deck, decker, node, st, P.ANALYZE, roll)
    if s < 0 then return { fail = true, unload = true } end
    local net = s - roll(node.security, math.max(deck.sensor, 2)); if net < 0 then net = 0 end
    local analysis_level = net >= 5 and 4 or net
    return {
        ok = true,
        net = net,
        analysis_level = analysis_level,
        frames = 0x3C,
    }
end
M.DUMP_PALETTE_FADE = { first_frame = 64, frames_per_step = 2, maximum_steps = 7, source = "ROM trace t_kdmg f1146-f1154", confidence = "captured" }
function M.dump_palette_steps(frame)
    local fade = M.DUMP_PALETTE_FADE
    return frame < fade.first_frame and 0 or math.min(math.floor((frame - fade.first_frame) / fade.frames_per_step) + 1, fade.maximum_steps)
end
function M.dump_jitter(r)
    local a, b = r & 0x1F, (r >> 8) & 0x1F
    if r & 0x80 ~= 0 then a = -a end; if r & 0x8000 ~= 0 then b = -b end
    return a, b
end
-- Trace bar (0x1A958 / 0x1AC6A): type 7 starts at 0x4800, type 6 at 0x47C0; 0x7140 starts dump.
-- Relocate (FFE0C8): pos = FFE056 * 4 each frame; >= 0x6B00 -> bar cleared, FFE0F4 = 1.
M.TRACE_START, M.TRACE_END, M.REWIND_END = { [7] = 0x4800, [6] = 0x47C0 }, 0x7140, 0x6B00
function M.trace_frame(bar, st, rewind_pos)
    if st.trace_rewind then
        bar.pos = rewind_pos * 4
        if bar.pos >= M.REWIND_END then st.trace_rewind = false; bar.state = 0; return "cancelled" end
        return "rewinding"
    end
    if bar.state ~= 2 then return "idle" end
    bar.pos = bar.pos + bar.speed
    if bar.pos >= M.TRACE_END then return bar.type == 7 and "burn_dump" or "dump" end
    return "running"
end
-- 0x563CC burn: roll(ic_rating, max(MPCP,2)) - hardening -> MPCP loss; MPCP < 0 -> 0 and response 0; response -1.
function M.burn(deck, node, st, roll)
    local b = roll(MX.ic_rating(node, st.alert), math.max(deck.mpcp, 2))
    if b <= 0 then return 0 end
    b = b - deck.hardening; if b <= 0 then return 0 end
    deck.mpcp = deck.mpcp - b; if deck.mpcp < 0 then deck.mpcp = 0; deck.response = 0 end
    if deck.response > 0 then deck.response = deck.response - 1 end
    return b
end
-- Shield, Smoke and Mirrors activate at their rating (ROM 0x19C6C/0x1C1C0/0x1B7EC).
M.DEFENSES = {
    [P.SHIELD] = "shield",
    [P.SMOKE] = "smoke",
    [P.MIRRORS] = "mirrors",
    [P.REBOUND] = "rebound",
}
function M.start_defense(state, program, rating, ctx, record, slots, slot)
    local defense = M.DEFENSES[program]
    if program == P.REBOUND then
        local game = ctx.game
        local runner = game.party()[game.active_slot()]
        local node = state.nodes[state.current_node]
        local result = {}
        if runner and node then
            result = M.rebound(C.opposed_deck(record), C.decker_of(runner), node,
                { alert = state.alert, mode = state.mode, smoke = state.smoke or 0 },
                function(dice, target) return game.roll_successes(dice, target) end)
        end
        if not result.active then
            state.rebound = 0
            require("menu.rules.deck").unload(record, slots, slot)
            if ctx.sound then ctx.sound(0x20) end
            return false
        end
        rating = result.charges
    end
    state.defenses = state.defenses or {}
    state.defenses[program] = C.SHROUD_PERIOD
    if defense == "shield" then
        state.ic_scheduler.shield = rating
    else
        state[defense] = rating
    end
end

function M.advance_defenses(state, record, slots)
    local changed = false
    local D = require("menu.rules.deck")
    for program, timer in pairs(state.defenses or {}) do
        local defense = M.DEFENSES[program]
        local slot = D.loaded_slot(record, program)
        local expired = slot == nil
        if defense == "shield" then
            expired = expired or (state.ic_scheduler.shield or 0) <= 0
        elseif defense == "rebound" then
            expired = expired or (state.rebound or 0) <= 0
        elseif not expired then
            state[defense], state.defenses[program], expired =
                C.tick_shroud(state[defense], timer)
        end
        if expired then
            if defense == "shield" then
                state.ic_scheduler.shield = 0
            else
                state[defense] = 0
            end
            if slot then D.unload(record, slots, slot) end
            state.defenses[program] = nil
            changed = true
        end
    end
    return changed
end
-- Rebound intercepts an incoming attack before impact and sends it back
-- (ROM 0x1A3E4, 0x1B986-0x1BA42, 0x1A770, 0x56658).
function M.advance_rebound(state, scheduler, ctx)
    local pending = scheduler.pending_attack
    local E = require("enums")
    local Phase = E.MatrixIcActionPhase
    local game = ctx.game
    if scheduler.reflecting then
        scheduler.action_frames_remaining = scheduler.action_frames_remaining - 1
        scheduler.action_phase_frame = scheduler.action_phase_frame + 1
        if scheduler.action_frames_remaining <= 0 then
            local Session = require("menu.matrix_session")
            local world = Session.world_state(game)
            local party = game.party()
            local before = {}
            for i = 0, 2 do
                if party[i] then before[i] = party[i].karma end
            end
            local combat = {
                karma_counter = world.karma_counter or 0,
                passive = world.passive_ic_counter or 0,
            }
            local defeated = C.attack(pending.node, combat, pending.hits >> 1, party)
            world.karma_counter = combat.karma_counter
            world.passive_ic_counter = combat.passive
            for i = 0, 2 do
                if party[i] and before[i] ~= party[i].karma then
                    if type(game.commit_party) == "function" then game.commit_party(party) end
                    break
                end
            end
            Session.commit_world_state(game, world)
            scheduler.reflecting = nil
            scheduler.pending_attack = nil
            scheduler.action_phase = Phase.IDLE
            scheduler.action_frames_remaining = 0
            scheduler.action_phase_frame = 0
            if defeated then Session.begin_ic_exit(state, false) end
        end
        return true
    end
    if not pending.rebound_armed or scheduler.action_phase ~= Phase.PROJECTILE
        or scheduler.action_phase_frame < 23 then
        return false
    end
    pending.rebound_armed = nil
    local D = require("menu.rules.deck")
    local record, slots = game.deck_record(), game.deck_slots()
    local slot = D.loaded_slot(record, P.REBOUND)
    local charges = state.rebound or 0
    if not slot or charges <= 0 then return false end
    if charges > pending.hits then
        state.rebound = charges - 1
    else
        state.rebound = 0
        D.unload(record, slots, slot)
        state.defenses[P.REBOUND] = nil
        game.deck_commit(record, slots)
        -- Keep the in-flight attack from restoring the unloaded program.
        if pending.record ~= record then
            local previous = D.loaded_slot(pending.record, P.REBOUND)
            if previous then D.unload(pending.record, pending.slots, previous) end
        end
        if ctx.sound then ctx.sound(0x2D) end
        if charges < pending.hits then return false end
    end
    scheduler.reflecting = true
    scheduler.action_frames_remaining = E.MatrixIcPhaseFrames.REFLECT
    scheduler.action_phase_frame = 0
    return true
end

return M
