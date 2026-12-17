-- Continuous story playthrough (ctest label "playthrough", outside the push gate), loaded instead of
-- walkthrough.driver for segments named playthrough*: the walkthrough routes run in story order in ONE
-- session from New Game, so each route inherits the state the previous ones produced.  Every fixture
-- primitive (*_for_setup, grant_*) goes through a recording proxy: matching carried state is a no-op,
-- a difference prints a PLAYTHROUGH_GAP line and the mode decides whether it is applied:
--   playthrough         resource grants (nuyen, Karma, group items) applied, story/flag/runtime not
--   playthrough_strict  nothing applied
--   playthrough_bridge  everything applied; keeps going past breaks (lists every gap and break)
-- Within-scene placement stays real (it stands in for walking); a scene mismatch is logged as a gap.

local E = require("enums")
local Taxi = require("data.taxi_destinations")

local MODES = {
    playthrough = { resources = true, story = false },
    playthrough_strict = { resources = false, story = false },
    playthrough_bridge = { resources = true, story = true, keep_going = true },
}

-- Story order.  "known" marks a route whose standalone beat is a tracked
-- expected failure; reaching it ends the run without failing the test.
-- "from" = taxi region the route starts in (the run rides a real cab there
-- when it is somewhere else); "skip" = no route reaches the start yet.
-- Sinsearach is cave room 3 (0x2E42): Salish SE -> room 7 -> room 1 (Scene 7) -> room 11 -> 12 -> 13 -> 3.
local TO_SINSEARACH = { { 6, 29952, 28928, "RIGHT", 45 }, { 45, 11520, 15104, "DOWN", 7 }, { 7, 768, 21760, "LEFT", 45 },
    { 45, 11520, 15104, "DOWN", 48 }, { 48, 768, 9984, "LEFT", 44 }, { 44, 11520, 14592, "DOWN", 9 } }
local function lift(scene, x, y, key, n, dest) -- lift menu: n floor steps of 136 frames (selector timing), then START
    return function(p) local ok, why = p.place_within_scene(scene, x, y) if ok then ok, why = p.hold_until_modal("UP", 600) end
        for _ = 1, n do p.press(key) p.advance(10) end p.press("A") p.advance(n * 136) p.press("START") return ok and p.wait_for_scene(dest, 180), why end
