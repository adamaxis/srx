-- Field Matrix entry shared by known passcodes and System Search.
-- ROM 0xE47A plays 0x1A, waits 21 VBlanks (0xC24, d5 = 0x14), then calls 0x181F8.
local E = require("enums")
local MatrixSession = require("menu.matrix_session")
local MatrixRules = require("menu.rules.matrix")

local M = { window = E.WindowPlane.OFF }
local R, T = E.MenuRegion, E.MenuTransition

local function world_effect_gate_negative(game)
    if type(game.world_effect_gate_negative) ~= "function" then return nil end
    return game.world_effect_gate_negative() == true
end

function M.new(args)
    args = args or {}
    return {
        system_id = args.system_id,
        node_id = args.node_id,
        node_ic_condition = args.node_ic_condition,
        node_ic_combo_id = args.node_ic_combo_key and
            E.MatrixIcComboId[args.node_ic_combo_key] or nil,
        node_ic_rating = args.node_ic_rating,
        node_analysis_level = args.node_analysis_level,
        return_to_field = args.return_to_field == true,
        jacking_in = true,  -- 0xE47A wait: menu.route keeps B on this screen
        wait_frames = MatrixRules.JACK_IN_WAIT_FRAMES,
        title = "",
        text = "",
        labels = {},
    }
end

function M.enter(st, ctx)
    ctx.sound(E.MenuSound.JACK_IN)
    ctx.redraw(R.FULL)
end

function M.input(st, events, ctx)
    if st.wait_frames > 1 then
        st.wait_frames = st.wait_frames - 1
        return
    end

    local world = MatrixSession.world_state(ctx.game)
    local system_id = st.system_id
    if system_id == 0xFF then
        system_id = world.run and world.run.target_system_id or nil
    end
    if type(system_id) ~= "number" or system_id % 1 ~= 0 or
       system_id < 0 or system_id > 24 then
        -- A passcode may select FFFBBC only when its current run supplies the
        -- target. Keep an unresolved target out of the Matrix host entirely.
        return { transition = T.EXIT, result = { target_unresolved = true } }
    end

    local started, matrix_state = MatrixSession.begin(
        system_id, world.field and world.field.alarm, st.node_id,
        st.node_ic_condition,
        world_effect_gate_negative(ctx.game), st.node_analysis_level,
        world.map_knowledge, nil, nil, st.node_ic_combo_id,
        st.node_ic_rating)
    if not started then
        return { transition = T.EXIT, result = { system_unavailable = true } }
    end
    if world.run and MatrixSession.activate_run_for_system(
        system_id, world.run) then
        MatrixSession.commit_world_state(ctx.game, world)
    end
    MatrixSession.commit_map_knowledge(ctx.game, matrix_state)
    return {
        transition = T.REPLACE,
        -- ROM 0xE47A enters the ten-slot Matrix menu at 0x181F8, which falls
        -- through to the interactive deck/program loop at 0x1822C. The node
        -- action view is reached through the separate world-mode path.
        screen = E.MenuScreen.CYBERDECK,
        args = {
            system_id = system_id,
            matrix_session = true,
            matrix_state = matrix_state,
            return_to_field = st.return_to_field,
        },
    }
end

return M
