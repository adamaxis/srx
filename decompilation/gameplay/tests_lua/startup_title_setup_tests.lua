local E = require("enums")
local Startup = require("startup")
local S, A, T = E.TitleSetup, E.TitleSetup.ACTION, E.TitleSetup.TEXT_ACTION

local function check_plan(initial, expected_flags)
    local plan = Startup.title_setup_plan(initial)
    assert(#plan == 6 and plan[1] == A.PREPARE_SCENE_RESOURCES and
        plan[2] == A.LOAD_TITLE_RESOURCES and plan[3] == A.LOAD_TITLE_FONT and
        plan[4] == A.ADVANCE_PALETTE and plan[5] == S.PALETTE.FRAMES and
        plan[6] == expected_flags, "title setup action plan")
end

check_plan(0x20, 0x2D)
check_plan(0, S.PALETTE.BITS)
local prompt_a = Startup.title_text_visibility(T.PROMPT_VARIANT_A)
local prompt_b = Startup.title_text_visibility(T.PROMPT_VARIANT_B)
local copyright = Startup.title_text_visibility(T.COPYRIGHT)
assert(prompt_a[1] == 1 and prompt_a[2] == 0 and
    prompt_b[1] == 0 and prompt_b[2] == 0 and
    copyright[1] == 0 and copyright[2] == 1,
    "title prompt and copyright visibility")

print("startup_title_setup: passed")