end
local ORDER = {
    { route = "seg1" },
    { route = "w3" },
    { route = "w4", from = "salish_shidhe", all = true },
    { route = "beat_w4_serpent_scale", -- walking in (room 3 S, 16 S, 18 E, 21 N, 20 W) meets a Renraku strike team fight
      skip = "no route walks into the Feathered Serpent lair (scene 47)" },
    { route = "w5_b13", from = "salish_shidhe", all = true }, -- "all" runs gate=false steps (no grants here)
    { route = "w5_b23", from = "downtown_seattle" },
    { route = "w5_b24", from = "downtown_seattle" },
    { route = "w5_b25_gate", from = "downtown_seattle" },
    { route = "w5_b25_cave_entry", from = "salish_shidhe" },
    { route = "beat_w5_cave_continuation" },
    -- Real cave legs (ROM table 0x2E42): room 4 north -> room 5, room 5 east -> Salish, Salish SE -> room 7.
    { route = "beat_w5_cave_room7_to_scene7", legs = { { 44, 24832, 8960, "RIGHT", 45 },
        { 45, 24832, 8960, "RIGHT", 6 }, { 6, 29952, 28928, "RIGHT", 45 } } },
    { route = "beat_w5_scene7_exit", steps = { 1, 2 } }, -- the healing visit needs b25 (0x1FDFE)
    { route = "w5_b25", from = "downtown_seattle" },
    { route = "beat_w5_scene7_exit", steps = { 3, 3 }, from = "salish_shidhe", legs = {
        { 6, 29952, 28928, "RIGHT", 45 }, { 45, 11520, 15104, "DOWN", E.Scene.SCENE_7 } } },
    { route = "w5_b14_entry", from = "downtown_seattle" },
    { route = "beat_w5_fuchi_safe_reward" },
    { route = "w5_b29", from = "downtown_seattle" },
    { route = "w6_b17", from = "salish_shidhe", legs = TO_SINSEARACH },
    { route = "w6_b18", from = "salish_shidhe" },
    -- Ilene (t19 0x543A2) needs FFFC34 bit 0 from Caleb's Ilene topic (cmd 0x91, 0x23310); the gate (cmd 0x65) needs a pass:
    -- Caleb's Chillicut number (2000, 0x221E8) and Chillicut's false name (3000, 0x22EE8 sets FFFC2C bit 27), paid with run earnings.
    { route = "w6_b19", from = "downtown_seattle", legs = { function(p) return p.grant_nuyen(5000) end, { 0, 27392, 10496, "UP", 12 },
        { 12, 256, 1280, "UP", 12, "A A A A A B A A A B A A A A" }, { 12, 1536, 3328, "DOWN", 0 }, -- Caleb: Ilene topic, then Chillicut
        { 0, 768, 14080, "UP", 0, "DOWN A A A A B A B A UP A" }, "redmond_barrens", { 2, 4096, 10496, "UP", 20, "A A" } } }, -- vid-phone, gate
    { route = "beat_w6_gillian_gift_return", from = "salish_shidhe", legs = TO_SINSEARACH },
    { route = "w6_b20" },
    { route = "beat_w6_gillian_frosty_referral" },
    { route = "beat_w7_tarislar_apartments_first_entry", from = "puyallup_barrens" },
    { route = "beat_w7_b16_ito_live_fight", from = "downtown_seattle", known = "WALK-010" }, -- runs the producer steps too; map briefing needs b16/b28 (0x54286, 0x21F58)
    { route = "beat_w7_tarislar_post_ito_briefing", from = "puyallup_barrens" },
    { route = "beat_w7_renraku_map_overlay", from = "renraku_arcology", legs = { { 5, 9984, 3328, "UP", 35, "A A A A A A A A A A A A" }, lift(35, 9984, 5376, "UP", 5, 40) } }, -- door 0x067C36, lift 0x1DC886
    { route = "beat_w7_tarislar_renraku_map_briefing", from = "puyallup_barrens" },
    -- Mako (WALK-010) only exists as --field-penumbra-mako-live-combat-qa,
    -- not as a Lua route, so it cannot be chained here yet.
    { route = "beat_w7_tarislar_paired_map_briefing", from = "puyallup_barrens" },
    { route = "beat_w7_tarislar_tomb_departure", from = "puyallup_barrens" },
    { route = "beat_w8_tomb_antechamber_entry" },
    { route = "beat_w8_tomb_live_outro", steps = { 3, 3 }, known = "WALK-015" }, -- its steps 1-2 repeat the antechamber entry
}

-- Outdoor cab terminals the routes already use: scene -> region, stand x, y.
local TERMINALS = {
    [E.Scene.STOKER_MOTEL] = { "redmond_barrens", 29952, 2816 },
    [E.Scene.PUYALLUP_BARRENS] = { "puyallup_barrens", 1280, 3328 },
    [5] = { "renraku_arcology", 4864, 2816 }, -- Scene-5 terminal 0x067C90
    [E.Scene.SALISH_SHIDHE] = { "salish_shidhe", 7424, 2304 },
    [E.Scene.PENUMBRA_DISTRICT] = { "penumbra_district", 3328, 3840 },
    [E.Scene.DOWNTOWN_SEATTLE] = { "downtown_seattle", 768, 14080 },
    -- Scene-4 event-31 terminal record 0x15BDEC (bounds 0x60..0x7F x 0x200..0x21F), centre.
    [E.Scene.COUNCIL_ISLAND] = { "council_island", 1792, 8448 },
}
local REGION_SCENE = {}
for scene, terminal in pairs(TERMINALS) do REGION_SCENE[terminal[1]] = scene end

