#pragma once

#include "shadowrun_ghidra/integration/opening_intro_conversion.hpp"

namespace shadowrun::ghidra_conversion::integration {

inline void apply_opening_overlay_result(
    const OpeningIntroOverlayResult& result, OpeningIntroState& state,
    const OpeningIntroCallbacks& callbacks) {
    if (result.audio_event != 0U && callbacks.play_sound_effect) {
        callbacks.play_sound_effect(result.audio_event);
    }
    if (result.write_transfer_header && callbacks.source_boundary) {
        callbacks.source_boundary("0x59F8E.write_transfer_header");
    }
    if (result.clear_left_region) {
        if (callbacks.clear_wilderness_left_region) {
            callbacks.clear_wilderness_left_region();
        }
        if (callbacks.source_boundary) {
            callbacks.source_boundary("0x59F8E.clear_wilderness_left_region");
        }
    }
    if (result.action != OpeningIntroOverlayAction::none) {
        if (opening_intro_sprite_group(result.sprite_descriptor).family ==
            OpeningIntroSpriteFamily::unavailable) {
            if (callbacks.source_boundary) {
                callbacks.source_boundary(
                    "opening_intro.overlay.source_stream_without_direct_asset");
            }
        } else if (callbacks.draw_sprite) {
            callbacks.draw_sprite({result.sprite_descriptor, 0U, 0U,
                                   result.tile_flags});
        }
    }
    if (state.overlay.horizontal_scroll_written) {
        state.stage2.x_offset =
            static_cast<std::int16_t>(state.overlay.horizontal_scroll);
    }
}

} // namespace shadowrun::ghidra_conversion::integration
