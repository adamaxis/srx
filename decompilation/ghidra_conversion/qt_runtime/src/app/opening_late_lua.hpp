#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

constexpr std::int64_t kOpeningLateScrollFadeMaximum = 0x78;

inline std::uint16_t opening_late_u16(const std::vector<std::int64_t>& values,
                                      const std::size_t index,
                                      const char* failure) {
    if (index >= values.size() || values[index] < 0 ||
        values[index] > std::numeric_limits<std::uint16_t>::max()) {
        throw std::runtime_error(failure);
    }
    return static_cast<std::uint16_t>(values[index]);
}

inline void opening_late_copy_colors(
    integration::OpeningIntroEntityColorState& state,
    const std::vector<std::int64_t>& values) {
    if (values.size() != integration::kOpeningIntroEntityColorCount *
                             integration::kOpeningIntroEntityColorWordCount) {
        throw std::runtime_error("startup Lua intro entity colors are unresolved");
    }
    for (std::size_t row = 0U; row < state.words.size(); ++row) {
        for (std::size_t column = 0U; column < state.words[row].size(); ++column) {
            state.words[row][column] = opening_late_u16(
                values, row * state.words[row].size() + column,
                "startup Lua intro entity color word is invalid");
        }
    }
}

inline std::vector<integration::OpeningIntroLateTextRow>
opening_late_text_rows(scripting::GameScriptRuntime& scripts,
                       const integration::OpeningIntroLateTextBatch batch,
                       const std::vector<std::uint32_t>& assets) {
    std::vector<std::int64_t> arguments{static_cast<std::int64_t>(batch)};
    for (const auto asset : assets) arguments.push_back(asset);
    const auto values = scripts.call_integers(
        "startup", "title_intro_late_text_batch", arguments);
    if (!values || values->size() != assets.size() * 3U) {
        throw std::runtime_error("startup Lua intro text rows are unresolved: " + scripts.failure());
    }
    std::vector<integration::OpeningIntroLateTextRow> rows;
    for (std::size_t index = 0U; index < assets.size(); ++index) {
        const auto asset = values->at(index * 3U);
        if (asset < 0 || asset > std::numeric_limits<std::uint32_t>::max()) {
            throw std::runtime_error("startup Lua intro text asset is invalid");
        }
        rows.push_back({static_cast<std::uint32_t>(asset),
                        opening_late_u16(*values, index * 3U + 1U,
                                         "startup Lua intro text destination is invalid"),
                        opening_late_u16(*values, index * 3U + 2U,
                                         "startup Lua intro text palette is invalid")});
    }
    return rows;
}

inline bool advance_opening_late_scroll_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroScrollState& state) {
    const auto values = scripts.call_integers(
        "startup", "advance_title_intro_scroll",
        {state.x_offset, state.transition_fill_started ? 1 : 0, state.dirty_flags});
    if (!values || values->size() != 4U ||
        values->at(0U) < std::numeric_limits<std::int16_t>::min() ||
        values->at(0U) > std::numeric_limits<std::int16_t>::max() ||
        (values->at(1U) != 0 && values->at(1U) != 1) ||
        values->at(2U) < 0 || values->at(2U) > std::numeric_limits<std::uint8_t>::max() ||
        (values->at(3U) != 0 && values->at(3U) != 1)) {
        throw std::runtime_error("startup Lua intro scroll advance is invalid: " + scripts.failure());
    }
    state.x_offset = static_cast<std::int16_t>(values->at(0U));
    state.transition_fill_started = values->at(1U) != 0;
    state.dirty_flags = static_cast<std::uint8_t>(values->at(2U));
    return values->at(3U) != 0;
}

inline bool advance_opening_late_scroll_fade_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroScrollState& state) {
    const auto values = scripts.call_integers(
        "startup", "advance_title_intro_scroll_fade",
        {state.x_offset, state.fade_counter, state.dirty_flags});
    if (!values || values->size() != 3U || values->at(0U) < 0 ||
        values->at(0U) > kOpeningLateScrollFadeMaximum || values->at(1U) < 0 ||
        values->at(1U) > std::numeric_limits<std::uint8_t>::max() ||
        (values->at(2U) != 0 && values->at(2U) != 1)) {
        throw std::runtime_error("startup Lua intro scroll fade is invalid: " + scripts.failure());
    }
    state.fade_counter = static_cast<std::uint16_t>(values->at(0U));
    state.dirty_flags = static_cast<std::uint8_t>(values->at(1U));
    return values->at(2U) != 0;
}

