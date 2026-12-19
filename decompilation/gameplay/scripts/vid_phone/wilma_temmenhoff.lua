-- Wilma Temmenhoff Vid-Phone service graph effects (ROM 0x22B4A/0x22BA0).
local Common = require("vid_phone.common")
local prog = { "program_installed", "insufficient", "storage_full", "unavailable" }
return {
    actions = function(contact)
        return Common.service_actions(contact, "wilma_temmenhoff", "services", {
            purchase_wilma_rebound = prog,
            purchase_wilma_degrade = prog,
        }, false)
    end,
}
