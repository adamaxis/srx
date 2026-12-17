#pragma once

#include "shadowrun_ghidra/integration/startup_integration_conversion.hpp"
#include "shadowrun_ghidra/core/random_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"
#include "title_loop_services_lua.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline constexpr std::size_t kPreTitleScrollScriptBatch = 64U;

enum class TitleSetupActionId : std::int64_t {
    prepare_scene_resources = 1,
    load_title_resources = 2,
    load_title_font = 3,
    advance_palette = 4,
};

enum class TitleTextActionId : std::int64_t {
    prompt_variant_a = 1,
    prompt_variant_b = 2,
    copyright = 3,
};

inline void run_title_setup_sequence_lua(
    scripting::GameScriptRuntime& scripts,
    const integration::TitleSetupHostCallbacks& callbacks) {
    const auto plan = scripts.call_integers("startup", "title_setup_plan", {0});
    if (!plan || plan->size() != 6U || plan->at(4U) < 0 ||
        plan->at(4U) > std::numeric_limits<std::uint16_t>::max() ||
        plan->at(5U) < 0 ||
        plan->at(5U) > std::numeric_limits<std::uint8_t>::max()) {
        throw std::runtime_error("startup Lua title setup plan is invalid: " +
                                 scripts.failure());
    }
    for (std::size_t index = 0U; index < 4U; ++index) {
        switch (static_cast<TitleSetupActionId>(plan->at(index))) {
        case TitleSetupActionId::prepare_scene_resources:
            callbacks.prepare_scene_resources();
            break;
        case TitleSetupActionId::load_title_resources:
            callbacks.load_title_resources();
            break;
        case TitleSetupActionId::load_title_font:
            callbacks.load_title_font();
            break;
        case TitleSetupActionId::advance_palette:
            callbacks.advance_palette_frames(
                static_cast<std::uint16_t>(plan->at(4U)));
            break;
        default:
            throw std::runtime_error("startup Lua title setup action is invalid");
        }
    }
}

inline std::array<bool, 2> title_text_visibility_lua(
    scripting::GameScriptRuntime& scripts, const TitleTextActionId action) {
    const auto values = scripts.call_integers(
        "startup", "title_text_visibility", {static_cast<std::int64_t>(action)});
    if (!values || values->size() != 2U ||
        (values->at(0U) != 0 && values->at(0U) != 1) ||
        (values->at(1U) != 0 && values->at(1U) != 1)) {
        throw std::runtime_error("startup Lua title text action is invalid: " +
                                 scripts.failure());
    }
    return {values->at(0U) != 0, values->at(1U) != 0};
}

inline PreTitleLogoStrobeStep advance_pre_title_logo_strobe_lua(scripting::GameScriptRuntime& scripts, const std::int16_t countdown, const std::uint8_t phase, const std::uint8_t fade_steps) {
    const auto values = scripts.call_integers("startup", "advance_pre_title_logo_strobe", {countdown, phase, fade_steps});
    if (!values || values->size() != 14U) throw std::runtime_error("startup Lua pre-title strobe is invalid: " + scripts.failure());
    PreTitleLogoStrobeStep result{};
    result.countdown = static_cast<std::int16_t>(values->at(0U)); result.phase = static_cast<std::uint8_t>(values->at(1U));
    result.figure_palette_fade_steps = static_cast<std::uint8_t>(values->at(2U)); result.dirty_flags = static_cast<std::uint8_t>(values->at(3U));
    result.publish_palette = values->at(4U) != 0; result.step_entity_colors = values->at(5U) != 0;
    for (std::size_t index = 0U; index < result.color_words.size(); ++index) result.color_words[index] = static_cast<std::uint16_t>(values->at(6U + index));
    return result;
}

inline void bind_pre_title_logo_strobe_lua(scripting::GameScriptRuntime& scripts, PreTitleAnimationCallbacks& animation) {
    animation.advance_logo_strobe = [&scripts](const auto countdown, const auto phase, const auto fade_steps) { return advance_pre_title_logo_strobe_lua(scripts, countdown, phase, fade_steps); };
}

inline void fill_pre_title_horizontal_scroll_lua(scripting::GameScriptRuntime& scripts, PreTitleSequenceState& state) {
    std::vector<std::int64_t> arguments; arguments.reserve(kPreTitleScrollScriptBatch);
    for (auto& line : state.horizontal_scroll) { const auto word = next_source_random_word(source_random_site::boot_scroll); state.random_state = word; line = word; }
    for (std::size_t offset = 0U; offset < state.horizontal_scroll.size(); offset += kPreTitleScrollScriptBatch) {
        arguments.clear(); const auto count = std::min(kPreTitleScrollScriptBatch, state.horizontal_scroll.size() - offset);
        for (std::size_t index = 0U; index < count; ++index) arguments.push_back(state.horizontal_scroll[offset + index]);
        const auto values = scripts.call_integers("startup", "map_pre_title_horizontal_scroll", arguments);
        if (!values || values->size() != count) throw std::runtime_error("startup Lua horizontal scroll map is invalid: " + scripts.failure());
        for (std::size_t index = 0U; index < count; ++index) state.horizontal_scroll[offset + index] = static_cast<std::uint16_t>(values->at(index));
    }
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