inline void reset_opening_late_landing_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroLandingState& state) {
    const auto values = scripts.call_integers("startup", "reset_title_intro_landing", {});
    if (!values || values->size() != 4U || values->at(0U) != 0 || values->at(1U) != 0) {
        throw std::runtime_error("startup Lua intro landing reset is invalid: " + scripts.failure());
    }
    state.phase = 0U;
    state.next_event_frame = 0U;
    state.x_accumulator = opening_late_u16(*values, 2U, "startup Lua landing x reset is invalid");
    state.y_accumulator = opening_late_u16(*values, 3U, "startup Lua landing y reset is invalid");
}

inline std::vector<std::int64_t> opening_late_animation_arguments(
    const integration::OpeningIntroAnimationServiceState& service,
    const integration::OpeningIntroPulseState& pulse,
    const std::array<std::uint32_t, integration::kOpeningIntroPulsePhaseCount>& descriptors,
    const integration::OpeningIntroLandingState& landing,
    const std::uint32_t movement, const std::uint32_t special) {
    std::vector<std::int64_t> arguments{
        pulse.current_frame, pulse.next_event_frame, pulse.phase,
        pulse.sprite_descriptor, pulse.x_offset, landing.animation_start_frame,
        landing.next_event_frame, landing.phase, landing.sprite_descriptor,
        landing.x_accumulator, landing.y_accumulator, movement, special,
        service.dirty_flags};
    for (const auto descriptor : descriptors) arguments.push_back(descriptor);
    return arguments;
}

