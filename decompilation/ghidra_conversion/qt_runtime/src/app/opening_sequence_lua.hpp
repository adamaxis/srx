#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline integration::OpeningIntroSequenceResult advance_opening_sequence_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroSequenceState& state,
    const std::array<std::uint32_t,
                     integration::kOpeningIntroSequencePhaseCount>& descriptors) {
    std::vector<std::int64_t> arguments{
        state.current_frame, state.next_event_frame, state.stage};
    for (const auto descriptor : descriptors) arguments.push_back(descriptor);
    const auto values = scripts.call_integers(
        "startup", "advance_title_intro_sequence", arguments);
    if (!values || values->size() != 16U) {
        throw std::runtime_error("startup Lua intro sequence result is unresolved: " +
                                 scripts.failure());
    }
    const auto word = [](const std::int64_t value) {
        return value >= 0 && value <= std::numeric_limits<std::uint16_t>::max();
    };
    const auto action = [](const std::int64_t value) {
        return value >= static_cast<std::int64_t>(
                            integration::OpeningIntroSequenceAction::none) &&
               value <= static_cast<std::int64_t>(
                            integration::OpeningIntroSequenceAction::final_overlay);
    };
    if (!word(values->at(0U)) || !word(values->at(1U)) ||
        !action(values->at(2U)) || !action(values->at(3U)) ||
        values->at(4U) < 0 ||
        values->at(4U) > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("startup Lua intro sequence state is invalid");
    }
    for (std::size_t index = 5U; index < values->size(); ++index) {
        if (!word(values->at(index))) {
            throw std::runtime_error("startup Lua intro sequence data is invalid");
        }
    }
    state.next_event_frame = static_cast<std::uint16_t>(values->at(0U));
    state.stage = static_cast<std::uint16_t>(values->at(1U));
    return {static_cast<integration::OpeningIntroSequenceAction>(values->at(2U)),
            static_cast<integration::OpeningIntroSequenceAction>(values->at(3U)),
            static_cast<std::uint32_t>(values->at(4U)),
            static_cast<std::uint16_t>(values->at(5U)),
            static_cast<std::uint16_t>(values->at(6U)),
            static_cast<std::uint16_t>(values->at(7U)),
            static_cast<std::uint16_t>(values->at(8U)),
            static_cast<std::uint16_t>(values->at(9U)),
            static_cast<std::uint16_t>(values->at(10U)),
            static_cast<std::uint16_t>(values->at(11U)),
            static_cast<std::uint16_t>(values->at(12U)),
            static_cast<std::uint16_t>(values->at(13U)),
            static_cast<std::uint16_t>(values->at(14U)),
            static_cast<std::uint16_t>(values->at(15U))};
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
