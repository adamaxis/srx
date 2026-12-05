#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline std::vector<std::string> opening_intro_animation_service_order(scripting::GameScriptRuntime& scripts) {
    const auto actions = scripts.string_list("startup", "title_intro_animation_actions");
    if (!actions || actions->size() != integration::kOpeningIntroAnimationServiceCount) {
        throw std::runtime_error("startup Lua animation timeline is unresolved");
    }
    return *actions;
}
inline std::optional<TitleIntroPositionedSpriteRequest>
advance_opening_timed_sprites_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroTimedSpriteState& state,
    const std::array<std::uint32_t,
                     integration::kOpeningIntroTimedSpriteCount>& descriptors) {
    std::vector<std::int64_t> arguments{
        state.current_frame, state.next_event_frame, state.descriptor_index,
        state.current_sprite_descriptor};
    for (const auto descriptor : descriptors) {
        arguments.push_back(descriptor);
    }
    const auto result = scripts.call_integers(
        "startup", "advance_title_intro_timed_sprites", arguments);
    if (!result || result->size() != 4U || (*result)[0] < 0 ||
        (*result)[0] > std::numeric_limits<std::uint16_t>::max() ||
        (*result)[1] < 0 ||
        (*result)[1] > static_cast<std::int64_t>(
                           integration::kOpeningIntroTimedSpriteCount) ||
        (*result)[2] < 0 ||
        (*result)[2] > std::numeric_limits<std::uint32_t>::max() ||
        ((*result)[3] != 0 && (*result)[3] != 1)) {
        throw std::runtime_error("startup Lua timed sprite advance result is unresolved: " + scripts.failure());
    }
    state.next_event_frame = static_cast<std::uint16_t>((*result)[0]);
    state.descriptor_index = static_cast<std::uint16_t>((*result)[1]);
    state.current_sprite_descriptor =
        static_cast<std::uint32_t>((*result)[2]);
    if ((*result)[3] == 0) {
        return std::nullopt;
    }
    return TitleIntroPositionedSpriteRequest{
        state.current_sprite_descriptor, state.x, state.y, 0x6000U};
}

inline std::function<std::optional<TitleIntroPositionedSpriteRequest>(
    integration::OpeningIntroTimedSpriteState&,
    const std::array<std::uint32_t,
                     integration::kOpeningIntroTimedSpriteCount>&)>
opening_timed_sprite_lua_callback(scripting::GameScriptRuntime& scripts) {
    return [&scripts](auto& state, const auto& descriptors) {
        return advance_opening_timed_sprites_lua(scripts, state, descriptors);
    };
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
