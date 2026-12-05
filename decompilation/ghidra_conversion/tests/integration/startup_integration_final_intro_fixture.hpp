#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"

#include <array>
#include <optional>

namespace shadowrun::ghidra_conversion::integration::test_support {

inline void bind_final_intro_fixture_callbacks(OpeningIntroCallbacks& callbacks) {
    callbacks.advance_final_projection = [](auto&, const auto&)
        -> std::optional<TitleIntroPositionedSpriteRequest> { return std::nullopt; };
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
