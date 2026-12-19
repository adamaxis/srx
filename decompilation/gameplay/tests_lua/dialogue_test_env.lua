package.path = "decompilation/gameplay/scripts/?.lua;" ..
    "decompilation/gameplay/scripts/?/init.lua;" .. package.path

local Json = require("json")
local M = {}

function M.load_json(path)
    local file = assert(io.open("decompilation/gameplay/" .. path .. ".json", "rb"))
    local document = Json.decode(file:read("*a"))
    file:close()
    return document
end

function M.load_vid_phone_content()
    local content = {
        speakers = M.load_json("dialogue/speakers"),
        menus = M.load_json("dialogue/menus"),
        contacts = M.load_json("dialogue/contacts"),
        conditions = M.load_json("dialogue/conditions"),
        cinematics = M.load_json("dialogue/cinematics"),
        conversations = {
            vid_phone_services = M.load_json(
                "dialogue/conversations/vid_phone_services"),
        },
    }
    local text_file = assert(io.open(
        "decompilation/assets/dialogue/script-text.json", "rb"))
    local script_text = Json.decode(text_file:read("*a")).texts
    text_file:close()
    return content, script_text
end

function M.load_script_text()
    local f = assert(io.open("decompilation/assets/dialogue/script-text.json", "rb"))
    local texts = Json.decode(f:read("*a")).texts
    f:close()
    return texts
end

return M
