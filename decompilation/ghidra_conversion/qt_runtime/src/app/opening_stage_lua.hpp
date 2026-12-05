#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline std::uint16_t opening_stage_u16(const std::vector<std::int64_t>& values,
                                       const std::size_t index) {
    if (index >= values.size() || values[index] < 0 ||
        values[index] > std::numeric_limits<std::uint16_t>::max()) {
        throw std::runtime_error("startup Lua stage word is invalid");
    }
    return static_cast<std::uint16_t>(values[index]);
}

inline std::uint32_t opening_stage_u32(const std::vector<std::int64_t>& values,
                                       const std::size_t index) {
    if (index >= values.size() || values[index] < 0 ||
        values[index] > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("startup Lua stage descriptor is invalid");
    }
    return static_cast<std::uint32_t>(values[index]);
}

inline std::vector<integration::OpeningIntroTextRow> opening_stage_text_rows(
    scripting::GameScriptRuntime& scripts,
    const std::array<std::uint32_t, integration::kOpeningIntroStageTextCount>& assets) {
    std::vector<std::int64_t> arguments(assets.begin(), assets.end());
    const auto values = scripts.call_integers(
        "startup", "title_intro_stage_text_batch", arguments);
    if (!values || values->size() != assets.size() * 3U) {
        throw std::runtime_error("startup Lua stage text rows are unresolved: " + scripts.failure());
    }
    std::vector<integration::OpeningIntroTextRow> rows;
    for (std::size_t index = 0U; index < assets.size(); ++index) {
        if (opening_stage_u32(*values, index * 3U) != assets[index]) {
            throw std::runtime_error("startup Lua stage text asset changed");
        }
        rows.push_back({assets[index], opening_stage_u16(*values, index * 3U + 1U),
                        opening_stage_u16(*values, index * 3U + 2U)});
    }
    return rows;
}

inline void reset_opening_stage_projection_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroStageProjectionState& state) {
    const auto values = scripts.call_integers(
        "startup", "reset_title_intro_stage_projection", {});
    if (!values || values->size() != 2U) {
        throw std::runtime_error("startup Lua stage projection reset is unresolved");
    }
    state.x_accumulator = opening_stage_u16(*values, 0U);
    state.y_accumulator = opening_stage_u16(*values, 1U);
}

inline void reset_opening_stage_timed_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroStageTimedState& state) {
    const auto values = scripts.call_integers(
        "startup", "reset_title_intro_stage_timed_sprites", {});
    if (!values || values->size() != 2U) {
        throw std::runtime_error("startup Lua stage timed reset is unresolved");
    }
    state.next_event_frame = opening_stage_u16(*values, 0U);
    state.phase = opening_stage_u16(*values, 1U);
}

inline std::vector<std::int64_t> opening_stage_frame_arguments(
    const integration::OpeningIntroStageFrameState& frame,
    const integration::OpeningIntroStageTimedState& timed,
    const integration::OpeningIntroStageProjectionState& projection,
    const std::array<std::uint32_t, integration::kOpeningIntroStageTimedPhaseCount>& sprites,
    const std::uint32_t base_sprite, const std::uint32_t moving_sprite) {
    std::vector<std::int64_t> arguments{
        timed.current_frame, timed.animation_start_frame, timed.next_event_frame,
        timed.phase, timed.current_sprite_descriptor, timed.x, timed.y,
        projection.x_accumulator, projection.y_accumulator, frame.dirty_flags,
        base_sprite, moving_sprite};
    for (const auto sprite : sprites) arguments.push_back(sprite);
    return arguments;
}

inline std::vector<integration::OpeningIntroSpriteRequest> advance_opening_stage_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroStageFrameState& frame,
    integration::OpeningIntroStageTimedState& timed,
    integration::OpeningIntroStageProjectionState& projection,
    const std::array<std::uint32_t, integration::kOpeningIntroStageTimedPhaseCount>& sprites,
    const std::uint32_t base_sprite, const std::uint32_t moving_sprite) {
    const auto values = scripts.call_integers(
        "startup", "advance_title_intro_stage_frame",
        opening_stage_frame_arguments(frame, timed, projection, sprites,
                                      base_sprite, moving_sprite));
    if (!values || values->size() < 11U || values->at(8U) > 1 ||
        values->at(10U) < 0 || values->at(10U) > 3 ||
        values->size() != 11U + static_cast<std::size_t>(values->at(10U)) * 4U) {
        throw std::runtime_error("startup Lua stage frame is unresolved: " + scripts.failure());
    }
    timed.next_event_frame = opening_stage_u16(*values, 0U);
    timed.phase = opening_stage_u16(*values, 1U);
    timed.current_sprite_descriptor = opening_stage_u32(*values, 2U);
    timed.x = opening_stage_u16(*values, 3U);
    timed.y = opening_stage_u16(*values, 4U);
    projection.x_accumulator = opening_stage_u16(*values, 5U);
    projection.y_accumulator = opening_stage_u16(*values, 6U);
    frame.scene_mode = opening_stage_u16(*values, 7U);
    frame.entity_record_pending = values->at(8U) != 0;
    if (values->at(9U) < 0 || values->at(9U) > std::numeric_limits<std::uint8_t>::max())
        throw std::runtime_error("startup Lua stage dirty flags are invalid");
    frame.dirty_flags = static_cast<std::uint8_t>(values->at(9U));
    std::vector<integration::OpeningIntroSpriteRequest> requests;
    for (std::size_t index = 0U; index < static_cast<std::size_t>(values->at(10U)); ++index) {
        const auto offset = 11U + index * 4U;
        requests.push_back({opening_stage_u32(*values, offset),
                            opening_stage_u16(*values, offset + 1U),
                            opening_stage_u16(*values, offset + 2U),
                            opening_stage_u16(*values, offset + 3U)});
    }
    return requests;
}

inline std::vector<std::uint16_t> opening_stage_service_steps_lua(
    scripting::GameScriptRuntime& scripts, const std::uint16_t current,
    const std::uint16_t start) {
    const auto values = scripts.call_integers(
        "startup", "title_intro_stage_service_steps", {current, start});
    if (!values || values->size() != 1U || values->front() < 0 || values->front() > 4) {
        throw std::runtime_error("startup Lua stage service cadence is unresolved");
    }
    std::vector<std::uint16_t> steps;
    for (std::int64_t index = 0; index < values->front(); ++index)
        steps.push_back(static_cast<std::uint16_t>(index));
    return steps;
}

inline void bind_opening_stage_lua_callbacks(
    scripting::GameScriptRuntime& scripts, integration::OpeningIntroCallbacks& callbacks) {
    auto& stage = callbacks.stage_intro;
    stage.render_text_batch = [&scripts](const auto& assets) {
        return opening_stage_text_rows(scripts, assets);
    };
    stage.reset_projection = [&scripts](auto& state) {
        reset_opening_stage_projection_lua(scripts, state);
    };
    stage.reset_timed_sprites = [&scripts](auto& state) {
        reset_opening_stage_timed_lua(scripts, state);
    };
    stage.advance_frame = [&scripts](auto& frame, auto& timed, auto& projection,
                                     const auto& sprites, const auto base, const auto moving) {
        return advance_opening_stage_lua(scripts, frame, timed, projection,
                                         sprites, base, moving);
    };
    stage.service_steps = [&scripts](const auto current, const auto start) {
        return opening_stage_service_steps_lua(scripts, current, start);
    };
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
