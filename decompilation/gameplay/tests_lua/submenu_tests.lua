-- lua5.4 decompilation/gameplay/tests_lua/submenu_tests.lua (run from the repository root): ported submenus (item action, clips,
-- attributes/skills, magic, pocket secretary). Each check cites its source: [C ROM] or [srx].
package.path = "decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;" .. package.path
local E = require("enums"); local Route = require("menu")
local SpellIds = require("data.spells").catalog_order
local Inventory = require("menu.rules.inventory")
local function cell(column, row) return { column = column, row = row } end
local function equipment_item(id, column, row, properties)
    local item = properties or {}
    item.id, item.cell = id, cell(column, row)
    return item
end
local P, S, MM = E.Pad, E.MenuScreen, E.MenuMessage
local fails, n = 0, 0
local function check(c, msg) n = n + 1; if not c then fails = fails + 1; print("FAIL " .. msg) end end
local function zeros(k) local t = {}; for i = 0, k - 1 do t[i] = 0 end; return t end
local function deck_slots()
    local slots = {}
    for i = 0, 4 do slots[i] = { status = 6, timer = 1, phase = 1 } end
    return slots
end
local function runner(o)
    local r = { runner_facts = {
            lifecycle = { active = true, downed = false, dead = false },
            clip_distribution_remainder = false,
        }, clips = 2, rounds = 0,
        equipped_weapon_id = "american_l36", equipped_weapon_cell = cell(0, 0),
        selected_spell_id = nil, equipped_armor_id = nil,
        first_aid_continuation = E.RunnerContinuation.IDLE,
        equipment = {},
        attributes = { body = 0, quickness = 0, strength = 0, charisma = 0,
                       intelligence = 0, willpower = 0 },
        skills = { sorcery = 0, firearms = 0, pistols = 0, smgs = 0,
                   shotguns = 0, melee_combat = 0, throwing = 0,
                   computer = 0, biotech = 0, electronics = 0,
                   reputation = 0, negotiation = 0 },
        karma = 0, race = E.RunnerRace.HUMAN,
        character_class = E.RunnerClass.DECKER,
        magic = 0, force = 1, posture = 2, stun = 10, physical = 10 }
    for k, v in pairs(o or {}) do
        if k == "downed" or k == "dead" or k == "active" or
           k == "clip_distribution_remainder" then
            if k == "clip_distribution_remainder" then
                r.runner_facts[k] = v
            else
                r.runner_facts.lifecycle[k] = v
            end
        elseif (k == "equipped_weapon_id" or
                k == "equipped_weapon_cell" or
                k == "selected_spell_id" or k == "equipped_armor_id") and
               v == false then
            r[k] = nil
        else
            r[k] = v
        end
    end
    return r