local function step_off(host) -- placement stands in for a walk, which clears the doorway latch (ROM 0xAC5E)
    for _ = 1, 60 do
        if host.snapshot().terrain_collision_word == 0 then return end
        assert(host.press("DOWN", 1, 1))
    end
end

-- One real exit: stand beside it (placement stands in for the walk), hold the pad until the next scene.
local function walk_leg(host, leg) -- { scene, x, y, pad, next scene }
    step_off(host)
    local ok, problem = host.place_within_scene(leg[1], leg[2], leg[3])
    if ok then ok, problem = host.hold_until_modal(leg[4], 600, not leg[6] and leg[5] or nil) end
    for key in (leg[6] or ""):gmatch("%u+") do host.press(key) host.advance(10) end -- dialogue choices, then cancel out
    for _ = 1, leg[6] and 20 or 0 do if not host.snapshot().dialogue_open then break end host.press("C") host.advance(10) end
    return ok and host.advance(90) and host.snapshot().scene == leg[5], problem
end
-- Scenes left on foot through real exits (cave table 0x2E42 plus the exit records named here).
local SCENE7_OUT = { E.Scene.SCENE_7, 29952, 19200, "RIGHT", E.Scene.SALISH_SHIDHE } -- record 0x1B45B0 (room 1 -> Salish)
local EXITS = { [E.Scene.SCENE_7] = { SCENE7_OUT }, [40] = { lift(40, 5632, 1280, "DOWN", 5, 35), { 35, 15104, 16128, "DOWN", 5 } }, -- lift 0x1DE11C, lobby 0x1DC8AE
    [E.Scene.RESOURCE_ACTIVITY_21] = { { 21, 17920, 19200, "DOWN", E.Scene.PENUMBRA_DISTRICT } }, -- Fuchi door 0x1D7962
    [E.Scene.HOLLYWOOD_CORRECTIONAL_INTERIOR] = { { 20, 23040, 2048, "UP", 2 } }, -- the gate's arrival point
    [E.Scene.ICARUS_DESCENDING] = { { 12, 1536, 3328, "DOWN", E.Scene.DOWNTOWN_SEATTLE } }, -- door 0x1D604A
    -- Sinsearach (room 3) has no Salish exit: room 3 E -> 13, 13 N -> 12, 12 N -> 11, 11 E -> 1 (Scene 7).
    [E.Scene.SINSEARACH_VILLAGE_GATE] = { { 9, 25344, 2816, "UP", 44 }, { 44, 24832, 8960, "RIGHT", 48 },
        { 48, 7936, 3328, "UP", 45 }, { 45, 24832, 8960, "RIGHT", 7 }, SCENE7_OUT } }

local function check(ok, problem, what)
    if not ok then error(what .. ": " .. tostring(problem), 0) end
end

