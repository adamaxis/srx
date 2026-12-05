#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline std::int64_t opening_schedule_kind(
    const integration::OpeningIntroScheduleKind kind) {
    return static_cast<std::int64_t>(kind);
}

inline void reset_opening_schedule_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroScheduleState& state,
    const integration::OpeningIntroScheduleKind kind) {
    const auto values = scripts.call_integers(
        "startup", "reset_title_intro_schedule", {opening_schedule_kind(kind)});
    if (!values || values->size() != 2U || values->at(0U) != 0 ||
        values->at(1U) < 0 || values->at(1U) > std::numeric_limits<std::int32_t>::max()) {
        throw std::runtime_error("startup Lua intro schedule reset is unresolved: " + scripts.failure());
    }
    state.current_entry = 0U;
    state.countdown = static_cast<std::int32_t>(values->at(1U));
}

inline integration::OpeningIntroScheduleAdvance advance_opening_schedule_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroScheduleState& state,
    const integration::OpeningIntroScheduleKind kind) {
    const auto values = scripts.call_integers("startup", "advance_title_intro_schedule",
        {state.current_entry, state.countdown, opening_schedule_kind(kind)});
    if (!values || values->size() != 4U || values->at(0U) < 0 ||
        values->at(0U) > std::numeric_limits<std::uint16_t>::max() ||
        values->at(1U) < std::numeric_limits<std::int32_t>::min() ||
        values->at(1U) > std::numeric_limits<std::int32_t>::max() ||
        values->at(2U) < 0 || values->at(2U) > 6 ||
        (values->at(3U) != 0 && values->at(3U) != 1)) {
        throw std::runtime_error("startup Lua intro schedule result is invalid: " + scripts.failure());
    }
    state.current_entry = static_cast<std::uint16_t>(values->at(0U));
    state.countdown = static_cast<std::int32_t>(values->at(1U));
    return {static_cast<integration::OpeningIntroScheduleAction>(values->at(2U)),
            values->at(3U) != 0};
}

inline void bind_opening_schedule_lua_callbacks(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroCallbacks& callbacks) {
    callbacks.reset_schedule = [&scripts](auto& state, const auto kind) {
        reset_opening_schedule_lua(scripts, state, kind);
    };
    callbacks.advance_schedule = [&scripts](auto& state, const auto kind) {
        return advance_opening_schedule_lua(scripts, state, kind);
    };
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
