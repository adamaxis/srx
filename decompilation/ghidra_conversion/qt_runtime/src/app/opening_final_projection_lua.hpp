#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"
#include "opening_sequence_lua.hpp"
#include "opening_motion_lua.hpp"
#include "opening_persistent_lua.hpp"
#include "opening_schedule_lua.hpp"
#include "opening_late_lua.hpp"
#include "opening_stage_lua.hpp"
#include "opening_sweeps_lua.hpp"
#include "opening_overlay_lua.hpp"
#include "opening_timed_sprites_lua.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline std::optional<integration::OpeningIntroSpriteRequest> advance_opening_final_projection_lua(
    scripting::GameScriptRuntime& scripts, integration::OpeningIntroFinalProjectionState& state,
    const std::array<std::uint32_t, integration::kOpeningIntroFinalProjectionSpriteCount>& descriptors) {
    std::vector<std::int64_t> arguments{state.current_frame, state.animation_start_frame,
        state.next_event_frame, state.phase, state.sprite_descriptor, state.x};
    for (const auto descriptor : descriptors) {
        arguments.push_back(descriptor);
    }
    const auto result = scripts.call_integers("startup", "advance_title_intro_final_projection", arguments);
    if (!result || result->size() != 7U || (*result)[0] < 0 ||
        (*result)[0] > std::numeric_limits<std::uint16_t>::max() ||
        (*result)[1] < 0 ||
        (*result)[1] > static_cast<std::int64_t>(
                           integration::kOpeningIntroFinalProjectionSpriteCount) ||
        (*result)[2] < 0 ||
        (*result)[2] > std::numeric_limits<std::uint32_t>::max() ||
        (*result)[3] < 0 ||
        (*result)[3] > std::numeric_limits<std::uint16_t>::max() ||
        (*result)[4] < 0 ||
        (*result)[4] > std::numeric_limits<std::uint16_t>::max() ||
        (*result)[5] < 0 ||
        (*result)[5] > std::numeric_limits<std::uint16_t>::max() ||
        ((*result)[6] != 0 && (*result)[6] != 1)) {
        throw std::runtime_error(
            "startup Lua final projection result is unresolved: " +
            scripts.failure());
    }
    state.next_event_frame = static_cast<std::uint16_t>((*result)[0]);
    state.phase = static_cast<std::uint16_t>((*result)[1]);
    state.sprite_descriptor = static_cast<std::uint32_t>((*result)[2]);
    state.x = static_cast<std::uint16_t>((*result)[3]);
    if ((*result)[6] == 0) {
        return std::nullopt;
    }
    return integration::OpeningIntroSpriteRequest{state.sprite_descriptor, state.x,
        static_cast<std::uint16_t>((*result)[4]), static_cast<std::uint16_t>((*result)[5])};
}

inline std::vector<std::string> bind_opening_intro_lua_callbacks(
    scripting::GameScriptRuntime& scripts, integration::OpeningIntroCallbacks& callbacks) {
    bind_opening_intro_motion_lua_callbacks(scripts, callbacks.animation_children);
    bind_opening_intro_persistent_lua_callbacks(scripts, callbacks.animation_children);
    bind_opening_schedule_lua_callbacks(scripts, callbacks);
    bind_opening_late_lua_callbacks(scripts, callbacks);
    bind_opening_stage_lua_callbacks(scripts, callbacks);
    bind_opening_sweep_lua_callbacks(scripts, callbacks);
    const auto actions = scripts.string_list(
        "startup", "title_intro_animation_actions");
    if (!actions ||
        actions->size() != integration::kOpeningIntroAnimationServiceCount) {
        throw std::runtime_error(
            "startup Lua animation timeline is unresolved");
    }
    callbacks.advance_timed_sprites = opening_timed_sprite_lua_callback(scripts);
    callbacks.advance_final_projection = [&scripts](auto& state,
                                                     const auto& descriptors) {
        return advance_opening_final_projection_lua(scripts, state,
                                                    descriptors);
    };
    callbacks.advance_sequence = [&scripts](auto& state,
                                             const auto& descriptors) {
        return advance_opening_sequence_lua(scripts, state, descriptors);
    };
    callbacks.advance_overlay = [&scripts](auto& state,
                                            const auto& descriptors,
                                            const auto final_descriptor) {
        return advance_opening_overlay_lua(scripts, state, descriptors,
                                           final_descriptor);
    };
    callbacks.render_final_text_batch = [&scripts](const auto& render_text) {
        const auto assets = scripts.call_integers(
            "startup", "title_intro_final_text_assets", {});
        const auto destinations = scripts.call_integers(
            "startup", "title_intro_final_text_destinations", {});
        if (!assets || !destinations ||
            assets->size() != integration::kOpeningIntroFinalTextBatchCount ||
            destinations->size() != assets->size() || !render_text) {
            throw std::runtime_error(
                "startup Lua final intro text batch is unresolved: " +
                scripts.failure());
        }
        for (std::size_t index = 0U; index < assets->size(); ++index) {
            const auto asset = assets->at(index);
            const auto destination = destinations->at(index);
            if (asset < 0 ||
                asset > static_cast<std::int64_t>(
                            integration::OpeningIntroTextAsset::blank) ||
                destination < 0 ||
                destination > std::numeric_limits<std::uint16_t>::max()) {
                throw std::runtime_error(
                    "startup Lua final intro text row is invalid");
            }
            render_text({integration::opening_intro_text_handle(
                             static_cast<integration::OpeningIntroTextAsset>(asset)),
                         static_cast<std::uint16_t>(destination),
                         integration::kOpeningIntroFinalTextPaletteFlags});
        }
    };
    return *actions;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
