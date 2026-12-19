-- Sharkey Vid-Phone service graph effects (ROM 0x10A7F2).
local Common = require("vid_phone.common")
local Passages = require("data.vid_phone_passages")
local function passage_action(passage_id)
    local op = Passages.service_action(passage_id)
    if op == nil then
        return "service_unavailable"
    end
    return Common.invoke(op, { "passage_requested", "insufficient", "unavailable" })
end
return {
    actions = function(contact)
        Common.assert_contact(contact, "sharkey", "services")
        return {
            ["vid_phone.purchase_salish_passage"] = function()
                return passage_action("salish_shidhe")
            end,
            ["vid_phone.purchase_sinsearach_passage"] = function()
                return passage_action("sinsearach")
            end,
            ["vid_phone.purchase_smart_goggles"] = function()
                return Common.invoke("purchase_smart_goggles", { "purchased", "insufficient", "out_of_stock", "unavailable" })
            end,
        }
    end,
}
