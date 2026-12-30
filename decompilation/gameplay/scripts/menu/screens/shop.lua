-- One field-service shop input screen for every data-driven shop catalog.
-- ROM entry is shared at 0x56AC0; 0x56DC4 handles the selected action.
local E = require("enums")
local T = E.MenuTransition
local Catalog = require("data.shop_catalog")
local Accessories = require("data.accessories")

local Shop = {}

function Shop.new(args)
    return args.state or {}
end

local function install_accessory(menu, ctx)
    local party = ctx.game.party()
    local runner = party[ctx.game.active_slot()]
    local funds = ctx.game.nuyen()
    local slot = menu.action_cursor
    local cell = { column = slot % 2, row = slot // 2 }
    local firearm
    for _, item in ipairs(runner.equipment or {}) do
        if item.cell and item.cell.column == cell.column and
           item.cell.row == cell.row then
            firearm = item
            break
        end
    end
    if firearm == nil then return "weapon_accessory_firearm_unavailable" end
    local purchase = Accessories.purchase(
        menu.weapon_accessory_id, firearm.id, firearm.accessories or 0,
        funds, 1)
    if purchase.status ~= "purchased" then
        return "weapon_accessory_" .. purchase.status
    end
    firearm.accessories = purchase.phase
    ctx.game.set_nuyen(funds - purchase.cost)
    ctx.game.commit_party(party)
    menu.weapon_accessory_id = nil
    menu.selected_action = 3
    menu.action_cursor = 0
    return "weapon_accessory_installed"
end

function Shop.input(menu, controller_events, ctx)
    local definition = assert(Catalog.catalog[menu.shop_id],
        "active shop menu definition is missing")
    local function event(name)
        return { event = name }
    end
    local function move_cursor(delta)
        local offers = definition.groups[menu.menu_result == 1 and 1 or menu.selected_action + 1].equipment_upgrade_offers
        local maximum = menu.action_panel == 0 and (menu.menu_result == 0 and 3 or 5) or menu.weapon_accessory_id == nil and #offers > 0 and #offers - 1 or 7
        local candidate = menu.action_cursor + delta
        if candidate < 0 then
            candidate = 0
        elseif candidate > maximum then
            candidate = maximum
        end
        if candidate == menu.action_cursor then return event("no_change") end
        menu.action_cursor = candidate
        if menu.action_panel == 0 or menu.menu_result == 1 then
            menu.selected_action = candidate
        end
        return event("selection_moved")
    end
    local function move_panel(delta)
        if menu.menu_result == 1 then return event("no_change") end
        local candidate = menu.action_panel + delta
        if candidate < 0 or candidate > 1 then return event("no_change") end
        if candidate == menu.action_panel then return event("no_change") end
        menu.action_panel = candidate
        if candidate == 0 then
            -- Return to the category the player came from.
            menu.action_cursor = menu.category_cursor or menu.selected_action
            menu.selected_action = menu.action_cursor
        else
            menu.category_cursor = menu.action_cursor
            menu.action_cursor = 0
        end
        return event("panel_changed")
    end

    -- ROM 0x56AC0 priority: primary cursor, panel cursor, A/B action,
    -- active-runner change, then Start return. A/B share the 0x56CF4 branch;
    -- a root category panel does not leave the shop on B.
    if (controller_events & E.Pad.LEFT) ~= 0 then
        return move_cursor(-1)
    elseif (controller_events & E.Pad.UP) ~= 0 then
        return move_panel(-1)
    elseif (controller_events & E.Pad.RIGHT) ~= 0 then
        return move_cursor(1)
    elseif (controller_events & E.Pad.DOWN) ~= 0 then
        return move_panel(1)
    elseif (controller_events & (E.Pad.A | E.Pad.B)) ~= 0 then
        if menu.action_panel == 0 then
            -- ROM 0x56CFE: on the tab row (0xFFF0D1 == 0) A/B skip 0x56DC4
            -- and call 0x587DA, which latches the highlighted tab
            -- (0xFFF0D0 -> 0xFFF0B8) and redraws its offers; the cursor
            -- stays on the tab row until Down enters the list.
            menu.selected_action = menu.action_cursor
            return event("tab_selected")
        end
        local group = definition.groups[
            menu.menu_result == 1 and 1 or menu.selected_action + 1]
        if menu.weapon_accessory_id ~= nil and group and
           group.id == "source_action_4" then
            if (controller_events & E.Pad.B) ~= 0 then
                menu.weapon_accessory_id = nil
                menu.selected_action = 3
                menu.action_cursor = 0
                return event("weapon_accessory_cancelled")
            end
            local result = install_accessory(menu, ctx)
            return event(result == "weapon_accessory_installed"
                and "weapon_accessory_selected" or "offer_unavailable")
        end
        if group == nil then
            return event("source_action_boundary")
        elseif menu.menu_result == 1 then
            return event(group.equipment_upgrade_offers[
                menu.action_cursor + 1] and "equipment_upgrade_selected"
                or "offer_unavailable")
        elseif group.id == "source_action_3" and
               group.equipment_upgrade_offers[menu.action_cursor + 1] then
            menu.weapon_accessory_id =
                group.equipment_upgrade_offers[menu.action_cursor + 1].category
            menu.selected_action = 4
            menu.action_cursor = 0
            return event("weapon_accessory_selected")
        elseif #group.cyberdeck_model_offers > 0 then
            return event(group.cyberdeck_model_offers[menu.action_cursor + 1]
                and "cyberdeck_model_selected" or "offer_unavailable")
        elseif #group.cyberdeck_stat_upgrade_offers > 0 then
            return event(group.cyberdeck_stat_upgrade_offers[
                menu.action_cursor + 1]
                and "cyberdeck_stat_upgrade_selected" or "offer_unavailable")
        elseif #group.cyberdeck_rating_upgrade_offers > 0 then
            return event(group.cyberdeck_rating_upgrade_offers[
                menu.action_cursor + 1]
                and "cyberdeck_rating_upgrade_selected" or "offer_unavailable")
        elseif group.id == "sell" then
            return event("sale_selected")
        elseif #group.progression_offers > 0 then
            return event(group.progression_offers[menu.action_cursor + 1]
                and "progression_selected" or "offer_unavailable")
        elseif #group.offers > 0 then
            return event(group.offers[menu.action_cursor + 1]
                and "purchase_selected" or "offer_unavailable")
        end
        return event("source_action_boundary")
    elseif (controller_events & E.Pad.C) ~= 0 then
        menu.weapon_accessory_id = nil
        menu.action_cursor = 0
        menu.action_panel = menu.menu_result == 1 and 1 or 0
        menu.selected_action = 0
        return event("active_runner_change_requested")
    elseif (controller_events & E.Pad.START) ~= 0 then
        return { transition = T.EXIT, event = "returned_to_field" }
    end
    return event("no_change")
end

return Shop
