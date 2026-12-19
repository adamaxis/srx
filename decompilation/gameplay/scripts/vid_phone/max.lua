-- Max Vid-Phone call graph effects (ROM commands 0x83-0x87).
local Common = require("vid_phone.common")
local buy = { "purchased", "insufficient", "out_of_stock", "unavailable" }
return {
    actions = function(contact)
        return Common.service_actions(contact, "max", "call", {
            issue_max_corporate_badge = { "badge_issued", "insufficient", "unavailable" },
            purchase_max_hk227_s = buy,
            purchase_ak97 = buy,
            purchase_max_maglock_passkey_level_4 = buy,
            purchase_max_maglock_passkey_level_5 = buy,
        }, true)
    end,
}
