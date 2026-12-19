-- Henry J. Culver Vid-Phone call graph effects.
local Common = require("vid_phone.common")
return {
    actions = function(contact)
        return Common.fixer_actions(contact, "henry_j_culver", "henry", {
            delete_record = 2500,
            hollywood_access = 1500,
            weapon_permit = 8000,
        })
    end,
}
