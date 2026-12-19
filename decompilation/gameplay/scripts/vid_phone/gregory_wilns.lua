-- Gregory Wilns Vid-Phone service graph effects (ROM 0x22C22/0x22C46).
local Common = require("vid_phone.common")
return {
    actions = function(contact)
        return Common.service_actions(contact, "gregory_wilns", "services", {
            purchase_merlins_lore_discount = { "discount_enabled", "insufficient", "unavailable" },
            purchase_power_focus = { "purchased", "insufficient", "ineligible", "out_of_stock", "unavailable" },
        }, false)
    end,
}
