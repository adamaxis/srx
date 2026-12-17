-- route.lua: the menu route coordinator. Owns an explicit screen stack and is the ONLY thing that
-- changes which screen receives input. C++ calls route.frame(events) once per VBlank, right after
-- 0xBD2/0xBF2/0x195C sampling (docs/09 section 1) [C: ROM menu loops sample once per frame].
-- Replaces the FieldSceneRuntime priority chain of ~12 independent "child open" booleans
-- (FSR 10498-10960); see MIGRATION.md D1.
local E = require("enums")
local T = E.MenuTransition
local S = E.MenuScreen
local BPolicy = E.MenuBPolicy
local FieldReturn = require("menu.rules.field_return_transition")

local Route = {}
Route.__index = Route

local registry = {}                     -- MenuScreen id -> screen module
function Route.register(id, module) registry[id] = module end

-- host: C++ presenter/input binding (menu_binding.hpp). game: rule-side game services.
function Route.new(host, game)
    local r = setmetatable({
        host = host, game = game, stack = {}, frame_no = 0,
        field_return_transition = nil,
    }, Route)
    r.ctx = {
        host = host, game = game,
        sound = function(id) host.play_sound(id) end,
        -- play_music 0x530EA / stop-all 0x53126; optional for headless hosts.
        music = function(id) if host.play_music then host.play_music(id) end end,
        stop_music = function()
            if host.stop_all_music then host.stop_all_music() end
        end,
        redraw = function(mask) if mask and mask ~= 0 then host.redraw(mask) end end,
    }
    return r
end

