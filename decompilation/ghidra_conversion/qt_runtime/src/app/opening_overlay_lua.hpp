#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline integration::OpeningIntroOverlayResult advance_opening_overlay_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroOverlayState& state,
    const std::array<std::uint32_t,
                     integration::kOpeningIntroOverlayPhaseCount>& descriptors,
    const std::uint32_t final_descriptor) {
    std::vector<std::int64_t> arguments{
        state.current_frame, state.animation_start_frame,
        state.next_sprite_frame, state.phase_index, state.scroll_accumulator,
        state.horizontal_scroll, state.dirty_flags};
    for (const auto descriptor : descriptors) arguments.push_back(descriptor);
    arguments.push_back(final_descriptor);
    const auto values = scripts.call_integers(
        "startup", "advance_title_intro_overlay", arguments);
    if (!values || values->size() != 17U) {
        throw std::runtime_error("startup Lua intro overlay result is unresolved: " +
                                 scripts.failure());
    }
    const auto word = [](const std::int64_t value) {
        return value >= 0 && value <= std::numeric_limits<std::uint16_t>::max();
    };
    const auto flag = [](const std::int64_t value) {
        return value == 0 || value == 1;
    };
    if (!word(values->at(0U)) || !word(values->at(1U)) ||
        values->at(1U) >= static_cast<std::int64_t>(
                              integration::kOpeningIntroOverlayPhaseCount) ||
        !word(values->at(2U)) || !word(values->at(3U)) ||
        !flag(values->at(4U)) || values->at(5U) < 0 || values->at(5U) > 255 ||
        values->at(6U) < 0 || values->at(6U) > 2 || values->at(7U) < 0 ||
        values->at(7U) > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("startup Lua intro overlay state is invalid");
    }
    for (std::size_t index = 8U; index <= 14U; ++index) {
        if (!word(values->at(index))) {
            throw std::runtime_error("startup Lua intro overlay data is invalid");
        }
    }
    if (!flag(values->at(15U)) || !flag(values->at(16U))) {
        throw std::runtime_error("startup Lua intro overlay flags are invalid");
    }
    state.next_sprite_frame = static_cast<std::uint16_t>(values->at(0U));
    state.phase_index = static_cast<std::uint16_t>(values->at(1U));
    state.scroll_accumulator = static_cast<std::uint16_t>(values->at(2U));
    state.horizontal_scroll = static_cast<std::uint16_t>(values->at(3U));
    state.horizontal_scroll_written = values->at(4U) != 0;
    state.dirty_flags = static_cast<std::uint8_t>(values->at(5U));
    return {static_cast<integration::OpeningIntroOverlayAction>(values->at(6U)),
            static_cast<std::uint32_t>(values->at(7U)),
            static_cast<std::uint16_t>(values->at(8U)),
            static_cast<std::uint16_t>(values->at(9U)),
            static_cast<std::uint16_t>(values->at(10U)),
            static_cast<std::uint16_t>(values->at(11U)),
            static_cast<std::uint16_t>(values->at(12U)),
            static_cast<std::uint16_t>(values->at(13U)),
            static_cast<std::uint16_t>(values->at(14U)),
            values->at(15U) != 0, values->at(16U) != 0};
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
