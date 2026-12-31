package.path = "decompilation/gameplay/scripts/?.lua;" ..
    "decompilation/gameplay/scripts/?/init.lua;" .. package.path

local Json = require("json")
local Items = require("items")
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

function M.inventory_runner(character_class, codes, phases)
    local runner = { character_class = character_class, equipment = {} }
    for slot = 0, 7 do
        local code = codes[slot] or 0
        if code ~= 0 then
            local definition = assert(Items.catalog[code])
            local item = {
                id = definition.id,
                cell = { column = slot % 2, row = slot // 2 },
            }
            local property = definition.source_value_property
            if property ~= nil then item[property] = phases[slot] or 0 end
            runner.equipment[#runner.equipment + 1] = item
        end
    end
    return runner
end

function M.inventory_slots(runner)
    local codes, phases = {}, {}
    for slot = 0, 7 do
        codes[slot] = 0
        phases[slot] = 0
    end
    for _, item in ipairs(runner.equipment) do
        local slot = item.cell.row * 2 + item.cell.column
        local definition = Items.by_id[item.id]
        codes[slot] = definition.source_inventory_code
        local property = definition.source_value_property
        if property ~= nil then phases[slot] = item[property] end
    end
    return codes, phases
end

return M
