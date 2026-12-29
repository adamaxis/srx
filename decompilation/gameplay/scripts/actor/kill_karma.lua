-- ROM 0x55ACC decrements the shared defeat counter; 0x55AD6 awards all runners.
local M = { RESET_COUNTER = 15 }

function M.after_enemy_defeat(counter)
    if type(counter) ~= "number" or counter % 1 ~= 0 or
       counter < 0 or counter > M.RESET_COUNTER then
        return nil
    end
    if counter == 0 then return M.RESET_COUNTER, 1 end
    return counter - 1
end

return M