-- Real input only: walk out of an interior, then ride a cab like a player.
-- Cab rides into Salish-Shidhe consume an Indian-lands visa (route_w3 grants
-- one per trip); a player buys it at the Council Island Passport Lodge.
local function travel(host, region, proxy)
    for _, leg in ipairs(EXITS[host.snapshot().scene] or {}) do
        local ok, problem if type(leg) == "function" then ok, problem = leg(host) else ok, problem = walk_leg(host, leg) end
        check(ok, problem, "walking out by a real exit to scene " .. (type(leg) == "table" and leg[5] or "below"))
    end
    for _ = 1, 4 do
        if TERMINALS[host.snapshot().scene] then break end
        check(host.hold_pad("DOWN", 240), nil, "walking out of an interior")
        check(host.advance(60), nil, "settling after the exit")
    end
    local state = host.snapshot()
    local here = TERMINALS[state.scene]
    if here == nil then error("no known cab terminal in scene " .. tostring(state.scene), 0) end
    if here[1] == region then return end
    if region == "salish_shidhe" then proxy.grant_group_item("indian_lands_visa") end
    print(string.format("PLAYTHROUGH_TRAVEL	%s -> %s	nuyen=%s", here[1], region, tostring(state.nuyen)))
    step_off(host)
    check(host.place_within_scene(state.scene, here[2], here[3]))
    check(host.hold_until_modal("UP", 600), nil, "reaching the cab terminal")
    for _ = 1, host.snapshot().panel_selected_option or 0 do check(host.press("UP"), nil, "terminal cursor") end -- it keeps its last row
    check(host.press("A"), nil, "terminal Call Taxi")
    check(host.wait_for_taxi_selector(180), nil, "taxi selector")
    check(host.advance(12), nil, "selector settle")
    for _ = 1, (Taxi.region_to_cursor[region] - Taxi.region_to_cursor[here[1]]) %
        #Taxi.cursor_to_region do
        check(host.press("LEFT"), nil, "taxi cursor")
    end
    check(host.press("A"), nil, "taxi destination")
    check(host.wait_for_dialogue(120), nil, "cabbie dialogue")
    check(host.press("A"), nil, "cabbie fare")
    check(host.press("A"), nil, "cabbie ride page")
    for _ = 1, 900 do
        local panel = host.snapshot()
        local text = panel.panel_text or "" -- paid fare, or ROM 0x208A8's free ride when broke
        if panel.panel_open and (text:find("Hop in, chum.", 1, true) or text:find("for free", 1, true)) then
            check(host.press("A", 1, 60), nil, "accepting the ride")
            check(host.wait_for_scene(REGION_SCENE[region], 180), nil,
                "cab arrival in " .. region)
            check(host.advance(90) and host.hold_pad("UP", 8), nil, "arrival settle, then walk off facing north") -- runners turn gradually, so a later placement keeps this heading
            return
        end
        check(host.advance(1), nil, "cabbie wait")
    end
    error("cabbie never offered the ride to " .. region .. "; panel=" ..
        tostring(host.snapshot().panel_text), 0)
end

local function bit_of(word, index)
    if type(word) ~= "number" then return nil end
    return (word >> index) & 1 == 1
end

