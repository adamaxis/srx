#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline bool opening_intro_word(const std::int64_t value) {
    return value >= 0 && value <= std::numeric_limits<std::uint16_t>::max();
}

inline void reset_opening_intro_motion_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroMotionState& state) {
    const auto values = scripts.call_integers("startup", "reset_title_intro_motion", {});
    if (!values || values->size() != 2U || !opening_intro_word(values->at(0U)) ||
        !opening_intro_word(values->at(1U))) {
        throw std::runtime_error("startup Lua intro motion reset is unresolved: " + scripts.failure());
    }
    state.next_event_frame = static_cast<std::uint16_t>(values->at(0U));
    state.phase = static_cast<std::uint16_t>(values->at(1U));
}

inline void control_opening_intro_dual_sprites_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroDualSpriteState& state,
    const integration::OpeningIntroDualSpriteControl action) {
    const auto values = scripts.call_integers("startup", "control_title_intro_dual_sprites",
        {static_cast<std::int64_t>(action), state.next_event_frame, state.phase,
         state.active ? 1 : 0});
    if (!values || values->size() != 3U || !opening_intro_word(values->at(0U)) ||
        !opening_intro_word(values->at(1U)) ||
        (values->at(2U) != 0 && values->at(2U) != 1)) {
        throw std::runtime_error("startup Lua dual sprite control is unresolved: " + scripts.failure());
    }
    state.next_event_frame = static_cast<std::uint16_t>(values->at(0U));
    state.phase = static_cast<std::uint16_t>(values->at(1U));
    state.active = values->at(2U) != 0;
}

inline std::optional<integration::OpeningIntroSpriteRequest>
advance_opening_intro_motion_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroMotionState& state,
    const std::array<std::uint32_t, integration::kOpeningIntroMotionSpriteCount>& sprites,
    const std::uint16_t scroll) {
    std::vector<std::int64_t> arguments{
        state.current_frame, state.animation_start_frame, state.next_event_frame,
        state.phase, state.sprite_descriptor, state.position, state.position_step,
        scroll};
    for (const auto sprite : sprites) arguments.push_back(sprite);
    const auto values = scripts.call_integers("startup", "advance_title_intro_motion", arguments);
    if (!values || values->size() != 9U || !opening_intro_word(values->at(0U)) ||
        !opening_intro_word(values->at(1U)) ||
        values->at(1U) > static_cast<std::int64_t>(integration::kOpeningIntroMotionSpriteCount) ||
        values->at(2U) < 0 || values->at(2U) > std::numeric_limits<std::uint32_t>::max() ||
        !opening_intro_word(values->at(3U)) || !opening_intro_word(values->at(4U)) ||
        values->at(5U) < 0 || values->at(5U) > 2) {
        throw std::runtime_error("startup Lua intro motion state is invalid: " + scripts.failure());
    }
    for (std::size_t index = 6U; index < values->size(); ++index) {
        if (!opening_intro_word(values->at(index))) {
            throw std::runtime_error("startup Lua intro motion request is invalid");
        }
    }
    state.next_event_frame = static_cast<std::uint16_t>(values->at(0U));
    state.phase = static_cast<std::uint16_t>(values->at(1U));
    state.sprite_descriptor = static_cast<std::uint32_t>(values->at(2U));
    state.position = static_cast<std::uint16_t>(values->at(3U));
    state.position_step = static_cast<std::uint16_t>(values->at(4U));
    if (values->at(5U) != 1) return std::nullopt;
    return integration::OpeningIntroSpriteRequest{
        state.sprite_descriptor, static_cast<std::uint16_t>(values->at(6U)),
        static_cast<std::uint16_t>(values->at(7U)),
        static_cast<std::uint16_t>(values->at(8U))};
}

inline std::optional<std::array<integration::OpeningIntroSpriteRequest, 2>>
advance_opening_intro_dual_sprites_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroDualSpriteState& state,
    const std::array<std::uint32_t, integration::kOpeningIntroDualSpriteCount>& sprites) {
    std::vector<std::int64_t> arguments{state.current_frame, state.next_event_frame,
        state.phase, state.left_sprite_descriptor, state.right_sprite_descriptor,
        state.active ? 1 : 0};
    for (const auto sprite : sprites) arguments.push_back(sprite);
    const auto values = scripts.call_integers("startup", "advance_title_intro_dual_sprites", arguments);
    if (!values || values->size() != 12U || !opening_intro_word(values->at(0U)) ||
        !opening_intro_word(values->at(1U)) ||
        values->at(1U) > static_cast<std::int64_t>(integration::kOpeningIntroDualSpritePhaseCount) ||
        values->at(2U) < 0 || values->at(2U) > std::numeric_limits<std::uint32_t>::max() ||
        values->at(3U) < 0 || values->at(3U) > std::numeric_limits<std::uint32_t>::max() ||
        (values->at(4U) != 0 && values->at(4U) != 1) ||
        (values->at(5U) != 0 && values->at(5U) != 1)) {
        throw std::runtime_error("startup Lua dual sprite state is invalid: " + scripts.failure());
    }
    for (std::size_t index = 6U; index < values->size(); ++index) {
        if (!opening_intro_word(values->at(index))) {
            throw std::runtime_error("startup Lua dual sprite request is invalid");
        }
    }
    state.next_event_frame = static_cast<std::uint16_t>(values->at(0U));
    state.phase = static_cast<std::uint16_t>(values->at(1U));
    state.left_sprite_descriptor = static_cast<std::uint32_t>(values->at(2U));
    state.right_sprite_descriptor = static_cast<std::uint32_t>(values->at(3U));
    state.active = values->at(4U) != 0;
    if (values->at(5U) == 0) return std::nullopt;
    return std::array<integration::OpeningIntroSpriteRequest, 2>{{
        {state.left_sprite_descriptor, static_cast<std::uint16_t>(values->at(6U)),
         static_cast<std::uint16_t>(values->at(7U)), static_cast<std::uint16_t>(values->at(8U))},
        {state.right_sprite_descriptor, static_cast<std::uint16_t>(values->at(9U)),
         static_cast<std::uint16_t>(values->at(10U)), static_cast<std::uint16_t>(values->at(11U))}}};
}

inline void bind_opening_intro_motion_lua_callbacks(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroAnimationChildCallbacks& callbacks) {
    callbacks.reset_motion = [&scripts](auto& state) { reset_opening_intro_motion_lua(scripts, state); };
    callbacks.advance_motion = [&scripts](auto& state, const auto& sprites, const auto scroll) {
        return advance_opening_intro_motion_lua(scripts, state, sprites, scroll);
    };
    callbacks.reset_dual_sprites = [&scripts](auto& state) {
        control_opening_intro_dual_sprites_lua(scripts, state, integration::OpeningIntroDualSpriteControl::reset);
    };
    callbacks.stop_dual_sprites = [&scripts](auto& state) {
        control_opening_intro_dual_sprites_lua(scripts, state, integration::OpeningIntroDualSpriteControl::stop);
    };
    callbacks.advance_dual_sprites = [&scripts](auto& state, const auto& sprites) {
        return advance_opening_intro_dual_sprites_lua(scripts, state, sprites);
    };
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
