-- Chillicut Vid-Phone call graph effects (ROM commands 0x79-0x7B).
local Common = require("vid_phone.common")
return {
    actions = function(contact)
        return Common.fixer_actions(contact, "chillicut", "chillicut", {
            delete_record = 5000,
            hollywood_access = 3000,
            weapon_permit = 10000,
        })
    end,
}