local function new_proxy(host, mode, log)
    local proxy = setmetatable({ from_fixture = false }, { __index = host })
    local current = { route = "", step = "" }
    proxy.current = current

    local function gap(kind, applied, detail)
        log[#log + 1] = { route = current.route, step = current.step, kind = kind, applied = applied, detail = detail }
        print(string.format("PLAYTHROUGH_GAP\t%s\t%s/%s\t%s\t%s", kind, current.route, current.step, applied and "applied" or "not-applied", detail))
    end

    proxy.gap = gap
    proxy.begin_step = function(id) current.step = id return host.begin_step(id) end

    -- Flag-word setters: compare the carried bit with the fixture's bit.
    local function flag_setter(name, word, kind)
        proxy[name] = function(index, value)
            local carried = bit_of(host.snapshot()[word], index)
            local wanted = value and true or false
            if carried == wanted then return true end
            local detail = string.format("%s bit %d carried=%s fixture=%s",
                word, index, tostring(carried), tostring(wanted))
            gap(kind, mode.story, detail)
            if mode.story then return host[name](index, value) end
            return true
        end
    end
    flag_setter("set_story_fact_for_setup", "story", "story-fact")
    flag_setter("set_field_mode_flag_for_setup", "mode", "mode-flag")
    flag_setter("set_field_mode_effect_flag_for_setup", "effect", "effect-flag")
    flag_setter("set_field_auxiliary_flag_for_setup", "auxiliary", "auxiliary-flag")
    flag_setter("set_field_dialogue_flag_for_setup", "dialogue", "dialogue-flag")

    -- Scalar runtime setters with a snapshot field to compare against.
    local function scalar_setter(name, field, kind)
        proxy[name] = function(value, ...)
            local carried = host.snapshot()[field]
            if type(value) == "boolean" or type(carried) == "boolean" then
                if (carried and true or false) == (value and true or false) then
                    return true
                end
            elseif carried == value then
                return true
            end
            gap(kind, mode.story, string.format("%s carried=%s fixture=%s",
                field, tostring(carried), tostring(value)))
            if mode.story then current.undo[#current.undo + 1] = { name, carried, ... } return host[name](value, ...) end
            return true
        end
    end
    for _, f in ipairs({ "field_interaction_mode", "field_scene_runtime_state", "heat_level", "pending_world_effect", "world_effect_active" }) do
        scalar_setter("set_" .. f .. "_for_setup", f, "runtime-state")
    end

    -- Setters the snapshot cannot see: always a gap, applied only in bridge.
    for _, name in ipairs({
        "set_runner_reputation_for_setup",
        "set_field_transition_context_for_setup",
        "set_field_resource_mode_for_setup",
        "set_effect_terrain_marker_context_for_setup",
        "prepare_ito_combat_for_setup",
    }) do
        proxy[name] = function(...)
            local args = {}
            for index = 1, select("#", ...) do
                args[#args + 1] = tostring((select(index, ...)))
            end
            gap("opaque-override", mode.story,
                name .. "(" .. table.concat(args, ",") .. ")")
            if mode.story then return host[name](...) end
            return true
        end
    end

    -- Re-entering the scene the player already stands in is a door round
    -- trip; re-entering another scene is a teleport.
    proxy.reenter_scene_for_setup = function(scene, ...)
        local carried = host.snapshot().scene
        if carried == scene then return host.reenter_scene_for_setup(scene, ...) end
        gap("location", mode.story, string.format(
            "reenter scene %s while carried scene=%s", tostring(scene),
            tostring(carried)))
        if mode.story then return host.reenter_scene_for_setup(scene, ...) end
        return true
    end
    proxy.place_within_scene = function(scene, x, y)
        step_off(host)
        local ok, problem = host.place_within_scene(scene, x, y)
        if not ok then
            gap("location", false, string.format(
                "placement in scene %s refused; carried scene=%s (%s)",
                tostring(scene), tostring(host.snapshot().scene),
                tostring(problem)))
        end
        return ok, problem
    end

    -- Resources a player earns by playing (fights, shops, loot).
    proxy.grant_nuyen = function(amount)
        gap("resource-nuyen", mode.resources, string.format(
            "grant %d nuyen; carried=%s", amount,
            tostring(host.snapshot().nuyen)))
        if mode.resources then return host.grant_nuyen(amount) end
        return true
    end
    proxy.grant_karma = function(amounts)
        local karma = host.snapshot().karma or {}
        gap("resource-karma", mode.resources, string.format(
            "grant karma %s; carried=%s", table.concat(amounts, ","),
            table.concat(karma, ",")))
        if mode.resources then return host.grant_karma(amounts) end
        return true
    end
    proxy.grant_group_item = function(item)
        local items = host.snapshot().group_items or {}
        if items[item] then return true end
        gap("resource-item", mode.resources, "grant group item " .. item ..
            " not carried")
        if mode.resources then return host.grant_group_item(item) end
        return true
    end
    return proxy
end

-- A route may end mid-conversation (its last check reads an open panel);
-- the fixture save between standalone routes silently drops that state.  A
-- player would page the conversation closed, so do exactly that with real
-- input and report it.
local function close_open_dialogue(host, route)
    for _ = 1, 40 do
        local state = host.snapshot()
        if not state.dialogue_open and not state.panel_open then return end
        local button = (state.panel_option_count or 0) > 1 and "B" or "A"
        print(string.format("PLAYTHROUGH_BOUNDARY\t%s\tdialogue still open " ..
            "(%s: %s); pressing %s", route, tostring(state.panel_actor),
            tostring(state.panel_text):sub(1, 60), button))
        assert(host.press(button))
        assert(host.advance(20))
    end
    error("dialogue left open by " .. route .. " would not close")
end

local function run(host, segment)
    local run_route = require("walkthrough.driver").run
    local mode = assert(MODES[segment], "unknown playthrough mode " .. segment)
    local log = {}
    local proxy = new_proxy(host, mode, log)
    local gap = proxy.gap
    local steps = {}
    local last_step, last_milestone = "none", 0
    local first_broken, failure = "", ""
    local passed, stopped_known, breaks = true, nil, 0
    for _, entry in ipairs(ORDER) do
        proxy.current.route, proxy.current.undo = entry.route, {}
        local before = #log
        local result
        if entry.skip then
            proxy.current.step = "start"
            gap("unreachable-route", false, entry.skip)
            result = { steps = {}, complete = true, last_step = "none",
                skipped = true }
        elseif entry.from then
            local moved, problem = pcall(travel, host, entry.from, proxy)
            if not moved then
                result = { steps = {}, complete = false, last_step = "none",
                    first_broken = "travel", failure = tostring(problem) }
            end
        end
        for _, leg in ipairs(result == nil and entry.legs or {}) do
            local ok, problem if type(leg) == "string" then ok, problem = pcall(travel, host, leg, proxy) elseif type(leg) == "function" then ok, problem = leg(proxy) else ok, problem = walk_leg(host, leg) end
            if not ok then result = { steps = {}, complete = false, last_step = "none",
                first_broken = "cave_leg", failure = tostring(problem) } break end
        end
        local key = "walkthrough.route_" .. entry.route -- "steps" runs a slice of a route here
        local full = entry.steps and require(key)
        if full then package.loaded[key] = { steps = table.move(full.steps, entry.steps[1], entry.steps[2], 1, {}) } end
        result = result or run_route(proxy, entry.route, entry.all == true)
        if full then package.loaded[key] = full end
        for _, step in ipairs(result.steps) do
            step.id = entry.route .. "/" .. step.id
            steps[#steps + 1] = step
        end
        if result.last_step ~= "none" then
            last_step = entry.route .. "/" .. result.last_step
            last_milestone = math.max(last_milestone, result.last_milestone)
        end
        print(string.format("PLAYTHROUGH_ROUTE\t%s\t%s\tgaps=%d%s",
            entry.route, result.skipped and "SKIP" or
                (result.complete and "PASS" or "BREAK"), #log - before,
            result.complete and "" or ("\t" .. result.first_broken .. ": " ..
                tostring(result.failure))))
        if result.complete then
            local closed, problem = pcall(close_open_dialogue, host, entry.route)
            if not closed then result.complete, result.first_broken,
                result.failure = false, "boundary", tostring(problem) end
        end
        if not result.complete then
            if first_broken == "" then
                first_broken = entry.route .. "/" .. result.first_broken
                failure = result.failure
                stopped_known = entry.known
            end
            if not entry.known then passed = false end
            breaks = breaks + 1
            if not mode.keep_going then break end
            pcall(close_open_dialogue, host, entry.route)
            for i = #proxy.current.undo, 1, -1 do local u = proxy.current.undo[i] host[u[1]](table.unpack(u, 2)) end -- undo a broken route's runtime seeds
        end
    end
    local counts = {}
    for _, item in ipairs(log) do counts[item.kind] = (counts[item.kind] or 0) + 1 end
    local kinds = {}
    for kind, count in pairs(counts) do kinds[#kinds + 1] = kind .. "=" .. count end
    table.sort(kinds)
    print(string.format("PLAYTHROUGH_SUMMARY\tmode=%s\treached=%s\tbreaks=%d\tfirst_break=%s%s\tgaps=%d\t%s",
        segment, last_step, breaks, first_broken == "" and "end" or first_broken,
        stopped_known and (" (known " .. stopped_known .. ")") or "",
        #log, table.concat(kinds, " ")))
    return { passed = passed, complete = first_broken == "", last_step = last_step,
        first_broken = first_broken, failure = failure, last_milestone = last_milestone,
        steps = steps, gaps = log }
end

return { run = run, ORDER = ORDER }
