-- ROM 0x1F7CE intercepts Scene 4/event 0 before the event table's Scene 13
-- route (A0 roots 0xF4A60/0xF4A78, 40-nuyen debit at 0x21458, 0x1F81A -> 0xCF38).
local E = require("enums")
local Inn = {}

local INTRODUCTION = "Salutations, weary traveler!||I offer my services to you this fine day.  Are you in need of a hot meal and a soft bed?"
local ROOM_OFFER = "Please, look no further.||I ask for only 40 nuyen, payable in advance, of course."
local PACKAGE_PAYMENT = "<A well-dressed elf enters behind you.>||Do you have my package?||<You hand him the package, and he gives you the payment.>||My employer thanks you."
local PACKAGE_HANDOFF = "<You tell the proprietor that you are here for a package.||He roots around, looking, and finds it.||Handing it over, he wishes you a great day.>"

function Inn.present_field_exit_prompt()
    if game.location.type ~= "building" or
       game.location.id ~= "council_island_inn" then
        return {
            type = "source_boundary",
            reason = "Council Island Inn prompt requires its linked building location",
        }
    end

    local status = game.field.package_run_status
    if status == E.PackageRunStatus.PAYMENT_DUE then
        game.ui.say_text(PACKAGE_PAYMENT, false)
        return { type = "continue_in_place" }
    elseif status == E.PackageRunStatus.HANDOFF_DUE then
        game.ui.say_text(PACKAGE_HANDOFF, false)
        return { type = "continue_in_place" }
    elseif status ~= E.PackageRunStatus.NONE then
        return {
            type = "source_boundary",
            reason = "Council Island Inn prompt has no package-run status",
        }
    end

    if game.ui.prompt_text("inn_service", INTRODUCTION, { "crash", "leave" }) ~= "crash" then
        return { type = "continue_in_place" }
    end
    if game.ui.prompt_text("room_payment", ROOM_OFFER, { "pay", "leave" }) ~= "pay" then
        return { type = "continue_in_place" }
    end

    local payment = game.services.call("building", "charge_40")
    if payment == "paid" then
        game.ui.say("room_paid", "council_island_inn_narrator", "council_island_inn")
        return { type = "open_service", serviceId = "hotel.options", returnPolicy = "origin" }
    elseif payment == "insufficient" then
        game.ui.say("room_insufficient", "council_island_inn_narrator", "council_island_inn")
        return { type = "continue_in_place" }
    end

    return {
        type = "source_boundary",
        reason = "ROM 0x21458 room payment returned an unresolved wallet result",
    }
end

return Inn
