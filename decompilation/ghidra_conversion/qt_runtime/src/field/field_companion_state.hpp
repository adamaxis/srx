#pragma once

#include "shadowrun_ghidra/field/scene_profile_conversion.hpp"

#include <cstdint>
#include <string>

namespace shadowrun::ghidra_conversion::qt_runtime {

struct FieldCompanionPresentation {
    bool initialized = false;
    SceneRunnerPosition world_position{};
    SceneRunnerPosition target_position{};
    std::uint16_t heading = 0x8000U;
    std::uint8_t direction = 4U;
    bool flip_x = false;
    std::int16_t think_timer = 0;
    std::string animation_id = "idle";
    std::uint8_t animation_frame = 0U;
    std::uint8_t animation_tick = 0U;
    std::int16_t action_cooldown = 0;
    std::string combat_target_id{};
};

} // namespace shadowrun::ghidra_conversion::qt_runtime
