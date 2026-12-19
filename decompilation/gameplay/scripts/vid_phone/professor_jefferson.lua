-- Professor Jefferson Vid-Phone call graph effects.
local Common = require("vid_phone.common")
return {
    actions = function(contact)
        return Common.service_actions(contact, "professor_jefferson", "call", {
            purchase_riannons_discount = { "discount_enabled", "insufficient", "unavailable" },
            hire_gregory_wilns = { "hired", "insufficient", "unavailable" },
        }, true)
    end,
}