end
local function mk(o)
    o = o or {}
    local log = { sounds = {}, blanks = {}, windows = {}, closed = false, legacy = {}, dismissed = nil }
    local g = { party = o.party or { [0] = runner(o.leader) }, reselects = 0, ticks = 0 }
    local host = {
        play_sound = function(id) log.sounds[#log.sounds + 1] = id end, redraw = function() end,
        blank = function(m) log.blanks[#log.blanks + 1] = m end,
        set_window = function(w) log.windows[#log.windows + 1] = w end, set_screen = function() end,
        mask = function() end,
        menu_closed = function() log.closed = true end,
        legacy_open = function(s) log.legacy[#log.legacy + 1] = s end,
        legacy_advance = function(s, ev) if ev & P.START ~= 0 then return false, o.legacy_exit end; return true end,
        notebook_page = function() end,
    }
    local game = {
        reselect_leader = function() g.reselects = g.reselects + 1 end,
        leader_posture = function() return 2 end, set_leader_posture = function() end,
        leader_class = function() return g.party[0].character_class end,
        party = function() return g.party end, active_slot = function() return 0 end,
        slot_active_set = function() local t = {}; for i = 0, 2 do t[i] = g.party[i] ~= nil end; return t end,
        magazine_capacity = function() return o.cap or 0x40 end, roll_successes = function(d, t) g.rolls = (g.rolls or 0) + 1; local q = o.rolls; return q and table.remove(q, 1) or 1 end,
        pocket_extra_row = function() return o.extra or false end,
        secretary_effect_tick = function() g.ticks = g.ticks + 1 end,
        group_item_ids = function() return { 14, 0 } end, cyberdeck_available = function() return o.deck or false end,
        notebook = function() return {
            gates = o.gates or {}, current_run = false,
            tip_ids = { 0, 2 }, referral_ids = o.refs or { 0, 2, 4 },
            contact_ids = o.contact_ids or {},
            shadowrunner_ids = o.shadowrunner_ids or {},
        } end,
        dismiss_runner = function(s) log.dismissed = s end,
        clear_debug_unlock = function() g.unlock = false end, set_nuyen = function(v) g.nuyen = v end,
        install_test_deck = function() g.deck = true end, set_contacts = function(m) g.contacts = m end,
        set_walk_fast = function() g.fast = true end, jack_in = function(n) g.jack = n; return o.abort or false end,
        field_resume = function() g.resumed = true end, kill_leader = function() g.killed = true end,
        set_leader_spells = function(t) g.spells = t end,
        is_outside_area = function() return o.outside_area ~= false end, in_combat = function() return o.combat or false end,
        save_game = function(n) g.saved = n; return o.save_ok ~= false end, load_game = function(n) g.loaded = n; return o.load_ok or false end,
        save_status = function(n) return (o.save_status or {})[n] or 0 end,
        deck_enter = function() g.deck_in = true; return 7 end, deck_leave = function(v) g.deck_out = v end,
        set_deck_mode = function(v) g.mode = v end,
        deck_record = function() return g.rec end, deck_slots = function() return g.dslots end,
        deck_commit = function() g.commits = (g.commits or 0) + 1 end, program_unloaded = function(p) g.unloaded = p end,
        deck_paint_stats = function() g.stats = true end, run_state = function() return o.run or 0 end,
        run_node_kind = function() return o.node or 0 end, run_action = function() return o.action or 0 end,
        deck_paint_run = function(i) g.run_text = i end, show_map = function() g.map = true end,
        show_retreat = function() g.rmap = true end, deck_restore_screen = function() g.restored = true end,
        previous_node = function() return o.prev or -1 end, retreat = function() g.retreated = true end,
        matrix_online = function() return o.online or false end, matrix_node = function() return { ic_condition = 10, ic_code = o.ic == 8 and 4 or 0, ic_rating = 6, ic_rating2 = 0 } end,
        alert = function() return -1 end, in_alert = function() return true end,
        matrix_node_discovered = function() return true end,
        apply_physical = function(d) g.party[0].physical = math.max(0, g.party[0].physical + d) end,
        matrix_logout = function() g.logout = true end,

        spell_table = function() return o.spells end,
        -- sr-refactor game API (record copies are committed back explicitly)
        commit_party = function(p) for k, v in pairs(p) do g.party[k] = v end end,
        set_runner_ammo = function(slot, clips, rounds) local r = g.party[slot]; r.clips, r.rounds = clips, rounds end,
        consume_debug_unlock = function() g.unlock = false end,
        seed_debug_contacts = function() g.debug_contacts = true end,
        set_spell_table = function(t) g.spells = t end,
        matrix_world_state = function() return { field = { alarm = 0 } } end, commit_matrix_world_state = function(w) g.world = w end,
        source_random_bound = function(n) g.draws = (g.draws or 0) + 1; return 0 end, matrix_alert_random_bound = function(n) return 0 end,
    }
    g.rec = o.rec or { memory = 40, storage = 500, load_io = 3, ratings = zeros(12), active = { [0] = -1, -1, -1, -1, -1 },
        files = { [0] = { id = -1, size = 0 }, { id = -1, size = 0 }, { id = -1, size = 0 }, { id = -1, size = 0 }, { id = -1, size = 0 } } }
    g.dslots = deck_slots()
    local r = Route.new(host, game); r:open(S.COMMAND); return r, log, g
end
local function top(r) return r:top().screen end
local function st(r) return r:top().state end
local function page(r, p) while r.stack[1].state.section ~= p do r:frame(P.LEFT) end end

local function section(name, fn) local ok, err = pcall(fn); if not ok then fails = fails + 1; n = n + 1; print('STALE section [' .. name .. ']: ' .. tostring(err)) end end
-- Shared fixtures (hoisted: several sections use the same modules / ROM image).
local ROM_PATH = "decompilation/input/shadowrun_genesis_us.bin"   -- tracked in git; ROM checks are mandatory
local ROM = (function() local f = io.open(ROM_PATH, "rb"); if not f then return nil end; local d = f:read("a"); f:close(); return d end)()
check(ROM ~= nil and #ROM == 0x200000, "ROM image present (" .. ROM_PATH .. ")")
local AT = require("menu.screens.attributes").Attributes
local MR = require("menu.rules.magic")
local MXr = require("menu.rules.matrix")
local MatrixWorldEffectModes = require("data.matrix_world_effect_modes")
-- The host exposes a compact list of semantic spell records.
local function sp(id, limit)
    return { id = id, force_limit = limit, availability = 0,
             difficulty_modifier = 0, base_effect = 0 }
end
local function deck(o) o = o or {}; o.deck = true; local r, l, g = mk(o); r:frame(P.A); r:frame(P.DOWN); r:frame(P.DOWN); r:frame(P.A); return r, l, g end
-- ---- clips (ROM 0x11B58: one-shot, out/menu_sound_sites.txt) ------------------------------------------
section('clips (ROM 0x11B58: one-shot, ou', function()
local function clips(o) local r, l, g = mk(o); page(r, E.CommandSection.CLIPS); r:frame(P.A); return r, l, g end
local r, log, g = clips(); check(top(r) == S.CLIPS, "clips open")
r:frame(P.LEFT); check(st(r).selected_action == E.ClipsAction.CANCEL and log.sounds[#log.sounds] == 0x25, "L 0x25 wrap [C 0x11BE8]")
r:frame(P.START); check(top(r) == S.CLIPS, "Start ignored in clips [C]")
r:frame(P.RIGHT); r:frame(P.B)       -- B acts like A; empty magazine reloads without prompt
check(log.sounds[#log.sounds] == 0x24 and g.party[0].clips == 1 and g.party[0].rounds == 0x26, "B=A 0x24 reload 0x26 [C 0x11C3C]")
check(top(r) == S.MESSAGE and st(r).message == MM.RELOADED, "Rock & Roll text")
local s0 = #log.sounds; r:frame(P.UP); check(top(r) == S.COMMAND and #log.sounds == s0 + 1, "0xD94 any edge silent -> Command (+0x10E2E refresh)")
r:frame(P.A); r:frame(P.A); check(top(r) == S.RELOAD_CONFIRM and st(r).yes == false, "prompt default No [C 0x127B0 eori]")
r:frame(P.B); r:frame(P.START); check(top(r) == S.RELOAD_CONFIRM, "prompt ignores B/Start [C]")
r:frame(P.A); check(top(r) == S.COMMAND and g.party[0].clips == 1, "No -> silent exit [C 0x11D84]")
r:frame(P.A); r:frame(P.A); r:frame(P.LEFT | P.RIGHT); check(st(r).yes == true, "L+R toggles once [C]")
r:frame(P.A); check(g.party[0].clips == 0 and g.party[0].rounds == 0x40 and st(r).message == MM.RELOADED, "Yes reloads, capped")
-- 0x12062 prints "<name> is out of ammo clips!" (0xD1AC6), but the caller's 0x11C9C path runs 0x12C36 (clear
-- center window from $C118) before drawing "Function Aborted!" (0xD1ED8) with no wait in between, so the
-- visible result is Function Aborted [C 0x12062/0x11C46/0x11C9C/0x12C36].
r:frame(P.A); r:frame(P.A); r:frame(P.A); check(st(r).message == MM.FUNCTION_ABORTED and g.party[0].clips == 0, "out of clips -> Function Aborted [C 0x12062 -> 0x11C9C]")
r:frame(P.A); local rc = clips(); rc:frame(P.LEFT); rc:frame(P.C); check(st(rc).message == MM.FUNCTION_ABORTED, "Cancel -> Function Aborted [C 0xD1ED8]")
-- clip trade
local party = { [0] = runner({ clips = 3 }), [1] = runner({ clips = 0 }) }
local r2, _, g2 = mk({ party = party }); page(r2, E.CommandSection.CLIPS); r2:frame(P.A); r2:frame(P.RIGHT); r2:frame(P.A)
check(top(r2) == S.CLIP_TRADE and st(r2).quantity == 3, "trade opens with full count [srx]")
r2:frame(P.A); check(st(r2).quantity == 1, "increase wraps to 1")
r2:frame(P.RIGHT); r2:frame(P.RIGHT); r2:frame(P.A)
check(g2.party[0].clips == 2 and g2.party[1].clips == 1 and st(r2).message == MM.EXCHANGE_COMPLETE, "trade transfers")
r2:frame(P.A); check(top(r2) == S.COMMAND, "trade result exits clips [C 0x11CB6]")
local r2b = mk({ party = { [0] = runner({ clips = 3 }), [1] = runner() } }); page(r2b, E.CommandSection.CLIPS); r2b:frame(P.A); r2b:frame(P.RIGHT); r2b:frame(P.A)
local l2n = #r2b.stack; r2b:frame(P.START); check(st(r2b).message == MM.FUNCTION_ABORTED, "trade Start aborts [C 0x11F7A]")

end)
-- ---- item action ----------------------------------------------------------------------------------------
section('item action', function()
local r3 = mk({ leader = { equipment = {
    equipment_item("mana_zap_focus", 0, 0),
} } }); page(r3, E.CommandSection.INVENTORY_LEFT); r3:frame(P.A)
check(top(r3) == S.ITEM_ACTION, "item action open")
r3:frame(P.LEFT); check(st(r3).selected_action == E.InventoryAction.CANCEL, "action wrap")
r3:frame(P.A); check(top(r3) == S.COMMAND, "cancel pops")
r3:frame(P.A); r3:frame(P.C); check(top(r3) == S.ITEM_ACTION, "item row: C no-op [C 0x118A0]")
r3:frame(P.START); check(top(r3) == S.COMMAND, "item row: Start exits [C 0x118A4]")
r3:frame(P.A); r3:frame(P.LEFT); r3:frame(P.B); check(top(r3) == S.COMMAND, "item row: B confirms like A [C 0x1188A]")

end)
section('inventory uses positioned item records', function()
    local member, offers = runner(), Inventory.offer_container({ { cell = { column = 0, row = 0 } }, { cell = { column = 1, row = 0 } }, { cell = { column = 2, row = 0 } }, { cell = { column = 3, row = 0 } }, { cell = { column = 4, row = 0 } }, { cell = { column = 5, row = 0 } } })
    local expected = 1
    for row = 0, Inventory.ROWS - 1 do
        for column = 0, Inventory.COLUMNS - 1 do
            local position = cell(column, row)
            Inventory.set_cell(member, position,
                equipment_item("medkit", column, row))
            local selected = Inventory.selected(member, column, row)
            check(selected ~= nil and selected.id == "medkit" and Inventory.same_cell(selected.cell, position) and
                  Inventory.capacity(Inventory.container(member)) == 8 and Inventory.container(member).dimensions.rows == 4 and Inventory.container(member).dimensions.columns == 2 and Inventory.container(member).options.empty_selectable and (expected ~= 1 or Inventory.same_cell(Inventory.move_cursor(Inventory.container(member), position, "right"), { column = 1, row = 0 })),
                  "inventory cell round-trips at visual position " .. expected)
            expected = expected + 1
        end
    end
    check(Inventory.free_cell(member) == nil and Inventory.capacity(offers) == 8 and offers.dimensions.rows == 1 and offers.dimensions.columns == 8 and not offers.options.empty_selectable and Inventory.same_cell(Inventory.move_cursor(offers, { column = 4, row = 0 }, "right"), { column = 5, row = 0 }) and Inventory.same_cell(Inventory.move_cursor(offers, { column = 5, row = 0 }, "right"), { column = 5, row = 0 }), "full inventory has no free cell")
    local cleared = cell(1, 2)
    Inventory.set_cell(member, cleared, nil)
    local free = Inventory.free_cell(member)
    check(Inventory.same_cell(free, cleared), "first empty cell uses row-major UI order")
    check(Inventory.percent(15, 30) == 50 and table.concat(Inventory.consume_source_item(13, 0, 0, 13, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0), ",") == "3,13,1" and
          Inventory.percent(1, 6) == 17 and
          Inventory.scale(50, 30) == 15 and
          Inventory.scale(100, 64) == 64 and
          Inventory.percent(12, 0) == 0 and table.concat(Inventory.consume_source_item(13, 0, 0, 13, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0), ",") == "3,0,0",
          "ammo ratios and source charge consumption preserve exact values")
    local totem = equipment_item("gator_totem", 1, 3)
    check(not Inventory.remove_item({ equipment = { totem } }, totem, true, true) and
          Inventory.remove_item({ equipment = { equipment_item("gator_totem", 0, 3) } }, equipment_item("gator_totem", 0, 3), true, true) and
          not Inventory.transfer({ equipment = { totem } }, totem, { equipment = {} }, { column = 0, row = 0 }),
          "the fixed totem cell is protected by item semantics")
end)
-- ---- attributes ------------------------------------------------------------------------------------------
section('attributes', function()
local r4, l4, g4 = mk(); page(r4, E.CommandSection.ATTRIBUTES_SKILLS); r4:frame(P.A)
check(top(r4) == S.ATTRIBUTES_SKILLS and l4.windows[#l4.windows] == E.WindowPlane.OFF, "attr window off [C 0xD024]")
r4:frame(P.UP); check(st(r4).row == 0, "row clamp")
for _ = 1, 12 do r4:frame(P.DOWN) end; check(st(r4).row == 9, "row clamp hi")
r4:frame(P.A); check(top(r4) == S.COMMAND, "view-only A leaves [srx command_view_only]")
local hr = runner({ karma = 7, race = E.RunnerRace.ELF }); hr.attributes.quickness = 6
local hr_status, hr_next, hr_cost = AT.preview(hr, 0, 1)
check(hr_status == "available" and hr_next == 7 and hr_cost == 7,
      "Elf Quickness uses its race cap of seven")
check(AT.apply(hr, 0, 1) == "upgraded" and hr.attributes.quickness == 7 and hr.karma == 0, "attr cost = next value")
local sr = runner({ karma = 10, character_class = E.RunnerClass.MAGE }); sr.skills.firearms = 3
local _, nxt, cost = AT.preview(sr, 0, 4 + E.Skill.PISTOLS)
check(nxt == 4 and cost == 6, "specialty defaults to firearms, cost ceil(1.5n) [srx]")
for _, caster in ipairs({ E.RunnerClass.MAGE, E.RunnerClass.SHAMAN }) do
    check(AT.preview(runner({ character_class = caster }), 0, 4) == "available",
          caster .. " can raise Sorcery")
end
for _, noncaster in ipairs({ E.RunnerClass.SAMURAI, E.RunnerClass.DECKER }) do
    check(AT.preview(runner({ character_class = noncaster }), 0, 4) == "class_restricted",
          noncaster .. " cannot raise Sorcery")
end
local human_body = runner({ race = E.RunnerRace.HUMAN })
human_body.attributes.body = 6
check(AT.preview(human_body, 0, 0) == "at_limit",
      "Human Body stops at its race maximum of six")
local troll_body = runner({ race = E.RunnerRace.TROLL })
troll_body.attributes.body = 10
local troll_status, troll_next, troll_cost = AT.preview(troll_body, 0, 0)
check(troll_status == "available" and troll_next == 11 and troll_cost == 11,
      "Troll Body uses its race maximum of eleven")
-- hotel mode prompt
local r4b, _, g4b = mk({ leader = { karma = 5 } }); r4b:apply(r4b:top(), { transition = E.MenuTransition.PUSH, screen = S.ATTRIBUTES_SKILLS, args = { karma = true } })
r4b:frame(P.A); check(top(r4b) == S.UPGRADE_PROMPT, "karma prompt")
r4b:frame(P.B); check(top(r4b) == S.ATTRIBUTES_SKILLS and g4b.party[0].attributes.body == 1 and g4b.party[0].karma == 4, "upgrade applied")

end)
-- ---- magic -----------------------------------------------------------------------------------------------
section('magic', function()
local r5 = mk(); page(r5, E.CommandSection.MAGIC); r5:frame(P.A); check(top(r5) == S.MAGICAL_DEFENSE, "non-caster -> defense [srx]")
local spells = { sp("flame_dart", 4), sp("flame_bolt", 2),
                 sp("hellblast", 6) }
local r6, _, g6 = mk({ leader = { character_class = E.RunnerClass.MAGE, magic = 3 }, spells = spells })
page(r6, E.CommandSection.MAGIC); r6:frame(P.A); check(top(r6) == S.MAGIC, "caster spell grid")
local magic_view = st(r6).magic_view
check(magic_view.title_text_x == 128 and
      magic_view.spell_ids[1] == "flame_dart" and
      magic_view.spell_ids[2] == "flame_bolt" and
      magic_view.spell_ids[3] == "hellblast" and
      magic_view.spell_ids[4] == nil and
      magic_view.spell_codes == nil and st(r6).table.entries == nil and
      st(r6).table[1].code == nil and
      magic_view.spell_grid_icon_height == 16 and
      magic_view.cursor_offset_x == 0 and magic_view.cursor_offset_y == 0,
      "Lua publishes spell grid/title layout; e6 9060 shows no third icon row [C]")
r6:frame(P.LEFT); check(st(r6).sel.column == 2 and
      st(r6).magic_view.cursor_offset_x == 64 and
      st(r6).magic_view.cursor_offset_y == 0,
      "FDFE cursor column offset uses 32-pixel stride [C]")
r6:frame(P.DOWN); check(st(r6).sel.row == 0, "single row: no row move")
r6:frame(P.A); check(top(r6) == S.MAGIC_FORCE and st(r6).force == 6, "force starts at limit")
r6:frame(P.RIGHT); check(st(r6).force == 6, "force clamp hi"); r6:frame(P.LEFT); check(st(r6).force == 5 and g6.party[0].force == 5, "force -1 updates runner through inventory model")
r6:frame(P.DOWN); check(top(r6) == S.MAGIC_POSTURE, "down -> posture"); r6:frame(P.UP); check(top(r6) == S.MAGIC_FORCE, "up -> force")
r6:frame(P.DOWN); r6:frame(P.A)
check(top(r6) == S.MAGIC and g6.party[0].selected_spell_id == "hellblast" and g6.party[0].force == 5 and g6.party[0].equipped_weapon_id == nil and g6.party[0].rounds == 6, "spell equipped with initial force in rounds")

local offset_spells = {}
for _, id in ipairs(SpellIds) do offset_spells[#offset_spells + 1] = sp(id, 1) end
local r_cursor = mk({ leader = { character_class = E.RunnerClass.MAGE, magic = 3, equipped_weapon_id = false, equipped_weapon_cell = false, selected_spell_id = false }, spells = offset_spells })
page(r_cursor, E.CommandSection.MAGIC); r_cursor:frame(P.A)
r_cursor:frame(P.RIGHT)
r_cursor:frame(P.DOWN)
check(st(r_cursor).sel.column == 1 and st(r_cursor).sel.row == 1 and
      st(r_cursor).magic_view.cursor_offset_x == 32 and
      st(r_cursor).magic_view.cursor_offset_y == 24,
      "FDFE cursor row offset uses 24-pixel stride [C]")

-- e6 opens Magic with A at 8940; F0DA/F0DB = 5/1 on the first lit frame
-- 8952, then phase 0 at 9060, 1 at 9265 and 1 at 9400 [C]. The live host
-- skips menu heartbeats during the 12 blank frames, so heartbeat n after A
-- is e6 frame 8952 + n.
local r_phase = mk({ leader = { character_class = E.RunnerClass.MAGE, magic = 3, equipped_weapon_id = false, equipped_weapon_cell = false, selected_spell_id = false }, spells = spells })
page(r_phase, E.CommandSection.MAGIC); r_phase:frame(P.A)
check(st(r_phase).magic_view.cursor_phase == 1 and st(r_phase).cursor_timer == 5,
      "Magic entry leaves FDFE timer/phase 5/1 (e6 8952) [C]")
local function run_to(r, from, to) for _ = from + 1, to do r:frame(0) end end
run_to(r_phase, 8952, 8958)
check(st(r_phase).magic_view.cursor_phase == 2 and st(r_phase).cursor_timer == 6, "Magic first tick at e6 8958 [C]")
run_to(r_phase, 8958, 9060)
check(st(r_phase).magic_view.cursor_phase == 0, "Magic cursor phase at e6 9060 [C]")
run_to(r_phase, 9060, 9265)
check(st(r_phase).magic_view.cursor_phase == 1, "Magic cursor phase at e6 9265 [C]")
run_to(r_phase, 9265, 9400)
check(st(r_phase).magic_view.cursor_phase == 1, "Magic cursor phase at e6 9400 [C]")

-- e6 B 9060 -> Set Force & Posture, A 9260 -> back: FDFE ticks stay on
-- 9043 + 7k across both transitions, so the clock never resets [C emulator].
local function phase_trace(with_force)
    local r = mk({ leader = { character_class = E.RunnerClass.MAGE, magic = 3, equipped_weapon_id = false, equipped_weapon_cell = false, selected_spell_id = false }, spells = spells })
    page(r, E.CommandSection.MAGIC); r:frame(P.A)
    local trace = {}
    for f = 1, 460 do
        local key = 0
        if with_force and f == 120 then key = P.B end
        if with_force and f == 320 then key = P.A end
        r:frame(key)
        if f > 320 and top(r) == S.MAGIC then trace[#trace + 1] = st(r).magic_view.cursor_phase end
    end
    return trace, top(r)
end
local plain = phase_trace(false)
local pushed, last_top = phase_trace(true)
check(last_top == S.MAGIC and #pushed == #plain, "Force round trip returns to spell select")
local same = true
for i = 1, #plain do if plain[i] ~= pushed[i] then same = false end end
check(same, "Magic cursor clock persists across Set Force & Posture [C e6]")

end)
-- ---- pocket secretary --------------------------------------------------------------------------------------
section('pocket secretary', function()
local r7, l7, g7 = mk(); r7:frame(P.A); local s0 = #l7.sounds; r7:frame(P.DOWN); r7:frame(P.UP); check(top(r7) == S.POCKET_SECRETARY and #l7.sounds == s0, "PS nav silent [C]")
r7:frame(P.UP); check(st(r7).row == 5, "PS wrap to the last row, the port OPTIONS row after the 5 ROM rows [C 0xC376 wrap]")
local r7x = mk({ extra = true }); r7x:frame(P.A); r7x:frame(P.UP); check(st(r7x).row == 6, "FFF101 extra row after OPTIONS [C]")
local f7, d7 = require("menu.rules.random_grid").frames, g7.draws or 0   -- Grid state is module-wide (r7x reset it)
r7:frame(P.DOWN); check(st(r7).row == 0 and st(r7).grid_effect_frames == f7 + 1 and g7.draws == d7 + 3, "0xE660 every frame, 3 RNG draws [C]")
r7:frame(P.B); check(top(r7) == S.POCKET_SECRETARY, "B ignored (A bit14 only) [C]")
r7:frame(P.C); check(g7.reselects == 1, "C -> 0x391A [C]")
r7:frame(P.A); check(top(r7) == S.NOTEBOOK and #st(r7).options == 2, "notebook gated rows")
r7:frame(P.DOWN); r7:frame(P.A); check(top(r7) == S.NOTEBOOK_TIPS and st(r7).visible_entry_ids[1] == 0 and st(r7).visible_entry_ids[2] == 2, "Tips uses host-projected content IDs")
r7:frame(P.RIGHT); r7:frame(P.RIGHT); check(st(r7).page == 1, "tips clamp")
r7:frame(P.B); r7:frame(P.START); check(top(r7) == S.POCKET_SECRETARY, "Tips B, then Notebook Start returns to PS [C]")
r7:frame(P.DOWN); r7:frame(P.DOWN); r7:frame(P.A); check(top(r7) == S.MESSAGE and st(r7).message == MM.NO_CYBERDECK, "no deck")
r7:frame(P.A); r7:frame(P.START); check(top(r7) == S.COMMAND and r7:is_open(), "PS start -> command rebuild")
local r8, l8 = mk({ party = { [0] = runner(), [1] = runner() } }); r8:frame(P.A); for _ = 1, 3 do r8:frame(P.DOWN) end
local dismiss_sound_start = #l8.sounds
r8:frame(P.A)
check(top(r8) == S.DISMISS_RUNNER and
      #l8.sounds == dismiss_sound_start + 1 and
      l8.sounds[#l8.sounds] == E.MenuSound.MOVE,
      "Dismiss Runner open plays the ROM 0x25 move cue [C ROM 0xC4C0 -> 0xC4FA]")
r8:frame(P.DOWN); r8:frame(P.A)
check(l8.dismissed == 1 and top(r8) == S.POCKET_SECRETARY, "dismiss runner 1")
end)
-- [C] C2C8 resets the Pocket Secretary row on a child return and C2AA rebuilds.
do
    local parent_return = mk()
    parent_return:frame(P.A)
    parent_return:frame(P.DOWN)
    parent_return:frame(P.A)
    check(top(parent_return) == S.GROUP_ITEMS and
          parent_return.stack[2].state.row == 1 and
          parent_return.stack[3].state.visible_item_ids[1] == 14 and
          parent_return.stack[3].state.visible_item_ids[2] == 0 and
          parent_return.stack[3].state.group_item_flags == nil,
          "Group Items receives ordered item IDs without save flags")
    parent_return:frame(P.START)
    check(top(parent_return) == S.POCKET_SECRETARY and
          parent_return.stack[2].state.row == 0,
          "Pocket Secretary child return rebuilds at row 0 [C]")
end

-- [C] F236's B branch shares A dispatch; only Start returns to the parent.
do
    local notebook_return = mk()
    notebook_return:frame(P.A)
    notebook_return:frame(P.A)
    notebook_return:frame(P.DOWN)
    notebook_return:frame(P.B)
    check(top(notebook_return) == S.NOTEBOOK_TIPS and
          notebook_return.stack[3].state.row == 1,
          "Notebook B dispatches the selected Tips row like A [C]")
    notebook_return:frame(P.B)
    check(top(notebook_return) == S.NOTEBOOK and
          notebook_return.stack[3].state.row == 0,
          "Notebook child return rebuilds at Current Run row 0 [C]")
    notebook_return:frame(P.START)
    check(top(notebook_return) == S.POCKET_SECRETARY and
          notebook_return.stack[2].state.row == 0,
          "Notebook Start returns to Pocket Secretary [C]")
end

-- [C] C56E7 carries the blank no-run row; C56D6 is the 16-cell Notebook underline.
do
    local file = io.open("decompilation/assets/dialogue/script-text.json", "rb")
    local catalog = file and file:read("*a") or ""
    if file then file:close() end
    local function raw_json_value(key)
        local marker = '"' .. key .. '": "'
        local start = catalog:find(marker, 1, true)
        if not start then return nil end
        start = start + #marker
        local finish = catalog:find('"', start, true)
        return finish and catalog:sub(start, finish - 1) or nil
    end
    local last_line = raw_json_value(
        "pocket_secretary.notebook.no_run.option.last_line")
    -- ROM 0xC5715..0xC5716 row advances live in the native page layout.
    check(last_line == "     Get a job!!",
          "Current Run text keeps the third line content [C]")
    local cyberdeck_last_line = raw_json_value(
        "pocket_secretary.cyberdeck.option.look_for_deck")
    -- ROM 0xE43F1..0xE43F2 row advances are represented by native layout.
    check(cyberdeck_last_line == " Keep looking.",
          "Cyberdeck no-deck text keeps the third line content [C]")
    local dismiss_separator = raw_json_value(
        "pocket_secretary.dismiss.text.option.separator") or ""
    local encoded_slash_count = select(2, dismiss_separator:gsub("\\", ""))
    check(dismiss_separator:sub(1, 1) == "[" and encoded_slash_count == 24,
          "Dismiss separator preserves the 12 ROM backslashes at C1499 [C]")
    local underline = raw_json_value(
        "pocket_secretary.notebook.tips.option.separator") or ""
    local slash_count = select(2, underline:gsub("\\", ""))
    check(underline:sub(1, 1) == "[" and slash_count == 30,
          "Notebook separator asset encodes the 16-cell underline [C]")
end

-- The host resolves notebook save state into ordered catalog IDs; Lua owns
-- the page choices and inserted navigation rows.
do
    local records = mk({ gates = { true, false, false },
                         contact_ids = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 } })
    records:frame(P.A)
    records:frame(P.A)
    records:frame(P.DOWN)
    records:frame(P.DOWN)
    records:frame(P.A)
    check(top(records) == S.NOTEBOOK_CONTACTS and
          records.stack[4].state.visible_entry_ids[1] == 0 and
          records.stack[4].state.visible_entry_ids[7] == 6 and
          records.stack[4].state.visible_entry_ids[8] == 13,
          "Contacts receives host-projected IDs and inserts the forward row")
    for _ = 1, 7 do records:frame(P.DOWN) end
    records:frame(P.A)
    check(st(records).page == 1 and
          st(records).visible_entry_ids[1] == 7 and
          st(records).visible_entry_ids[4] == 14,
          "Contacts continuation page uses available IDs and return row")
    for _ = 1, 3 do records:frame(P.DOWN) end
    records:frame(P.A)
    check(st(records).page == 0 and
          st(records).visible_entry_ids[8] == 13,
          "Contacts return row restores the first page")
end

-- ROM 0x59092 selects Save/Load at 0x59142; 0x59172 enters the menu and
-- dispatches the chosen slot through 0x59360. This path does not test FFDF84;
-- its world-activity timer is scheduled/cleared at 0x1DBAA/0x1DBF0 [C].
section('save/load 0x59172 [C]', function()
local function sl(o) local r, l, g = mk(o); r:frame(P.A); r:frame(P.UP); r:frame(P.UP); r:frame(P.A); return r, l, g end   -- 0 -> OPTIONS (5) -> Save/Load (4)
local r9, l9, g9 = sl({ combat = true }); check(top(r9) == S.SAVE_LOAD, "an active FFDF84 world timer does not block the ROM Save/Load path [C 0x59092/0x59172/0x59360]")
r9:frame(P.A); check(top(r9) == S.SAVE_SLOT, "Save opens its slot list while FFDF84 is active [C]")
r9 = sl({ outside_area = false }); check(top(r9) == S.MESSAGE and st(r9).message == MM.SAVE_OUTSIDE_ONLY, "the existing host outside-area restriction remains")
r9:frame(P.A); check(top(r9) == S.POCKET_SECRETARY, "outside gate -> PS rebuild")
r9 = sl({ outside_area = false, combat = true }); check(st(r9).message == MM.SAVE_OUTSIDE_ONLY, "outside-area restriction still applies while the world timer is active")
r9, l9, g9 = sl({ save_status = { [0] = 1 } }); check(top(r9) == S.SAVE_LOAD and st(r9).title == "" and st(r9).labels[1] == "save_game" and st(r9).labels[2] == "load_game", "Save/Load uses its ROM text IDs without a title [C]"); local s9 = #l9.sounds
check(st(r9).layout.label_x == 96 and st(r9).layout.label_y == 80 and st(r9).layout.cursor_x == 80 and st(r9).layout.cursor_y == 80 and st(r9).layout.row_spacing == 16, "Save/Load option rows use ROM C518/C514 coordinates [C]")
r9:frame(P.UP); check(st(r9).row == 1 and #l9.sounds == s9, "2 rows, silent wrap"); r9:frame(P.UP)
r9:frame(P.B); check(top(r9) == S.SAVE_SLOT and st(r9).title == "save_game" and st(r9).labels[1] == "game_1" and st(r9).labels[2] == "game_2", "B confirms; occupied slots keep the static Game N labels [C]")
check(st(r9).layout.title_x == 88 and st(r9).layout.separator_x == 88 and st(r9).layout.label_x == 112 and st(r9).layout.cursor_x == 96 and st(r9).layout.label_y == 56, "Save Slot rows use ROM C39C/C398 coordinates [C]")
r9:frame(P.START); check(top(r9) == S.POCKET_SECRETARY and g9.saved == nil, "slot Start = abort -> PS")
r9:frame(P.UP); r9:frame(P.UP); r9:frame(P.A); r9:frame(P.A); r9:frame(P.DOWN); r9:frame(P.C)
check(g9.saved == 1 and st(r9).message == MM.GAME_SAVED, "save slot 2"); r9:frame(P.A)
check(not r9:is_open() and l9.closed, "save -> FFF0CD exits menu [C 0xF178]")
r9, l9, g9 = sl({ save_ok = false }); r9:frame(P.A); r9:frame(P.A)
check(st(r9).message == MM.GAME_SAVED and st(r9).title == "Could not write this save slot.", "write failure text"); r9:frame(P.A)
check(top(r9) == S.SAVE_SLOT, "failed save stays on the slot list")
r9, l9, g9 = sl(); r9:frame(P.DOWN); r9:frame(P.A); check(top(r9) == S.SAVE_SLOT and st(r9).title == "load_game" and st(r9).labels[1] == "game_1" and st(r9).labels[2] == "game_2", "Load Slot shows only the ROM Game N labels [C]"); r9:frame(P.A); check(g9.loaded == 0 and st(r9).message == MM.LOAD_EMPTY, "load empty")
r9:frame(P.A); check(top(r9) == S.SAVE_SLOT, "load empty returns to the slot list [srx]")
r9 = sl({ load_ok = true }); r9:frame(P.DOWN); r9:frame(P.A); r9:frame(P.A); check(st(r9).message == MM.LOAD_OK, "load ok")
r9:frame(P.START); check(not r9:is_open(), "any edge dismisses, load exits the menu")
end)
-- cyberdeck 0x1822C [C]
section('cyberdeck 0x1822C [C]', function()
local CDm = require("menu.screens.cyberdeck").Cyberdeck
local function complete_pull_plug_exit(r, log, game, label)
    check(top(r) == S.PULL_PLUG and st(r).matrix_transition and
          st(r).matrix_transition.elapsed_frames == 0,
          label .. ": confirmation starts the source exit transition")
    local sound_count = #log.sounds
    for _ = 1, 9 do r:frame(P.B) end
    check(top(r) == S.PULL_PLUG and
          st(r).matrix_transition.elapsed_frames == 9 and
          #log.sounds == sound_count,
          label .. ": transition ignores input through fade VBlank 9")
    r:frame(P.B)
    check(top(r) == S.PULL_PLUG and
          st(r).matrix_transition.elapsed_frames == 10 and
          #log.sounds == sound_count + 1 and
          log.sounds[#log.sounds] == MXr.LOGOUT_SOUND,
          label .. ": sound 0x29 starts display handoff at VBlank 10")
    for _ = 11, 63 do r:frame(P.A) end
    check(top(r) == S.PULL_PLUG and
          st(r).matrix_transition.elapsed_frames == 63 and
          st(r).matrix_transition.visual.phase == "black" and
          #log.sounds == sound_count + 1,
          label .. ": held input cannot shorten the black handoff at VBlank 63")
    r:frame(0)
    check(top(r) == S.COMMAND and game.deck_out == 7 and
          #log.sounds == sound_count + 2 and
          log.sounds[sound_count + 1] == MXr.LOGOUT_SOUND and
          log.sounds[sound_count + 2] == E.MenuSound.MOVE,
          label .. ": deck leaves on source VBlank 64, then Command refresh plays 0x25 (screen=" ..
          tostring(top(r)) .. ", deck_out=" .. tostring(game.deck_out) ..
          ", sounds=" .. tostring(#log.sounds) .. ")")
end
check(select(1, CDm.cursor_xy(3, 3)) == 0xEC and select(2, CDm.cursor_xy(3, 3)) == 0x10C, "deck cursor FFD986 maths")
local rc, lc, gc = deck(); check(top(rc) == S.CYBERDECK and gc.deck_in, "deck open")
local sc = #lc.sounds; rc:frame(P.UP); rc:frame(P.LEFT); check(st(rc).row == 3 and st(rc).col == 3 and #lc.sounds == sc, "grid wrap, silent")
rc:frame(P.A); check(top(rc) == S.CYBERDECK and gc.mode == 0xFF, "plug offline ignored; A -> FFF0B7 FF")
rc:frame(P.LEFT); rc:frame(P.C); check(top(rc) == S.CYBERDECK and gc.mode == 1, "col 2 offline ignored; C -> 1")
rc:frame(P.LEFT); rc:frame(P.B); check(top(rc) == S.DECK_STORAGE and gc.mode == 0, "0xE2DFE col 1 -> storage; B -> 0")
rc:frame(P.START); rc:frame(P.LEFT); rc:frame(P.A); check(top(rc) == S.DECK_CYBERINFO, "col 0 -> CyberInfo")
rc:frame(P.START); rc:frame(P.DOWN); rc:frame(P.A); check(top(rc) == S.CYBERDECK, "row 0 unowned program -> rts")
rc:frame(P.START); check(top(rc) == S.POCKET_SECRETARY and gc.deck_out == 7, "Start -> leave, PS rebuild")
rc, lc, gc = deck({ online = true }); rc:frame(P.UP); rc:frame(P.LEFT); rc:frame(P.A); check(top(rc) == S.PULL_PLUG and not st(rc).yes, "plug prompt default No")
rc:frame(P.A); check(top(rc) == S.CYBERDECK and not gc.logout, "No -> back to grid")
rc:frame(P.A); rc:frame(P.DOWN); rc:frame(P.A)
complete_pull_plug_exit(rc, lc, gc, "Yes -> logout [C 0x185CE]")
rc, lc, gc = deck({ online = true, ic = 8, combat = true, rolls = { 0 } }); rc:frame(P.UP); rc:frame(P.LEFT); rc:frame(P.A); rc:frame(P.UP); rc:frame(P.A)
check(gc.party[0].physical == 7 and top(rc) == S.CYBERDECK and lc.sounds[#lc.sounds] == E.MenuSound.DAMAGE, "Black IC fail: -TN/2, alive -> grid")
rc, lc, gc = deck({ online = true, ic = 8, combat = true, rolls = { 1, 1 }, leader = { stun = 2 } }); rc:frame(P.UP); rc:frame(P.LEFT); rc:frame(P.A); rc:frame(P.UP); rc:frame(P.C)
check(gc.rolls == 2 and gc.party[0].physical == 10 and gc.party[0].stun == 2 and top(rc) == S.PULL_PLUG,
    "Black IC resisted: successful Body roll avoids damage and still logs out")
complete_pull_plug_exit(rc, lc, gc, "Black IC resisted")
rc, lc, gc = deck({ online = true, ic = 8, combat = true, rolls = { 1, 0 }, leader = { stun = 2 } }); rc:frame(P.UP); rc:frame(P.LEFT); rc:frame(P.A); rc:frame(P.UP); rc:frame(P.B)
check(gc.party[0].stun == 1 and top(rc) == S.PULL_PLUG and lc.sounds[#lc.sounds] == E.MenuSound.DAMAGE,
    "Body fail: stun -3, clamp to 1, then begin logout")
complete_pull_plug_exit(rc, lc, gc, "Body fail")
rc, lc, gc = deck({ online = true, ic = 8, combat = true, rolls = { 0 }, leader = { physical = 2 } }); rc:frame(P.UP); rc:frame(P.LEFT); rc:frame(P.A); rc:frame(P.UP); rc:frame(P.C)
check(gc.party[0].physical == 0 and top(rc) == S.PULL_PLUG and lc.sounds[#lc.sounds] == E.MenuSound.DAMAGE,
    "Black IC kills -> begin logout")
complete_pull_plug_exit(rc, lc, gc, "Black IC kills")

end)
-- debug menu (hidden row 5, docs/12) [C]
section('debug menu (hidden row 5, docs/12) [C', function()
local rd, ld, gd = mk({ extra = true, party = { [0] = runner({ karma = 250, downed = true, character_class = E.RunnerClass.MAGE }), [1] = runner({ karma = 1 }) } })
rd:frame(P.A); rd:frame(P.UP); rd:frame(P.A); check(top(rd) == S.DEBUG_MENU, "row 5 -> debug menu")
rd:frame(P.UP); check(st(rd).row == 7, "debug cursor wraps to 7")
rd:frame(P.DOWN); rd:frame(P.A); check(gd.nuyen == 0x3D090 and gd.unlock == false and top(rd) == S.POCKET_SECRETARY, "Nuyen = 250000, FFF101 cleared")
rd:frame(P.UP); rd:frame(P.A); for _ = 1, 5 do rd:frame(P.DOWN) end; rd:frame(P.A)
check(gd.party[0].karma == 4 and gd.party[1].karma == 11, "+10 karma wraps byte [C +0x8D]")
rd:frame(P.UP); rd:frame(P.A); for _ = 1, 6 do rd:frame(P.DOWN) end; rd:frame(P.A)
check(gd.debug_contacts == true,
      "Debug Contacts invokes the semantic host seed [C ROM 0x59C48]")
rd:frame(P.UP); rd:frame(P.A); for _ = 1, 4 do rd:frame(P.DOWN) end; rd:frame(P.A)
check(gd.party[0].runner_facts.lifecycle.active and
      not gd.party[0].runner_facts.lifecycle.downed and
      not gd.party[0].runner_facts.lifecycle.dead and
      gd.party[0].physical == 10, "heal all clears downed/dead facts")
rd:frame(P.UP); rd:frame(P.A); rd:frame(P.DOWN); rd:frame(P.A); check(#gd.spells == 14 and gd.spells[1].id == "barrier" and gd.spells[14].id == "flame_dart" and gd.spells[1].force_limit == 4, "spells 13..0 force 4 [C 0x59B34]")
rd:frame(P.UP); rd:frame(P.A); for _ = 1, 3 do rd:frame(P.DOWN) end; rd:frame(P.A); check(top(rd) == S.DEBUG_PICK_SYSTEM, "pick system")
rd:frame(P.UP); check(st(rd).system == 0, "pick clamp lo"); for _ = 1, 30 do rd:frame(P.DOWN) end; check(st(rd).system == 0x18, "pick clamp hi")
-- 0x59B10 writes FFFBBC and jumps to 0xE47A; its 20-VBlank entry opens 0x181F8.
rd:frame(P.A); check(ld.sounds[#ld.sounds] == E.MenuSound.JACK_IN and top(rd) == S.MATRIX_ENTRY, "pick system -> shared Matrix entry [C 0x59B10]")
for _ = 1, 20 do rd:frame(0) end; check(top(rd) == S.MATRIX_ENTRY, "still waiting at frame 20 (0xC24 d5=0x14 -> 21 VBlanks)")
rd:frame(0); check(top(rd) == S.CYBERDECK and st(rd).system_id == 0x18 and st(rd).matrix_session,
    "frame 21 -> 0x181F8 Matrix deck loop for system 0x18 [C] (screen=" .. tostring(top(rd)) ..
    ", system=" .. tostring(st(rd).system_id) .. ", session=" .. tostring(st(rd).matrix_session) ..
    ", wait=" .. tostring(st(rd).wait_frames) .. ", jack=" .. tostring(gd.jack) .. ")")
rd:frame(P.START); check(top(rd) == S.MATRIX_NODE_ACTION and
    st(rd).system_id == 0x18 and
    st(rd).matrix_state and st(rd).matrix_state.system_id == 0x18,
    "first deck exit -> live world-mode node route; retain Lua Matrix state")
require("menu.matrix_session").finish(nil)   -- the session is module-wide; do not leak it into later sections
end)
-- automatic-use item: message only, no effect [C 0x121C0]
section('automatic-use item: message only, no', function()
local ra = mk({ leader = { equipment = {
    equipment_item("flame_dart_focus", 0, 0),
} } }); page(ra, E.CommandSection.INVENTORY_LEFT); ra:frame(P.A); ra:frame(P.A)
check(top(ra) == S.MESSAGE and st(ra).message == MM.AUTOMATIC_USE and ra.stack[1].state and true, "auto-use message")
ra:frame(P.B); check(top(ra) == S.COMMAND, "auto-use returns")
end)
-- magic value maths (rules/magic.lua) [C ROM 0x55F02/0x55F20/0x10660/0x1047E]
section('magic value maths (rules/magic.lua) [C ROM 0x55F02/0x55ED6/0x1055E/0x10660/0x1047E]', function()
local mage = runner({ character_class = E.RunnerClass.MAGE, magic = 6, posture = 2 }); mage.skills.sorcery = 5; mage.attributes.willpower = 4; mage.attributes.body = 3
mage.equipment = { equipment_item(MR.ITEM.POWER_FOCUS, 0, 3,
                                   { sorcery_bonus = 3 }) }
check(MR.item18_skill(mage) == 8, "0x55F02: sorcery + first power focus phase")
mage.equipment[#mage.equipment + 1] = equipment_item(
    MR.ITEM.POWER_FOCUS, 1, 3, { sorcery_bonus = 9 })
check(MR.item18_skill(mage) == 8, "power focus scan ignores the totem position")
mage.equipment[#mage.equipment] = nil
local a, b = MR.split(8, 2); check(a == 4 and b == 4, "posture 2 -> 50%"); a = MR.split(7, 1); check(a == 1, "7*25//100 = 1")
local cp = runner(); cp.attributes.quickness = 3; cp.attributes.intelligence = 2; cp.attributes.willpower = 4
check(MR.combat_pool(cp) == 4, "0x55ED6: (Q+I+W)>>1"); cp.equipment[1] = equipment_item(MR.ITEM.COMBAT_SENSE, 0, 0, { command_bonus = 2 })
check(MR.combat_pool(cp) == 6, "+ Combat Sense bonus")
local tbl = {}
for index = 1, 12 do tbl[index] = sp(SpellIds[index], 6) end
check(MR.success_value(mage, tbl, 0, 0, 3) == 4 + 3, "success = min(posture remainder, magic) + force")
mage.equipment[#mage.equipment + 1] = equipment_item(MR.ITEM.GATOR, 1, 3); check(MR.success_value(mage, tbl, 0, 0, 3) == 9, "Gator +2 on Flame Dart")
check(MR.success_value(mage, tbl, 1, 5, 3) == 7, "metric list row*6+column selects Heal Wounds")
mage.equipment[#mage.equipment] = equipment_item(MR.ITEM.RAT, 1, 3)
mage.equipment[#mage.equipment + 1] = equipment_item(
    MR.ITEM.SPELL_FOCUS.flame_dart, 0, 1, { spell_action_bonus = 2 })
check(MR.success_value(mage, tbl, 0, 0, 3) == 4 + 3 + 2 - 1, "Flame Dart focus +2, Rat -1")
-- effect: tn = ceil(f/2) + diff (min 2); pct = (7-tn)*20 (10 at tn>=7); rolls = posture remainder + Willpower
check(MR.effect_value(mage, { difficulty_modifier = 3, base_effect = 6 }, 6) == 5, "effect: tn 6 -> 8*20 = 1.6 -> 2 -> //2 = 1")
check(MR.effect_value(mage, { difficulty_modifier = 0, base_effect = 1 }, 1) == -3, "effect: tn floor 2 -> 8*100 -> 8 -> //2 = 4")
check(MR.effect_value(mage, { difficulty_modifier = 4, base_effect = 5 }, 8) == 5, "effect: tn>=7 -> 10% -> 0.8 -> 1 -> //2 = 0")
check(MR.bar_row(0) == 0 and MR.bar_row(5) == 4, "bar row")
local df = MR.defense({ [0] = mage, [1] = runner() }, { [0] = true, [1] = true }, mage)
check(df.pool == 2 and df.physical == 5 and df.mana == 6, "defense pool 8//4 = 2, non-casters skipped")
local m7 = runner({ character_class = E.RunnerClass.SHAMAN }); m7.skills.sorcery = 7
check(MR.defense({ [0] = m7 }, { [0] = true }, m7).pool == 2, "7/4 rem 3 -> +1")
local pv = MR.presentation(mage, { [0] = mage }, { [0] = true }, tbl, tbl[3], 0, 2, 4)
check(pv.table_entry_index == 2 and pv.spell_id == "hellblast" and pv.maximum_force == 6 and pv.force == 4, "presentation view fields")
check(MR.can_cast(runner({ stun = 1 })) == false and MR.can_cast(runner()), "stun 1 cannot cast")
end)
-- species max table equals ROM 0xC22A6 [C]
section('species max table equals ROM 0xC22A6', function()
do local d = ROM; if d then
    local races = { E.RunnerRace.HUMAN, E.RunnerRace.ELF, E.RunnerRace.DWARF,
                    E.RunnerRace.ORC, E.RunnerRace.TROLL }
    local fields = { "body", "quickness", "strength", "charisma", "intelligence", "willpower" }
    local ok = true; for sp = 0, 4 do for i = 1, 6 do if AT.MAX[races[sp + 1]][fields[i]] ~= d:byte(0xC22A6 + sp * 6 + i) then ok = false end end end
    check(ok, "species max table == ROM 0xC22A6")
    local items = require("data.items").by_id
    local order = require("data.spells").catalog_order
    local totem_ids = { "rat_totem", "gator_totem", "bear_totem" }
    local totem_codes = { 0x29, 0x2A, 0x2B }
    local okc, okt = true, true
    for index, spell_id in ipairs(order) do
        local category = d:byte(0xC8AE0 + index)
        if category >= 128 then category = category - 256 end
        for totem_index, item_id in ipairs(totem_ids) do
            local item = items[item_id]
            local modifier = item.totem_spell_modifiers[spell_id]
            local expected
            if category >= 0 then
                local offset = 0xD4540 + (totem_codes[totem_index] - 1) * 0x30 + 0x22 + category * 2
                expected = d:byte(offset + 1) * 256 + d:byte(offset + 2)
                if expected >= 0x8000 then expected = expected - 0x10000 end
            end
            if modifier ~= expected then okt = false end
        end
    end
    check(okt, "named totem modifiers match their spell and item rows")
end end
end)
-- deck rules + sub-screens (0x19238, 0xE2DFE) [C]
section('deck rules + sub-screens (0x19238, 0x', function()
local DR = require("menu.rules.deck")
do local d = ROM; if d then local ok = true
    for i = 0, 11 do if DR.FOOTPRINT[i] ~= d:byte(0xE2DF2 + i + 1) then ok = false end end; check(ok, "footprints == ROM 0xE2DF2") end end
check(DR.size(1, 3) == 36 and DR.load_steps(36, 5) == 6 and DR.load_steps(10, 5) == 2 and DR.load_steps(11, 5) == 3, "size r^2*fp, load ceil clamp 6")
local no_run = DR.run_info(nil)
local inactive_run = DR.run_info({ status = E.MatrixRunStatus.INACTIVE })
local completed_run = DR.run_info({ status = E.MatrixRunStatus.COMPLETED })
local cpu_run = DR.run_info({ status = E.MatrixRunStatus.ACTIVE,
    objective = { node = "cpu" } })
local file_run = DR.run_info({ status = E.MatrixRunStatus.ACTIVE,
    objective = { node = "file", action = E.MatrixRunAction.UPLOAD_FILE,
                 file_class = "account" } })
check(no_run.status == "none" and inactive_run.status == "none" and
      completed_run.status == "complete" and cpu_run.status == "active" and
      cpu_run.action == E.MatrixRunAction.CRASH_SYSTEM and
      file_run.status == "active" and file_run.node == "file" and
      file_run.action == E.MatrixRunAction.UPLOAD_FILE and
      file_run.file_class == "account", "run info 0xE44C8 semantic states")
local function deckp(o, col, row) local r, l, g = deck(o); for _ = 1, col do r:frame(P.RIGHT) end; for _ = 1, row do r:frame(P.DOWN) end; r:frame(P.A); return r, l, g end
local function rec(rt, act) local R0 = { memory = 40, storage = 500, load_io = 3, ratings = zeros(12), active = act or { [0] = -1, -1, -1, -1, -1 }, files = {} }
    for k = 0, 4 do R0.files[k] = { id = -1, size = 0 } end; for p, v in pairs(rt) do R0.ratings[p] = v end; return R0 end
local rp, lp, gp = deckp({ rec = rec({ [5] = 2 }) }, 1, 1)
check(gp.rec.active[0] == 5 and gp.dslots[0].timer == 60 and gp.dslots[0].status == 0 and top(rp) == S.CYBERDECK, "load p5 r2: 16 Mp, ceil(16/3)=6 -> timer 60")
rp:frame(P.DOWN)
rp:frame(P.DOWN)
rp:frame(P.LEFT)
rp:frame(P.A)
check(top(rp) == S.DECK_CYBERINFO,
      "offline deck opens CyberInfo while a program remains pending")
for _ = 1, 100 do rp:frame(0) end
-- Direct Pocket Secretary deck entry returns from 0x1822C to the field at
-- 0x18150; it does not run 0x1ADE6/0x1AF64, the caller of loader 0x19788.
check(gp.rec.active[0] == 5 and gp.dslots[0].status == 0,
      "offline Pocket Secretary leaves the program pending until the Matrix world service [C 0x18150, 0x1822C, 0x19788]")
local load_state, load_slots = {}, deck_slots()
load_slots[0].status, load_slots[0].timer = 0, 60
local advance_program_loading = require("menu.matrix_session").advance_program_loading
for _ = 1, 60 do advance_program_loading(load_state, load_slots) end
-- ROM 0x18694 seeds FFDD48 from FFF0F2; 0x19788 decrements before
-- incrementing FFF0ED, so a 60-frame delay advances on service 61 [C].
check(load_slots[0].status == 0 and
      load_state.program_loading.progress_delay == 0,
      "Matrix program holds its first six-step phase for all 60 source frames [C 0x18694, 0x19788]")
local first_load_phase = advance_program_loading(load_state, load_slots)
check(first_load_phase and load_slots[0].status == 1 and
      load_state.program_loading.progress_delay == 60,
      "Matrix program advances on countdown underflow and reloads its ROM delay [C 0x19788]")
rp, lp, gp = deckp({ rec = rec({ [5] = 4 }) }, 1, 1); check(st(rp).text == "No available memory!" and gp.rec.active[0] == -1, "64 Mp > 40 -> no memory")
rp, lp, gp = deckp({ rec = rec({ [5] = 1 }, { [0] = 1, 2, 3, 4, 6 }) }, 1, 1); check(st(rp).text == "No available slots!", "no free slot")
rp, lp, gp = deckp({ rec = rec({ [5] = 1 }, { [0] = -1, -1, 5, -1, -1 }) }, 1, 1)
check(top(rp) == S.DECK_PROGRAM and st(rp).choice == 1, "loaded -> erase prompt, default No"); rp:frame(P.A); check(gp.rec.active[2] == 5, "No keeps it")
rp:frame(P.A); rp:frame(P.UP); rp:frame(P.C); check(gp.rec.active[2] == -1 and gp.dslots[2].status == 6 and gp.unloaded == 5, "Yes erases, status 6, effect clear")
local fr = rec({}); fr.files[1] = { id = 2, size = 9 }; fr.files[3] = { id = 0, size = 4 }
check(DR.free_storage(fr) == 487 and DR.next_file(fr, 4) == 3 and DR.next_file(fr, 2) == 1 and DR.next_file(fr, 0) == 3, "storage free + circular cursor")
local full_storage = rec({}); full_storage.storage = 20
full_storage.files[0] = { id = 45, size = 20 }
check(DR.free_storage(full_storage) == 0 and
      not DR.storage_fits_file(full_storage, 20) and
      DR.storage_fits_file(full_storage, 0),
      "storage file check uses the ROM signed word subtraction")
local rs, ls, gs = deck({ rec = fr }); rs:frame(P.UP); rs:frame(P.RIGHT); rs:frame(P.A); check(top(rs) == S.DECK_STORAGE, "storage")
rs:frame(P.B); check(top(rs) == S.DECK_STORAGE, "storage: B ignored (A only)")
rs:frame(P.A)
check(top(rs) == S.DECK_STORAGE and st(rs).phase == "view" and
      st(rs).storage_file_names[1] == DR.FILE_NAMES[0] and
      st(rs).storage_file_names[2] == DR.FILE_NAMES[2] and
      st(rs).storage_file_sizes[1] == 4 and
      st(rs).storage_file_sizes[2] == 9,
      "View renders reverse file records with sizes")
rs:frame(P.B)
check(top(rs) == S.DECK_STORAGE and st(rs).phase == "menu" and
      gs.mode == E.MatrixDeckMode.BALANCED,
      "View returns its next B edge to the Cyberdeck grid, which reopens Storage [C 0x18F5E, 0x18610, 0x18326]")
rs:frame(P.START)
check(top(rs) == S.CYBERDECK, "Storage root Start returns to deck")
rs:frame(P.A); rs:frame(P.DOWN); rs:frame(P.A)
check(top(rs) == S.DECK_STORAGE and st(rs).phase == "erase" and
      st(rs).file == 3 and st(rs).choice == 0 and
      st(rs).storage_erase_name == DR.FILE_NAMES[0] and
      st(rs).storage_erase_size == 4,
      "Erase starts at highest occupied slot with Yes default")
rs:frame(P.DOWN); rs:frame(P.A)
check(st(rs).file == 1 and st(rs).choice == 0 and
      st(rs).storage_erase_name == DR.FILE_NAMES[2] and
      st(rs).storage_erase_size == 9 and fr.files[3].id == 0,
      "No advances to the next occupied file without deleting")
rs:frame(P.START)
check(top(rs) == S.DECK_STORAGE and st(rs).phase == "view" and
      #st(rs).storage_file_names == 2,
      "Erase Start opens the file list")
rs:frame(P.A); rs:frame(P.DOWN); rs:frame(P.A); rs:frame(P.A)
check(fr.files[3].id == -1 and fr.files[3].size == 0 and
      top(rs) == S.DECK_STORAGE and st(rs).phase == "view" and
      #st(rs).storage_file_names == 1 and
      st(rs).storage_file_names[1] == DR.FILE_NAMES[2] and
      st(rs).storage_file_sizes[1] == 9,
      "Yes erases the selected record and shows remaining files")
rs:frame(P.START)
-- 0x18F5E is a renderer that RTS to the 0x18610 caller; its next controller
-- edge is consumed by the grid loop at 0x18326. Exercise every combination
-- of the eight source edge bits from the retained list presentation.
local storage_view_actions = {
    P.UP, P.DOWN, P.LEFT, P.RIGHT, P.B, P.C, P.A, P.START,
}
local function storage_view_events(mask)
    local events = 0
    for bit = 0, 7 do
        if mask & (1 << bit) ~= 0 then
            events = events | storage_view_actions[bit + 1]
        end
    end
    return events
end
local storage_view_masks_ok = true
local storage_view_mask_count = 0
for mask = 0, 255 do
    local events = storage_view_events(mask)
    local rr, _, gg = deckp({ rec = fr }, 1, 3)
    rr:frame(P.A) -- View draws the occupied-file list and returns to the caller.
    rr:frame(events)
    storage_view_mask_count = storage_view_mask_count + 1

    local has_direction = events & (P.UP | P.DOWN | P.LEFT | P.RIGHT) ~= 0
    local has_action = events & (P.A | P.B | P.C) ~= 0
    if events == 0 then
        storage_view_masks_ok = storage_view_masks_ok and
            top(rr) == S.DECK_STORAGE and st(rr).phase == "view"
    elseif has_direction then
        local expected_col, expected_row, _ = require("menu.rules.matrix").step_deck_cursor(
            1, 3, events & P.UP ~= 0, events & P.DOWN ~= 0,
            events & P.LEFT ~= 0, events & P.RIGHT ~= 0)
        storage_view_masks_ok = storage_view_masks_ok and
            top(rr) == S.CYBERDECK and st(rr).col == expected_col and
            st(rr).row == expected_row
    elseif has_action then
        local expected_mode = events & P.A ~= 0 and E.MatrixDeckMode.ATTACK or
            events & P.B ~= 0 and E.MatrixDeckMode.BALANCED or
            E.MatrixDeckMode.DEFENSE
        storage_view_masks_ok = storage_view_masks_ok and
            top(rr) == S.DECK_STORAGE and st(rr).phase == "menu" and
            gg.mode == expected_mode
    else
        storage_view_masks_ok = storage_view_masks_ok and
            top(rr) == S.POCKET_SECRETARY
    end
end
check(storage_view_masks_ok and storage_view_mask_count == 256,
      "Storage View forwards all 256 edge masks to the ROM-priority Cyberdeck loop [C 0x18610-0x18618, 0x18326-0x1841A, 0x18630-0x18660]")
local function storage_record()
    local record = rec({})
    record.files[1] = { id = 2, size = 9 }
    record.files[3] = { id = 0, size = 4 }
    return record
end
local storage_menu_masks_ok = true
local storage_menu_mask_count = 0
for selected_row = 0, 1 do
    for mask = 0, 255 do
        local events = storage_view_events(mask)
        local rr = deckp({ rec = storage_record() }, 1, 3)
        if selected_row == 1 then rr:frame(P.DOWN) end
        rr:frame(events)
        storage_menu_mask_count = storage_menu_mask_count + 1
        local has_direction = events & (P.UP | P.DOWN) ~= 0
        if has_direction then
            storage_menu_masks_ok = storage_menu_masks_ok and
                top(rr) == S.DECK_STORAGE and st(rr).phase == "menu" and
                st(rr).row == 1 - selected_row
        elseif events & P.A ~= 0 then
            local expected_phase = selected_row == 0 and "view" or "erase"
            storage_menu_masks_ok = storage_menu_masks_ok and
                top(rr) == S.DECK_STORAGE and
                st(rr).phase == expected_phase and
                (selected_row == 0 or
                 (st(rr).file == 3 and st(rr).choice == 0))
        elseif events & P.START ~= 0 then
            storage_menu_masks_ok = storage_menu_masks_ok and
                top(rr) == S.CYBERDECK
        else
            storage_menu_masks_ok = storage_menu_masks_ok and
                top(rr) == S.DECK_STORAGE and st(rr).phase == "menu" and
                st(rr).row == selected_row
        end
    end
end
check(storage_menu_masks_ok and storage_menu_mask_count == 512,
      "Storage root rows honor direction/A/Start priority across 512 edge masks [C 0x18D82-0x19016]")
local storage_erase_masks_ok = true
local storage_erase_mask_count = 0
for selected_choice = 0, 1 do
    for mask = 0, 255 do
        local events = storage_view_events(mask)
        local record = storage_record()
        local rr = deckp({ rec = record }, 1, 3)
        rr:frame(P.DOWN)
        rr:frame(P.A) -- Enter Erase; ROM 0x18E98 defaults the cursor to Yes.
        if selected_choice == 1 then rr:frame(P.DOWN) end
        rr:frame(events)
        storage_erase_mask_count = storage_erase_mask_count + 1
        local has_direction = events & (P.UP | P.DOWN) ~= 0
        if has_direction then
            storage_erase_masks_ok = storage_erase_masks_ok and
                top(rr) == S.DECK_STORAGE and st(rr).phase == "erase" and
                st(rr).file == 3 and st(rr).choice == 1 - selected_choice and
                record.files[3].id == 0
        elseif events & P.A ~= 0 and selected_choice == 0 then
            storage_erase_masks_ok = storage_erase_masks_ok and
                top(rr) == S.DECK_STORAGE and st(rr).phase == "view" and
                record.files[3].id == -1 and record.files[1].id == 2 and
                #st(rr).storage_file_names == 1 and
                st(rr).storage_file_names[1] == DR.FILE_NAMES[2]
        elseif events & P.A ~= 0 then
            storage_erase_masks_ok = storage_erase_masks_ok and
                top(rr) == S.DECK_STORAGE and st(rr).phase == "erase" and
                st(rr).file == 1 and st(rr).choice == 0 and
                record.files[3].id == 0
        elseif events & P.START ~= 0 then
            storage_erase_masks_ok = storage_erase_masks_ok and
                top(rr) == S.DECK_STORAGE and st(rr).phase == "view" and
                #st(rr).storage_file_names == 2
        else
            storage_erase_masks_ok = storage_erase_masks_ok and
                top(rr) == S.DECK_STORAGE and st(rr).phase == "erase" and
                st(rr).file == 3 and
                st(rr).choice == selected_choice and record.files[3].id == 0
        end
    end
end
check(storage_erase_masks_ok and storage_erase_mask_count == 512,
      "Storage erase Yes/No states honor direction/A/Start priority across 512 edge masks [C 0x18EBA-0x18F5E]")
local storage_slot_patterns_ok = true
for occupied_mask = 0, 31 do
    local expected_slots = {}
    for slot = 0, 4 do
        if occupied_mask & (1 << slot) ~= 0 then
            expected_slots[#expected_slots + 1] = slot
        end
    end
    table.sort(expected_slots, function(a, b) return a > b end)
    local function patterned_record()
        local record = rec({})
        for slot = 0, 4 do
            if occupied_mask & (1 << slot) ~= 0 then
                record.files[slot] = { id = slot, size = slot + 5 }
            end
        end
        return record
    end

    local view_route = deckp({ rec = patterned_record() }, 1, 3)
    view_route:frame(P.A)
    if #expected_slots == 0 then
        storage_slot_patterns_ok = storage_slot_patterns_ok and
            top(view_route) == S.CYBERDECK and
            st(view_route).storage_empty_message_lines[1] == "No datafiles" and
            st(view_route).storage_empty_message_lines[2] == " in storage"
    else
        local expected_names, expected_sizes = {}, {}
        for _, slot in ipairs(expected_slots) do
            expected_names[#expected_names + 1] = DR.FILE_NAMES[slot]
            expected_sizes[#expected_sizes + 1] = slot + 5
        end
        storage_slot_patterns_ok = storage_slot_patterns_ok and
            top(view_route) == S.DECK_STORAGE and st(view_route).phase == "view" and
            #st(view_route).storage_file_names == #expected_slots
        for index = 1, #expected_slots do
            storage_slot_patterns_ok = storage_slot_patterns_ok and
                st(view_route).storage_file_names[index] == expected_names[index] and
                st(view_route).storage_file_sizes[index] == expected_sizes[index]
        end
    end

    local erase_record = patterned_record()
    local erase_route = deckp({ rec = erase_record }, 1, 3)
    erase_route:frame(P.DOWN)
    erase_route:frame(P.A)
    if #expected_slots == 0 then
        storage_slot_patterns_ok = storage_slot_patterns_ok and
            top(erase_route) == S.CYBERDECK and
            st(erase_route).storage_empty_message_lines[1] == "No datafiles"
    else
        local current_index = 1
        storage_slot_patterns_ok = storage_slot_patterns_ok and
            top(erase_route) == S.DECK_STORAGE and
            st(erase_route).phase == "erase" and
            st(erase_route).file == expected_slots[current_index]
        for _ = 1, #expected_slots do
            erase_route:frame(P.DOWN) -- No.
            erase_route:frame(P.A)
            current_index = (current_index % #expected_slots) + 1
            storage_slot_patterns_ok = storage_slot_patterns_ok and
                top(erase_route) == S.DECK_STORAGE and
                st(erase_route).phase == "erase" and
                st(erase_route).file == expected_slots[current_index] and
                st(erase_route).choice == 0
        end
        for _, slot in ipairs(expected_slots) do
            storage_slot_patterns_ok = storage_slot_patterns_ok and
                erase_record.files[slot].id == slot
        end
    end
end
check(storage_slot_patterns_ok,
      "Storage View and No-cycle cover every five-slot occupancy pattern [C 0x18F5E, 0x18DE0-0x18E4E]")
local empty_record = rec({})
local re = deck({ rec = empty_record })
re:frame(P.UP); re:frame(P.RIGHT); re:frame(P.A); re:frame(P.A)
check(top(re) == S.CYBERDECK and
      st(re).storage_empty_message_lines[1] == "No datafiles" and
      st(re).storage_empty_message_lines[2] == " in storage",
      "Empty storage returns the ROM message lines to the parent deck")
local ri, li, gi = deck({ run = 0 }); ri:frame(P.UP); ri:frame(P.A); ri:frame(P.DOWN); ri:frame(P.A); check(st(ri).matrix_run_info.kind == "no_run" and st(ri).matrix_run_info.message == "You are not on|a matrix run!!", "run info: not on a run keeps the ROM row break")
local rm, lm, gm = deck({ online = true, prev = 4 }); rm:frame(P.UP); rm:frame(P.LEFT); rm:frame(P.LEFT); rm:frame(P.A); check(top(rm) == S.DECK_MAP, "online col 2 -> map/retreat")
rm:frame(P.A); rm:frame(P.B); check(top(rm) == S.DECK_MAP and st(rm).phase == "map", "map waits for Start only"); rm:frame(P.START); check(top(rm) == S.CYBERDECK, "map -> back to grid")
rm:frame(P.A); rm:frame(P.DOWN); rm:frame(P.A); rm:frame(P.C); check(gm.retreated and top(rm) == S.POCKET_SECRETARY, "retreat: swap nodes, FFF0AD exits deck")
rm = deck({ online = true, combat = true }); rm:frame(P.UP); rm:frame(P.LEFT); rm:frame(P.LEFT); rm:frame(P.A); rm:frame(P.DOWN); rm:frame(P.A)
check(st(rm).message == MM.RETREAT_COMBAT, "retreat in combat"); rm:frame(P.A); check(top(rm) == S.CYBERDECK, "-> grid")
rm = deck({ online = true }); rm:frame(P.UP); rm:frame(P.LEFT); rm:frame(P.LEFT); rm:frame(P.A); rm:frame(P.DOWN); rm:frame(P.A)
check(top(rm) == S.CYBERDECK and st(rm).text == "Retreat is not possible from this node!", "no previous node: text, no wait")
end)
-- matrix + save rules (2026-10-15) [C]
-- (save rules were parked with menu/rules/save.lua: srx uses host JSON saves)
section('matrix rules (2026-10-15) [C]', function()
do local d = ROM; if d then local ok = true
    for c = 0, 26 do if MXr.IC_TABLE[c][1] ~= d:byte(0xE31A7 + 2 * c + 1) or MXr.IC_TABLE[c][2] ~= d:byte(0xE31A7 + 2 * c + 2) then ok = false end end
    check(ok, "IC table == ROM 0xE31A7")
    local effect_records_ok = true
    for mode = 0, 8 do
        local record = string.unpack(">I4", d, 0x1A9CE + mode * 4 + 1)
        local definition = MatrixWorldEffectModes[mode]
        if not definition or definition.cadence ~= d:byte(record + 1) or
           definition.phase_count ~= d:byte(record + 2) then
            effect_records_ok = false
        end
    end
    check(effect_records_ok and
          MatrixWorldEffectModes.default.cadence == d:byte(0x1AA10 + 1) and
          MatrixWorldEffectModes.default.phase_count == d:byte(0x1AA10 + 2),
          "Matrix traversal effect cadence and phase counts == ROM records")
    local reaction_deltas_ok = true
    for reaction = 0, 22 do
        local source_delta = string.unpack(">i2", d,
            0x1A50E + reaction * 2 + 1)
        if MatrixWorldEffectModes.reaction_deltas[reaction] ~= source_delta then
            reaction_deltas_ok = false
        end
    end
    check(reaction_deltas_ok,
          "Matrix world-effect reaction reads match ROM 0x1A50E, including source overreads")
    local function rs(a, set) local ok2 = true; for i = 0, 6 do if not set[d:byte(a + i + 1)] then ok2 = false end end; return ok2 end
    check(rs(0x15FC9A, MXr.CONNECT_LEFT) and rs(0x15FCA1, MXr.CONNECT_RIGHT) and rs(0x15FCA8, MXr.CONNECT_UP) and rs(0x15FCAF, MXr.CONNECT_DOWN), "connector sets == ROM") end end
local nd = { ic_condition = 10, ic_code = 13, ic_rating = 4, ic_rating2 = 7 }
check(MXr.ic_type(nd, MXr.NONE, false, true) == 0 and MXr.ic_type(nd, MXr.ACTIVE, false, true) == 8, "two-layer IC: Access then Black at active alert")
check(MXr.ic_type(nd, MXr.NONE, false, false) == MXr.UNSEEN and MXr.ic_type(nd, MXr.NONE, true, false) == 0, "unseen unless FFDF84 < 0")
check(MXr.ic_type({ ic_condition = 0, ic_code = 1 }, 0, true, true) == 0x45 and MXr.ic_type({ ic_condition = 5, ic_code = 0xFF }, 0, true, true) == 0x45, "0x45 = no live IC")
check(MXr.ic_type({ ic_condition = 5, ic_code = 26 }, MXr.ACTIVE, true, false) == 8 and MXr.ic_type({ ic_condition = 5, ic_code = -1 }, MXr.ACTIVE, true, true) == 0x45, "upper ROM IC code and signed no-IC sentinel")
check(MXr.ic_rating(nd, MXr.NONE) == 4 and MXr.ic_rating(nd, MXr.PASSIVE) == 5 and MXr.ic_rating(nd, MXr.ACTIVE) == 9, "IC rating + alert bonus, layer 2")
local a, ov = MXr.raise_alert(MXr.ACTIVE, 1, true); local a2 = MXr.raise_alert(MXr.NONE, -1, false)
check(a == 1 and ov and a2 == -1 and MXr.raise_alert(-1, 1, true) == 0, "alert clamp + overload")
local mp = {}
for y = 0, MXr.H - 1 do
    mp[y] = {}
    for x = 0, MXr.W - 1 do mp[y][x] = 0 end
end
mp[1][2] = 12
mp[1][3] = 3
mp[2][2] = 13
mp[3][2] = 5
local kn = MXr.reveal(mp, {}, 1, 1)
check(kn[1][1].revealed and kn[1][2].revealed and kn[1][3].revealed and
      kn[2][2].revealed and kn[3][2].revealed and
      not (kn[2] and kn[2][1]),
      "map reveal flood follows coordinate connectors")
local act, run = { [0] = 1, 5, -1, 1, -1 }, { [0] = 6, 6, 0, 6, 0 }
check(MXr.cycle_slot(0, -1, act, run) == 4 and run[0] == 1, "slot cycle wraps, resets state>=6")
check(MXr.cycle_slot(1, 1, act, run) == 2 and run[1] == 6, "persistent program 5 keeps state")
check(MXr.matrix_delay(3, 2) == 9 and MXr.LOGOUT_FRAMES == 54, "delay + logout frames")
local logout = MXr.new_exit_transition(true)
local logout_sound = false
for frame = 1, 10 do
    local sound = MXr.advance_exit_transition(logout)
    if sound then logout_sound = true end
end
check(logout_sound and logout.visual.phase == "cross" and
      logout.fade_step == 5,
      "logout begins the full cross and sound after the ten-VBlank fade")
for _ = 1, 14 do MXr.advance_exit_transition(logout) end
check(logout.elapsed_frames == 24 and logout.visual.phase == "cross" and
      logout.visual.horizontal_left == 112 and
      logout.visual.horizontal_right == 216 and
      logout.visual.vertical_top == 112 and
      logout.visual.vertical_bottom == 120,
      "logout sweeps both axes into the 8-pixel center tile after 14 ticks")
for _ = 1, 6 do MXr.advance_exit_transition(logout) end
check(logout.elapsed_frames == 30 and logout.visual.phase == "dot",
      "logout switches to the five-pixel center pattern after the 6-tick settle")
for _ = 1, 11 do MXr.advance_exit_transition(logout) end
check(logout.elapsed_frames == 41 and logout.visual.phase == "sparkle",
      "logout displays the ROM sparkle after its 11-VBlank dot hold")
for _ = 1, 6 do MXr.advance_exit_transition(logout) end
check(logout.elapsed_frames == 47 and logout.visual.phase == "dot",
      "logout restores the center dot after the 6-VBlank sparkle")
for _ = 1, 6 do MXr.advance_exit_transition(logout) end
check(logout.elapsed_frames == 53 and logout.visual.phase == "black",
      "logout clears the center mark after the second 6-VBlank hold")
for _ = 1, 10 do MXr.advance_exit_transition(logout) end
local _, logout_complete = MXr.advance_exit_transition(logout)
check(logout_complete and logout.elapsed_frames == 64,
      "logout returns after its final 11-VBlank black hold")
local MatrixSession = require("menu.matrix_session")
local started, hidden_state = MatrixSession.begin(16, false)
if started then
    hidden_state.current_node = 29
    local view = MatrixSession.traversal_view(
        hidden_state, "Analyze-2", "Resisted!!")
    check(view.world_model_id == 2 and view.palette_theme == 0 and
          view.world_effect_mode == MXr.UNSEEN and
          view.world_effect_phase == 0 and
          view.action_difficulty == -1 and
          view.action_difficulty_label == "" and
          view.ice_label == " Ice Unknown  " and
          view.active_program_label == "Analyze-2" and
          view.active_program_status_label == "Resisted!!",
          "unknown Matrix node keeps its model and active deck HUD without a difficulty glyph")
    check(not MatrixSession.advance_world_effect_frame(hidden_state),
          "world effect does not advance outside the ROM entry service")
    MatrixSession.begin_world_entry(hidden_state)
    for _ = 1, 61 do MatrixSession.advance_world_entry(hidden_state) end
    check(MatrixSession.traversal_view(hidden_state).world_effect_phase == 0,
          "ROM effect timer waits through the 61-VBlank HUD setup")
    local first_effect_tick = MatrixSession.advance_world_effect_frame(
        hidden_state)
    check(first_effect_tick and
          MatrixSession.traversal_view(hidden_state).world_effect_phase == 1,
          "unseen Matrix node advances on the first world-sequence service")
    MatrixSession.set_current_node_analysis_level(hidden_state, 4)
    check(MatrixSession.traversal_view(hidden_state).world_effect_mode ==
              MXr.UNSEEN,
          "node-action knowledge update does not replace the stored entry mode")
    hidden_state.alert = MXr.ACTIVE
    hidden_state.in_alert = true
    check(MatrixSession.traversal_view(hidden_state).world_effect_mode ==
              MXr.UNSEEN,
          "alert changes do not replace the mode stored at 0x1A908")
    local reselection = MatrixSession.begin_world_entry(hidden_state)
    local selected_mode = MXr.ic_type(
        MatrixSession.current_node(hidden_state), hidden_state.alert,
        hidden_state.in_alert, MatrixSession.current_node_discovered(
            hidden_state))
    local active_view = MatrixSession.traversal_view(hidden_state)
    check(reselection and active_view.world_effect_mode == selected_mode and
          active_view.world_effect_phase == 0,
          "the next 0x1ADE6 entry selects a fresh alert-specific mode record")
    MatrixSession.finish(hidden_state)
else
    check(false, "unknown Matrix node fixture loads from ROM data")
end
local zero_effect_state = {
    phase = "node", current_node = 0, alert = MXr.NONE,
    in_alert = false,
    map_knowledge = {
        system_id = 0,
        cells = { [0] = { [0] = { analysis_level = 1 } } },
    },
    nodes = { [0] = {
        x = 0, y = 0, function_id = 2, file_class_id = 0,
        colour = 1, security = 1, ic_condition = 10, ic_code = 0,
        ic_reaction = 0, ic_rating = 1, ic_rating2 = 0,
    } },
}
local zero_entry = MatrixSession.begin_world_entry(zero_effect_state)
for _ = 1, 61 do MatrixSession.advance_world_entry(zero_effect_state) end
local zero_first_tick = MatrixSession.advance_world_effect_frame(
    zero_effect_state)
for _ = 1, 8 do MatrixSession.advance_world_effect_frame(zero_effect_state) end
local zero_second_tick = MatrixSession.advance_world_effect_frame(
    zero_effect_state)
for _ = 1, 9 do MatrixSession.advance_world_effect_frame(zero_effect_state) end
local zero_terminal_phase = MatrixSession.traversal_view(
    zero_effect_state).world_effect_phase
for _ = 1, 9 do MatrixSession.advance_world_effect_frame(zero_effect_state) end
check(zero_entry and zero_first_tick and zero_second_tick and
      zero_terminal_phase == 3 and
      MatrixSession.traversal_view(zero_effect_state).world_effect_phase == 3,
      "mode-zero entry uses raw cadence and clamps at source phase 3")
local entry_started, entry_state = MatrixSession.begin(2, false, 2, 0)
if entry_started then
    MatrixSession.set_current_node_analysis_level(entry_state, 4)
    local began = MatrixSession.begin_world_entry(entry_state)
    local entry_view = MatrixSession.traversal_view(entry_state)
    for _ = 1, 61 do
        MatrixSession.advance_world_entry(entry_state)
    end
    local setup_complete = MatrixSession.traversal_view(entry_state)
    for _ = 1, 40 do
        MatrixSession.advance_world_entry(entry_state)
    end
    local first_reference = MatrixSession.traversal_view(entry_state)
    for _ = 41, 239 do
        MatrixSession.advance_world_entry(entry_state)
    end
    local settled = MatrixSession.traversal_view(entry_state)
    check(began and entry_view.world_entry_phase == 0 and
          entry_view.world_entry_sequence_duration == 239 and
          entry_view.ice_label == "Ice Suppressed" and
          entry_view.alert_band_label == " Green-" and
          entry_view.action_difficulty_label == "3" and
          setup_complete.world_entry_phase == 1 and
          setup_complete.world_entry_setup_vblanks == 61 and
          setup_complete.world_entry_sequence_vblanks == 0 and
          first_reference.world_entry_sequence_vblanks == 40 and
          first_reference.world_entry_published_frame == 11 and
          first_reference.model_canvas_width > 0 and
          first_reference.model_canvas_height > 0 and
          settled.world_entry_phase == 2 and
          settled.world_entry_sequence_vblanks == 239 and
          settled.world_entry_published_frame == 56 and
          settled.model_canvas_x == 115 and
          settled.model_canvas_y == 33 and
          settled.model_canvas_width == 88 and
          settled.model_canvas_height == 73,
          "System 2 SPU entry follows 61 setup VBlanks, the 239-tick compact stream, and the calibrated longplay projection")
    MatrixSession.finish(entry_state)
else
    check(false, "System 2 SPU entry fixture loads from ROM data")
end
end)
-- matrix combat + movement (2026-10-15) [C]
section('matrix combat + movement (2026-10-15)', function()
local MC, MV = require("menu.rules.matrix_combat"), require("menu.rules.matrix_move")
do local d = ROM; if d then
    local ok = MXr.TILE_A[0][1] == (d:byte(0x15C3CC + 1) << 8 | d:byte(0x15C3CC + 2)) and MXr.TILE_A[22][4] == 0x18C7 and MXr.TILE_B[11][1] == 0x00D8
    check(ok, "map tile tables == ROM") end end
local dk = { mpcp = 6, hardening = 2, response = 2, bod = 3, evasion = 4, masking = 5, sensor = 4, persona = 10, ratings = zeros(12) }
dk.ratings[0] = 4; dk.ratings[1] = 3
local dc = { d81c = 3, computer = 5, physical = 10 }   -- base = 3 + 5 + 4 = 12
check(MC.pool(dk, dc, -1, false) == 8 and MC.pool(dk, dc, -1, true) == 4 and MC.pool(dk, dc, 1, false) == 4
    and MC.pool(dk, dc, 1, true) == 6 and MC.pool(dk, dc, 0, false) == 6, "pool split A/C/B, defense clamp MPCP")
dc.d81c = 4; check(MC.pool(dk, dc, 0, true) == 6 and MC.pool(dk, dc, 0, false) == 6, "B odd base: defense +1 then MPCP clamp"); dc.d81c = 3
local stx = { alert = -1, mode = -1, mirrors = 0, smoke = 1, shield = 0, karma_counter = 1, passive = 0 }
local nd2 = { colour = 2, security = 3, ic_condition = 10, ic_reaction = 6, ic_rating = 4, ic_rating2 = 0, ic_code = 2 }
local seen = {}; local function rl(q) return function(dice, tn) seen[#seen + 1] = { dice, tn }; return table.remove(q, 1) end end
seen = {}; local s1 = MC.decker_test(dk, dc, nd2, stx, 0, rl({ 3 }))
check(s1 == 3 and seen[1][1] == 7 and seen[1][2] == 5, "decker test: min(8,4)+4-1 = 7 dice, TN 3+2*smoke")
local net, state = MC.run_program(dk, dc, nd2, stx, 0, rl({ 0 })); check(net == -1 and state == 7, "no successes -> state 7")
net, state = MC.run_program(dk, dc, nd2, stx, 0, rl({ 2, 3 })); check(net == 0 and state == 8, "IC blocks -> 8")
local party = { [0] = { karma = 1 }, [1] = { karma = 255 } }
check(not MC.attack(nd2, stx, 4, party) and nd2.ic_condition == 6, "attack -net")
check(MC.attack(nd2, stx, 9, party) and nd2.ic_condition == 0 and stx.karma_counter == 15 and party[0].karma == 2 and party[1].karma == 0, "IC crash: karma every 8th")
MC.slow(dk, nd2, stx, 1, party); check(nd2.ic_reaction == 3, "slow: 2*net + rating/2")
MC.degrade(nd2, 5); check(nd2.security == 2, "degrade floor 2")
check(MC.ic_kind(1, 1) == "passive" and MC.ic_kind(4, -1) == "attack" and MC.ic_kind(8, -1) == "passive" and MC.ic_kind(8, 1) == "trace"
    and MC.ic_kind(13, 1) == "attack" and MC.ic_kind(18, 1) == "passive", "IC kind by code/alert")
check(MC.ic_interval({ ic_reaction = 7 }, 1) == 360, "IC interval (0x1B-9)*20")
local v, t, e = MC.tick_shroud(1, 0); check(v == 0 and t == 0xF0 and e, "shroud tick expires")
local nd3 = { colour = 1, security = 4, ic_condition = 10, ic_reaction = 5, ic_rating = 5, ic_rating2 = 0, ic_code = 3 }  -- Blaster
local dk2 = { mpcp = 4, hardening = 1, response = 2, bod = 3, evasion = 4, masking = 5, persona = 2, ratings = zeros(12) }
local st3 = { alert = -1, mode = 0, mirrors = 0, smoke = 0, shield = 1, karma_counter = 5, passive = 0 }
local ev = MC.ic_attack(dk2, dc, nd3, st3, rl({ 4, 0, 3 }))
check(ev.persona == -2 and dk2.persona == 0 and ev.mpcp == 2 and dk2.mpcp == 2 and dk2.response == 1 and st3.shield_gone, "IC hit: shield absorbs 1, persona 0, Blaster burns MPCP")
check(MC.crashed(dk2, dc), "persona 0 -> crash")
local st4 = { alert = -1, mode = 0, mirrors = 0, smoke = 0, passive = 0 }
check(MC.passive_step(dk, dc, nd2, st4, rl({})) == "probe" and st4.passive == -1, "passive: probe first")
local r4 = MC.passive_step(dk, dc, nd2, st4, rl({ 3, 1 })); check(r4.raised and st4.alert == 0 and not r4.reencounter, "passive: alert none -> passive")
local st5 = { alert = 1, mirrors = 1, smoke = 0, trace_on = false }; seen = {}
local tr, sp = MC.trace_step(dk, { ic_rating = 2, ic_rating2 = 3, ic_code = 7 }, st5, rl({ 3 }))
check(tr == "started" and st5.trace_left == 8 and seen[1][1] == 5 and seen[1][2] == 5 and sp == 0x2800 // (8 * 0xF0), "trace: layer-2 rating +2, TN evasion+mirrors")
local lk = { [0] = 4, 9, -1, -1, -1, -1, -1, -1 }
check(MV.link_right(lk, 1) == 0 and MV.link_left(lk, 0) == 1 and MV.link_left(lk, 1) == 0, "link cursor wrap")
local nodes = { [0] = { fn = 0, links = { [0] = 1, -1, -1, -1, -1, -1, -1, -1 } }, [1] = { fn = 1, links = { [0] = 0, 2, -1, -1, -1, -1, -1, -1 } }, [2] = { fn = 4, links = { [0] = 1, -1, -1, -1, -1, -1, -1, -1 } }, [3] = { fn = -1 } }
check(MV.goto_right(nodes, 1, 0) == 2 and MV.goto_right(nodes, 1, 2) == 0 and MV.goto_left(nodes, 0, 0) == 2, "go-to-node cursor skips current")
local c, pv = MV.goto_commit(nodes, 1, 2); local c2, pv2 = MV.goto_commit(nodes, 0, 2)
check(c == 2 and pv == 1 and c2 == 2 and pv2 == -1, "jump: retreat only via a link")
end)
print(string.format("submenu tests: %d/%d passed", n - fails, n)); os.exit(fails == 0 and 0 or 1)
