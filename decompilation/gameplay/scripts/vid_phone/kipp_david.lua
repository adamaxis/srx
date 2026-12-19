-- Kipp David Vid-Phone service graph effects (ROM 0x22A54/0x22A9E/0x22AF4).
local Common = require("vid_phone.common")
local prog = { "program_installed", "insufficient", "storage_full", "unavailable" }
return {
    actions = function(contact)
        return Common.service_actions(contact, "kipp_david", "services", {
            purchase_excalibur = { "deck_installed", "insufficient", "unavailable" },
            purchase_rebound = prog,
            purchase_degrade = prog,
        }, false)
    end,
}
