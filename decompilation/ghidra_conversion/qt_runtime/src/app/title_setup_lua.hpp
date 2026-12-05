#pragma once

#include "shadowrun_ghidra/integration/startup_integration_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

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

} // namespace shadowrun::ghidra_conversion::qt_runtime