inline std::vector<integration::OpeningIntroSpriteRequest>
apply_opening_late_animation_lua(
    const std::vector<std::int64_t>& values,
    integration::OpeningIntroAnimationServiceState& service,
    integration::OpeningIntroPulseState& pulse,
    integration::OpeningIntroLandingState& landing) {
    if (values.size() != 20U || (values[3U] != 0 && values[3U] != 1) ||
        values[1U] >= static_cast<std::int64_t>(integration::kOpeningIntroPulsePhaseCount) ||
        values[8U] > static_cast<std::int64_t>(integration::kOpeningIntroLandingPhaseCount) || (values[12U] != 0 && values[12U] != 1) ||
        (values[17U] != 0 && values[17U] != 1) ||
        (values[18U] != 0 && values[18U] != 1) || values[19U] < 0 ||
        values[19U] > std::numeric_limits<std::uint8_t>::max()) {
        throw std::runtime_error("startup Lua intro animation result is invalid");
    }
    pulse.next_event_frame = opening_late_u16(values, 0U, "startup Lua pulse deadline is invalid");
    pulse.phase = opening_late_u16(values, 1U, "startup Lua pulse phase is invalid");
    if (values[2U] < 0 || values[2U] > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error("startup Lua pulse sprite is invalid");
    pulse.sprite_descriptor = static_cast<std::uint32_t>(values[2U]);
    landing.next_event_frame = opening_late_u16(values, 7U, "startup Lua landing deadline is invalid");
    landing.phase = opening_late_u16(values, 8U, "startup Lua landing phase is invalid");
    if (values[9U] < 0 || values[9U] > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error("startup Lua landing sprite is invalid");
    landing.sprite_descriptor = static_cast<std::uint32_t>(values[9U]);
    landing.x_accumulator = opening_late_u16(values, 10U, "startup Lua landing x is invalid");
    landing.y_accumulator = opening_late_u16(values, 11U, "startup Lua landing y is invalid");
    service.scene_animation_enabled = values[17U] != 0;
    service.entity_record_pending = values[18U] != 0;
    service.dirty_flags = static_cast<std::uint8_t>(values[19U]);
    std::vector<integration::OpeningIntroSpriteRequest> requests;
    if (values[3U] != 0) requests.push_back({pulse.sprite_descriptor,
        opening_late_u16(values, 4U, "startup Lua pulse x is invalid"),
        opening_late_u16(values, 5U, "startup Lua pulse y is invalid"),
        opening_late_u16(values, 6U, "startup Lua pulse palette is invalid")});
    if (values[12U] != 0) {
        if (values[13U] < 0 || values[13U] > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error("startup Lua landing draw sprite is invalid");
        requests.push_back({static_cast<std::uint32_t>(values[13U]),
            opening_late_u16(values, 14U, "startup Lua landing draw x is invalid"),
            opening_late_u16(values, 15U, "startup Lua landing draw y is invalid"),
            opening_late_u16(values, 16U, "startup Lua landing palette is invalid")});
    }
    return requests;
}

inline std::vector<integration::OpeningIntroSpriteRequest>
advance_opening_late_animation_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroAnimationServiceState& service,
    integration::OpeningIntroPulseState& pulse,
    const std::array<std::uint32_t, integration::kOpeningIntroPulsePhaseCount>& descriptors,
    integration::OpeningIntroLandingState& landing,
    const std::uint32_t movement, const std::uint32_t special) {
    const auto arguments = opening_late_animation_arguments(
        service, pulse, descriptors, landing, movement, special);
    const auto values = scripts.call_integers(
        "startup", "advance_title_intro_late_animation", arguments);
    if (!values) throw std::runtime_error("startup Lua intro animation is unresolved: " + scripts.failure());
    return apply_opening_late_animation_lua(*values, service, pulse, landing);
}

inline void set_opening_late_entity_colors_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroEntityColorState& state,
    const std::size_t entity, const std::uint16_t value) {
    if (entity >= state.words.size()) return;
    std::vector<std::int64_t> arguments{static_cast<std::int64_t>(entity), value};
    for (const auto& row : state.words) for (const auto word : row) arguments.push_back(word);
    const auto values = scripts.call_integers("startup", "set_title_intro_entity_colors", arguments);
    if (!values) throw std::runtime_error("startup Lua entity color fill is unresolved: " + scripts.failure());
    opening_late_copy_colors(state, *values);
    state.dirty = true;
}

inline void step_opening_late_entity_colors_lua(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroEntityColorState& state,
    const std::size_t entity) {
    if (entity >= state.words.size()) return;
    std::vector<std::int64_t> arguments{static_cast<std::int64_t>(entity)};
    for (const auto& row : state.words) for (const auto word : row) arguments.push_back(word);
    const auto values = scripts.call_integers("startup", "step_title_intro_entity_colors", arguments);
    if (!values) throw std::runtime_error("startup Lua entity color step is unresolved: " + scripts.failure());
    opening_late_copy_colors(state, *values);
    state.dirty = true;
}

inline void bind_opening_late_lua_callbacks(
    scripting::GameScriptRuntime& scripts,
    integration::OpeningIntroCallbacks& callbacks) {
    auto& late = callbacks.late_intro;
    late.render_text_batch = [&scripts](auto batch, const auto& assets) {
        return opening_late_text_rows(scripts, batch, assets);
    };
    late.advance_scroll = [&scripts](auto& state) {
        return advance_opening_late_scroll_lua(scripts, state);
    };
    late.advance_scroll_fade = [&scripts](auto& state) {
        return advance_opening_late_scroll_fade_lua(scripts, state);
    };
    late.reset_landing = [&scripts](auto& state) {
        reset_opening_late_landing_lua(scripts, state);
    };
    late.advance_animation = [&scripts](auto& service, auto& pulse,
                                         const auto& descriptors, auto& landing,
                                         const auto movement, const auto special) {
        return advance_opening_late_animation_lua(
            scripts, service, pulse, descriptors, landing, movement, special);
    };
    late.set_entity_colors = [&scripts](auto& state, const auto entity,
                                        const auto value) {
        set_opening_late_entity_colors_lua(scripts, state, entity, value);
    };
    late.step_entity_colors = [&scripts](auto& state, const auto entity) {
        step_opening_late_entity_colors_lua(scripts, state, entity);
    };
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
