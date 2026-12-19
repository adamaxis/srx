-- Alesandro Hobbs Vid-Phone service graph effects (ROM 0x22934/0x2296E/0x229A8).
local Common = require("vid_phone.common")
local ok = { "purchased", "hired", "insufficient", "out_of_stock", "unavailable" }
return {
    actions = function(contact)
        return Common.service_actions(contact, "alesandro_hobbs", "services", {
            purchase_maglock_passkey_level_3 = ok,
            purchase_maglock_passkey_level_5 = ok,
            hire_macklemann = ok,
        }, false)
    end,
}
