#pragma once

#include "genesis_image_compositor.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <QImage>
#include <QBitmap>
#include <QPainter>
#include <QRect>
#include <QRgb>

#include <array>
#include <cstdint>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {
inline const QSize kMatrixApproachRenderFrameSize(96, 80);

struct MatrixWorldEffectSatPiece {
    std::uint16_t x_word = 0U;
    std::uint16_t y_word = 0U;
    std::uint8_t size_byte = 0U;
    std::uint8_t link = 0U;
    std::uint16_t tile_attribute_word = 0U;
    QRect screen_bounds;
};

inline QRgb matrix_palette_rgb(const std::uint16_t word) {
    return genesis_cram_word_to_color(word).rgb();
}

inline QImage matrix_node_palette_image(
    const QImage& source, const std::array<std::uint16_t, 8>& ramp,
    const std::array<std::uint16_t, 7>& window) {
    if (source.isNull() || ramp[7] == 0U) return source;
    auto image = source.convertToFormat(QImage::Format_ARGB32);
    std::array<QRgb, 7> from{}, to{};
    for (std::size_t index = 0U; index < from.size(); ++index) {
        from[index] = matrix_palette_rgb(ramp[index + 1U]);
        to[index] = matrix_palette_rgb(window[index]);
    }
    for (int y = 0; y < image.height(); ++y) {
        auto* row = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(row[x]) == 0) continue;
            for (std::size_t index = 0U; index < from.size(); ++index) {
                if (row[x] == from[index]) { row[x] = to[index]; break; }
            }
        }
    }
    return image;
}

enum class MatrixProgramAttackBeamTable : std::uint8_t {
    table_1c926,
    table_1c956,
};

MatrixProgramAttackBeamTable select_matrix_program_attack_beam_table(
    std::uint16_t beam_origin_x, bool alternate_side_flag);

std::vector<MatrixWorldEffectSatPiece> make_matrix_world_effect_sat_pieces(
    const scripting::ScriptMatrixTraversalView& view);

bool paint_matrix_system_map(
    QPainter& painter,
    const QImage& background,
    const QImage& font,
    const std::array<QImage, 4>& tile_atlases,
    const scripting::ScriptMenuRouteSnapshot& state);

// 0x53704 link select / 0x53864 Go To: the 0x532BC map plus the persona
// (SAT 0x15FBFA) and "?" cursor (SAT 0x15FC04) sprites.
bool paint_matrix_link_map(
    QPainter& painter,
    const QImage& background,
    const QImage& font,
    const std::array<QImage, 4>& tile_atlases,
    const QImage& persona_icon,
    const QImage& link_cursor,
    const scripting::ScriptMenuRouteSnapshot& state);

bool paint_matrix_traversal_view(
    QPainter& painter,
    const std::array<QImage, 4>& backgrounds,
    const std::array<std::array<QImage, 5>, 6>& world_models,
    const std::array<std::vector<QImage>, 10>& world_effect_modes,
    const std::vector<QImage>& world_effect_fallback, const QImage& plane_a_spark_tiles,
    const QImage& hud_frame,
    const QImage& runner,
    const QImage& analyze_runner_phase_0,
    const QImage& analyze_runner_phase_1,
    const QImage& analyze_runner_idle,
    const std::array<QImage, 4>& analyze_rings,
    const QImage& font,
    const std::array<QImage, 16>& program_icons,
    const QImage& empty_program_icon,
    const std::array<QImage, 7>& slot_status_images,
    const scripting::ScriptMenuRouteSnapshot& state, const QImage& deck_portrait = {},
    const std::vector<QImage>& persona_frames = {}, const std::vector<QImage>& program_effects = {}, const std::vector<QImage>& approach_render_frames = {});

bool paint_matrix_logout_transition_art(
    QPainter& painter,
    const scripting::ScriptMenuRouteSnapshot& state);

bool paint_matrix_node_action_panel(
    QPainter& painter,
    const QImage& font,
    const QImage& background,
    const QImage& action_cursor,
    const scripting::ScriptMenuRouteSnapshot& state);

bool paint_matrix_run_info_text(
    QPainter& painter,
    const QImage& font,
    const scripting::ScriptMenuRouteSnapshot& state);

bool paint_matrix_deck_stats_text(
    QPainter& painter,
    const QImage& font,
    const scripting::ScriptMenuRouteSnapshot& state);

} // namespace shadowrun::ghidra_conversion::qt_runtime
