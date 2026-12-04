local Startup = require("startup")

local expected = {
    "persistent_sequence", "motion", "dual_sprites", "timed_sprites",
    "targeted_sweep", "linear_sweep_a", "linear_sweep_b",
    "final_projection",
}
local timeline = Startup.title_intro_animation_timeline()
local actions = Startup.title_intro_animation_actions()
assert(#timeline == #expected and #actions == #expected,
       "intro animation timeline contains every source-ordered service")
for index, action in ipairs(expected) do
    local event = timeline[index]
    assert(event.frame == "each" and event.action == action and
           type(event.args) == "table" and next(event.args) == nil,
           "intro animation timeline row " .. index)
    assert(actions[index] == action,
           "intro animation player order at service " .. index)
end

print("startup_title_intro_animation_timeline: 17/17")