function Route:top() return self.stack[#self.stack] end
function Route:root() return self.stack[1] end
function Route:is_open() return #self.stack > 0 end

-- One screen-local presentation contract: the window plane follows the TOP screen.
local function apply_presentation(self)
    local top = self:top()
    if not top then self.host.set_window(E.WindowPlane.SIDEBAR); return end
    local m = registry[top.screen]
    self.host.set_window(m.window or E.WindowPlane.SIDEBAR)
    self.host.set_screen(top.screen, top.state)
end

local function push(self, screen, args)
    local m = assert(registry[screen], "unregistered screen " .. tostring(screen))
    local entry = {
        screen = screen,
        state = m.new(args or {}),
        debug_enter_callback_present = m.enter ~= nil,
        debug_enter_called = false,
        debug_enter_transition = T.NONE,
    }
    self.stack[#self.stack + 1] = entry
    apply_presentation(self)
    if m.enter then
        entry.debug_enter_called = true
        local result = m.enter(entry.state, self.ctx)
        if result and result.transition ~= nil then
            entry.debug_enter_transition = result.transition
        end
        self:apply(entry, result)
    end
end

local function current_policy(game, policy)
    if policy == nil and game then policy = game.menu_b_policy end
    if type(policy) == "function" then policy = policy() end
    return policy
end

local function dispatch_input(module, state, events, ctx, policy,
                              stack_depth, invoke_handler)
    local game = ctx and ctx.game or nil
    policy = current_policy(game, policy)
    -- Jacked in, B keeps its ROM branch (deck 0x18630, node 0x548A0, map 0x53704, IC 0x199D6).
    if policy == BPolicy.ALWAYS_CANCEL and (events & E.Pad.B) ~= 0 and
       not (state and (state.matrix_state or state.jacking_in)) then
        return {
            transition = stack_depth > 1 and T.POP or T.EXIT,
            result = {},
            event = "returned_to_field",
            action = E.MenuInputAction.MENU_CANCEL,
        }
    end
    if invoke_handler == false then return { event = "no_change" } end
    return module.input(state, events, ctx)
end

-- Some field services own a modal presentation outside the stacked Command
-- screen, but still use the same menu input policy and screen dispatch.
function Route.dispatch_screen_input(screen, state, events, ctx, policy,
                                     invoke_handler, stack_depth)
    local module = assert(registry[screen],
        "unregistered screen " .. tostring(screen))
    return dispatch_input(module, state, events, ctx or {}, policy,
                          stack_depth or 1,
                          invoke_handler)
end

-- Controller input for prompts presented outside the stacked field menu uses
-- the same policy gate and registered Lua screen modules. The returned
-- transition distinguishes a root cancel from a one-level child return; the
-- screen module supplies only its ROM-mode action.
function Route.external_input_disposition(screen, events, policy_code,
                                          stack_depth, choices_present,
                                          has_cancel_next)
    require("menu.field_init")
    local policy = policy_code == E.MenuBPolicyCode.ALWAYS_CANCEL
        and BPolicy.ALWAYS_CANCEL or BPolicy.ROM
    -- ROM B picks option B [C: 0x1F540] unless a cancel edge (bool/0-1) is set.
    local no_cancel_edge = has_cancel_next == false or has_cancel_next == 0
    if screen == S.DIALOGUE_BUTTON_CHOICES and no_cancel_edge then
        policy = BPolicy.ROM
    end
    local ctx = { game = { menu_b_policy = policy } }
    local has_choices = choices_present ~= false and choices_present ~= 0
    local result = Route.dispatch_screen_input(
        screen, { has_choices = has_choices }, events, ctx, policy, true,
        stack_depth or 1)
    return {
        result.transition or T.NONE,
        result.action or E.MenuInputAction.IGNORE,
    }
end

-- Apply a screen result: { transition = E.MenuTransition.*, screen = id, args = {}, result = {} }
function Route:apply(entry, res)
    if not res or res.transition == nil or res.transition == T.NONE then return end
    local t = res.transition
    if t == T.PUSH then
        push(self, res.screen, res.args)
    elseif t == T.POP then
        assert(self:top() == entry, "only the top screen may pop")
        self.stack[#self.stack] = nil
        apply_presentation(self)
        local parent = self:top()
        if parent then
            local pm = registry[parent.screen]
            if pm.child_returned then
                self:apply(parent, pm.child_returned(parent.state, entry.screen, res.result or {}, self.ctx))
            end
        end
    elseif t == T.REPLACE then
        self.stack[#self.stack] = nil
        push(self, res.screen, res.args)
    elseif t == T.REBUILD then
        local screen = res.screen or (self.stack[1] and self.stack[1].screen)
        assert(screen ~= nil, "rebuild requires a root screen")
        self.stack = {}
        push(self, screen, res.args)
    elseif t == T.EXIT then        -- leave the whole menu tree (Start, FFF0B1, FFF0CD)
        local result = res.result or {}
        local root = self:root()
        local field_return_transition = root ~= nil and
            root.screen == S.COMMAND and entry.screen == S.COMMAND and
            result.matrix_logout_transition_complete ~= true
        self.stack = {}
        apply_presentation(self)
        if field_return_transition then
            self.field_return_transition = FieldReturn.new()
        end
        self.host.menu_closed(
            result.matrix_logout_transition_complete == true,
            field_return_transition)
    end
end

function Route:open(screen, args)
    assert(#self.stack == 0, "menu already open")   -- FSR open_command_overview guard (FSR 5390)
    assert(not (self.field_return_transition and
                self.field_return_transition.active),
           "field return transition is still active")
    self.field_return_transition = nil
    push(self, screen, args)
end

-- Scene changes can cancel the in-game menu without manufacturing an input
-- edge. The host still uses menu_closed() as the single cleanup boundary.
function Route:close()
    if #self.stack == 0 then return end
    self.stack = {}
    self.field_return_transition = nil
    apply_presentation(self)
    self.host.menu_closed(false, false)
end

function Route:frame(events)
    self.frame_no = self.frame_no + 1
    if self.field_return_transition and
       self.field_return_transition.active then
        FieldReturn.advance(self.field_return_transition)
        return
    end
    local top = self:top()
    if not top then return end
    local m = registry[top.screen]
    self:apply(top, dispatch_input(m, top.state, events, self.ctx, nil,
                                   #self.stack, true))
end

function Route:field_return_transition_snapshot()
    local state = self.field_return_transition
    if not state then return nil end
    return {
        active = state.active,
        elapsed_frames = state.elapsed_frames,
        phase = state.phase,
        palette_step = state.palette_step,
    }
end

function Route:screens()   -- for tests / debug overlay
    local out = {}
    for i, e in ipairs(self.stack) do out[i] = e.screen end
    return out
end

return Route
