#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"
#include "opening_motion_lua.hpp"

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline void reset_opening_intro_persistent_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroPersistentState& state) {
    const auto values = scripts.call_integers(
        "startup", "reset_title_intro_persistent_sequence", {});
    if (!values || values->size() != 2U || !opening_intro_word(values->at(0U)) ||
        !opening_intro_word(values->at(1U))) {
        throw std::runtime_error("startup Lua persistent intro reset is unresolved: " + scripts.failure());
    }
    state.next_event_frame = static_cast<std::uint16_t>(values->at(0U));
    state.stage = static_cast<std::uint16_t>(values->at(1U));
}

inline integration::OpeningIntroPersistentFrame advance_opening_intro_persistent_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroPersistentState& state,
    const std::array<std::uint32_t,
                     integration::kOpeningIntroPersistentPhaseCount>& sprites) {
    using Action = integration::OpeningIntroPersistentActionKind;
    using Outcome = integration::OpeningIntroPersistentOutcome;
    std::vector<std::int64_t> arguments{state.current_frame, state.next_event_frame,
        state.stage, state.current_sprite_descriptor};
    for (const auto sprite : sprites) arguments.push_back(sprite);
    const auto values = scripts.call_integers(
        "startup", "advance_title_intro_persistent_sequence", arguments);
    if (!values || values->size() != 18U || !opening_intro_word(values->at(0U)) ||
        !opening_intro_word(values->at(1U)) ||
        values->at(1U) > std::numeric_limits<std::uint16_t>::max() ||
        values->at(2U) < 0 || values->at(2U) > std::numeric_limits<std::uint32_t>::max() ||
        values->at(3U) < static_cast<int>(Outcome::no_op) ||
        values->at(3U) > static_cast<int>(Outcome::final) ||
        values->at(4U) < 0 || values->at(4U) > 2 ||
        (values->at(13U) != 0 && values->at(13U) != 1) ||
        values->at(14U) < 0 || values->at(14U) > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("startup Lua persistent intro state is invalid: " + scripts.failure());
    }
    integration::OpeningIntroPersistentFrame frame;
    state.next_event_frame = static_cast<std::uint16_t>(values->at(0U));
    state.stage = static_cast<std::uint16_t>(values->at(1U));
    state.current_sprite_descriptor = static_cast<std::uint32_t>(values->at(2U));
    frame.outcome = static_cast<Outcome>(values->at(3U));
    frame.action_count = static_cast<std::uint8_t>(values->at(4U));
    for (std::size_t index = 0U; index < frame.action_count; ++index) {
        const auto offset = 5U + index * 4U;
        const auto action = values->at(offset);
        if (action < 1 || action > 5) throw std::runtime_error("startup Lua persistent intro action is invalid");
        for (std::size_t value = 1U; value < 4U; ++value) {
            if (!opening_intro_word(values->at(offset + value))) {
                throw std::runtime_error("startup Lua persistent intro action operand is invalid");
            }
        }
        frame.actions[index] = {static_cast<Action>(action - 1),
            static_cast<std::uint16_t>(values->at(offset + 1U)),
            static_cast<std::uint16_t>(values->at(offset + 2U)),
            static_cast<std::uint16_t>(values->at(offset + 3U))};
    }
    if (values->at(15U) < 0 || values->at(15U) > std::numeric_limits<std::uint16_t>::max() ||
        values->at(16U) < 0 || values->at(16U) > std::numeric_limits<std::uint16_t>::max() ||
        values->at(17U) < 0 || values->at(17U) > std::numeric_limits<std::uint16_t>::max()) {
        throw std::runtime_error("startup Lua persistent intro sprite request is invalid");
    }
    if (values->at(13U) != 0) {
        frame.sprite = integration::OpeningIntroSpriteRequest{state.current_sprite_descriptor,
            static_cast<std::uint16_t>(values->at(15U)),
            static_cast<std::uint16_t>(values->at(16U)),
            static_cast<std::uint16_t>(values->at(17U))};
    }
    return frame;
}

inline void bind_opening_intro_persistent_lua_callbacks(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroAnimationChildCallbacks& callbacks) {
    callbacks.reset_persistent_sequence = [&scripts](auto& state) {
        reset_opening_intro_persistent_lua(scripts, state);
    };
    callbacks.advance_persistent_sequence = [&scripts](auto& state, const auto& sprites) {
        return advance_opening_intro_persistent_lua(scripts, state, sprites);
    };
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
