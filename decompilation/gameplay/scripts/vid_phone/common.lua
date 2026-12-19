-- Shared Vid-Phone service/call action builders for JSON-owned contact graphs.
local E = require("enums")
local GroupItems = require("group_items")
local Common = {}

function Common.invoke(operation, accepted)
    local result = game.services.call("vid_phone", operation)
    for _, value in ipairs(accepted) do
        if result == value then
            return result
        end
    end
    return "service_unavailable"
end

function Common.assert_contact(contact, id, scope)
    assert(type(contact) == "table" and contact.id == id and
           type(contact.call_history_fact) == "string" and
           contact.call_history_policy == "before_first_call" and
           (scope == nil or contact.service_graph_scope == scope),
        id .. " graph needs a validated contact binding")
end

function Common.mark_called(contact)
    return function()
        if game.state[contact.call_history_fact] ~= false then
            return "call_history_unavailable"
        end
        game.state[contact.call_history_fact] = true
        return true
    end
end

function Common.service_actions(contact, id, scope, specs, include_mark_called)
    Common.assert_contact(contact, id, scope)
    local out = {}
    if include_mark_called then
        out["vid_phone.mark_called"] = Common.mark_called(contact)
    end
    for op, accepted in pairs(specs) do
        out["vid_phone." .. op] = function()
            return Common.invoke(op, accepted)
        end
    end
    return out
end

function Common.fixer_actions(contact, id, prefix, prices)
    Common.assert_contact(contact, id, "call")
    local function charge(amount, effect)
        local result = game.services.call("building", "charge_" .. amount)
        if result == "insufficient" then
            return "insufficient"
        end
        if result ~= "paid" then
            return "service_unavailable"
        end
        effect()
        return "completed"
    end
    return {
        ["vid_phone.mark_called"] = Common.mark_called(contact),
        ["vid_phone." .. prefix .. ".delete_record"] = function()
            return charge(prices.delete_record, function()
                game.state.lone_star_criminal_record_active = false
            end)
        end,
        ["vid_phone." .. prefix .. ".hollywood_access"] = function()
            return charge(prices.hollywood_access, function()
                game.state.hollywood_access_granted = true
            end)
        end,
        ["vid_phone." .. prefix .. ".weapon_permit"] = function()
            return charge(prices.weapon_permit, function()
                GroupItems.set(E.GroupItemId.WEAPON_PERMIT, true)
            end)
        end,
    }
end

return Common
