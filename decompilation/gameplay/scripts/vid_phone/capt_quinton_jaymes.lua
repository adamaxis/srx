-- Capt. Quinton Jaymes Vid-Phone call graph effects.
local Common = require("vid_phone.common")
local ok = { "purchased", "hired", "insufficient", "out_of_stock" }
return {
    actions = function(contact)
        return Common.service_actions(contact, "capt_quinton_jaymes", nil, {
            purchase_frag_grenades = ok,
            purchase_hk227_s = ok,
            hire_sharkey = ok,
        }, true)
    end,
}
