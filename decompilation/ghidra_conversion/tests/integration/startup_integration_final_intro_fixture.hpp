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

#include <array>
#include <filesystem>
#include <optional>
#include <stdexcept>

namespace shadowrun::ghidra_conversion::integration::test_support {

inline scripting::GameScriptRuntime& opening_sequence_scripts() {
    static scripting::GameScriptRuntime scripts;
    static const bool loaded = scripts.load_package(
        SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
        std::filesystem::path(SHADOWRUN_CONVERSION_ASSET_ROOT) / "dialogue" /
            "script-text.json");
    if (!loaded) throw std::runtime_error(scripts.failure());
    return scripts;
}

inline void bind_opening_lua_fixture(OpeningIntroCallbacks& callbacks) {
    auto& scripts = opening_sequence_scripts();
    qt_runtime::bind_opening_intro_motion_lua_callbacks(scripts,
                                                        callbacks.animation_children);
    qt_runtime::bind_opening_intro_persistent_lua_callbacks(scripts,
                                                           callbacks.animation_children);
    qt_runtime::bind_opening_schedule_lua_callbacks(scripts, callbacks);
    qt_runtime::bind_opening_late_lua_callbacks(scripts, callbacks);
    qt_runtime::bind_opening_stage_lua_callbacks(scripts, callbacks);
    qt_runtime::bind_opening_sweep_lua_callbacks(scripts, callbacks);
    callbacks.advance_sequence = [&scripts](auto& sequence,
                                             const auto& descriptors) {
        return qt_runtime::advance_opening_sequence_lua(scripts, sequence,
                                                        descriptors);
    };
    callbacks.advance_overlay = [&scripts](auto& overlay,
                                            const auto& descriptors,
                                            const auto final_descriptor) {
        return qt_runtime::advance_opening_overlay_lua(
            scripts, overlay, descriptors, final_descriptor);
    };
}

inline void bind_final_intro_fixture_callbacks(OpeningIntroCallbacks& callbacks) {
    callbacks.advance_final_projection = [](auto&, const auto&)
        -> std::optional<OpeningIntroSpriteRequest> { return std::nullopt; };
    callbacks.render_final_text_batch = [](const auto& render_text) {
        constexpr std::array<OpeningIntroTextAsset,
                             kOpeningIntroFinalTextBatchCount> assets{{
            OpeningIntroTextAsset::landing,
            OpeningIntroTextAsset::flag_cab, OpeningIntroTextAsset::last_credstick,
            OpeningIntroTextAsset::transaction, OpeningIntroTextAsset::motel,
            OpeningIntroTextAsset::redmond}};
        constexpr std::array<std::uint16_t, kOpeningIntroFinalTextBatchCount> destinations{{
            0x2906U, 0x2986U, 0x2A06U, 0x2A86U, 0x2B86U, 0x2C06U}};
        for (std::size_t index = 0U; index < assets.size(); ++index) {
            render_text({opening_intro_text_handle(assets[index]), destinations[index],
                         kOpeningIntroFinalTextPaletteFlags});
        }
    };
}

} // namespace shadowrun::ghidra_conversion::integration::test_support
