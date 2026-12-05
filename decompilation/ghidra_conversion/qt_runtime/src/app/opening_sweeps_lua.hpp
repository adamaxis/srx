#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline std::uint16_t opening_sweep_u16(const std::vector<std::int64_t>& values,
                                       const std::size_t index) {
    if (index >= values.size() || values[index] < 0 ||
        values[index] > std::numeric_limits<std::uint16_t>::max())
        throw std::runtime_error("startup Lua sweep word is invalid");
    return static_cast<std::uint16_t>(values[index]);
}

inline std::uint32_t opening_sweep_u32(const std::vector<std::int64_t>& values,
                                       const std::size_t index) {
    if (index >= values.size() || values[index] < 0 ||
        values[index] > std::numeric_limits<std::uint32_t>::max())
        throw std::runtime_error("startup Lua sweep descriptor is invalid");
    return static_cast<std::uint32_t>(values[index]);
}

inline void reset_opening_sweep_lua(scripting::GameScriptRuntime& scripts,
                                    integration::OpeningIntroSweepState& state) {
    const auto values = scripts.call_integers("startup", "reset_title_intro_sweep", {});
    if (!values || values->size() != 2U)
        throw std::runtime_error("startup Lua sweep reset is unresolved: " + scripts.failure());
    state.next_event_frame = opening_sweep_u16(*values, 0U);
    state.phase = opening_sweep_u16(*values, 1U);
}

inline std::optional<integration::OpeningIntroSpriteRequest> advance_opening_sweep_lua(
    scripting::GameScriptRuntime& scripts, const integration::OpeningIntroSweepKind kind,
    integration::OpeningIntroSweepState& state,
    const std::vector<std::uint32_t>& descriptors) {
    std::vector<std::int64_t> arguments{static_cast<std::int64_t>(kind),
        state.current_frame, state.next_event_frame, state.phase,
        state.sprite_descriptor, state.current_x, state.base_y, state.target_x};
    for (const auto descriptor : descriptors) arguments.push_back(descriptor);
    const auto values = scripts.call_integers(
        "startup", "advance_title_intro_sweep", arguments);
    if (!values || values->size() != 11U || values->at(6U) < 0 || values->at(6U) > 1)
        throw std::runtime_error("startup Lua sweep frame is unresolved: " + scripts.failure());
    state.next_event_frame = opening_sweep_u16(*values, 0U);
    state.phase = opening_sweep_u16(*values, 1U);
    state.sprite_descriptor = opening_sweep_u32(*values, 2U);
    state.current_x = opening_sweep_u16(*values, 3U);
    state.base_y = opening_sweep_u16(*values, 4U);
    state.target_x = opening_sweep_u16(*values, 5U);
    if (values->at(6U) == 0) return std::nullopt;
    return integration::OpeningIntroSpriteRequest{
        opening_sweep_u32(*values, 7U), opening_sweep_u16(*values, 8U),
        opening_sweep_u16(*values, 9U), opening_sweep_u16(*values, 10U)};
}

template <std::size_t Count>
inline std::vector<std::uint32_t> opening_sweep_descriptors(
    const std::array<std::uint32_t, Count>& descriptors) {
    return std::vector<std::uint32_t>(descriptors.begin(), descriptors.end());
}

inline void bind_opening_sweep_lua_callbacks(
    scripting::GameScriptRuntime& scripts, integration::OpeningIntroCallbacks& callbacks) {
    auto& sweep = callbacks.sweeps;
    sweep.reset = [&scripts](auto& state) { reset_opening_sweep_lua(scripts, state); };
    sweep.advance_targeted = [&scripts](auto& state, const auto& descriptors) {
        return advance_opening_sweep_lua(scripts, integration::OpeningIntroSweepKind::targeted,
                                         state, opening_sweep_descriptors(descriptors));
    };
    sweep.advance_linear = [&scripts](auto& state, const auto& descriptors, const auto kind) {
        return advance_opening_sweep_lua(scripts, kind, state,
                                         opening_sweep_descriptors(descriptors));
    };
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
