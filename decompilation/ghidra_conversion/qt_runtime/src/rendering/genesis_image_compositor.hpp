#pragma once

#include <QColor>
#include <QImage>

#include <cstdint>
#include <string_view>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

// Expand one Genesis CRAM word to its host RGB color. Reused by renderers that
// consume indexed 4bpp patterns rather than already-colored source images.
QColor genesis_cram_word_to_color(std::uint16_t color_word);

// Pre-scale a solid CRAM ink color for a grayscale glyph mask. The resulting
// RGB is composed through mask_coverage to reproduce the selected CRAM color.
QColor genesis_cram_tint_for_mask(std::uint16_t color_word,
                                  int mask_coverage);

// The checked-in image assets were expanded with bit replication before the
// host adopted GPGX's RGB565 output mapping. Convert those legacy RGB pixels
// when loading them; alpha and non-Genesis colors are preserved.
QImage convert_legacy_expanded_genesis_image_to_gpgx_rgb565(
    const QImage& image);

// Replace each visible pixel with one expanded 12-bit Genesis CRAM color.
// This is used only while an intro palette bank has all fifteen nonzero
// entries set to the same color; source color-zero transparency is retained.
QImage recolor_genesis_image_to_cram_word(const QImage& image,
                                          std::uint16_t color_word);

// Render one of ROM 0x1088/0x10D6's CRAM palette passes. Extracted Genesis
// colors are expanded 3-bit RGB, so the native image can reproduce a fade by
// stepping each component in its original 0..7 range. Alpha stays unchanged.
QImage transition_genesis_cram_image(const QImage& image,
                                     std::uint8_t passes_completed,
                                     bool toward_black);

// 0x12F6 from a known CRAM state: every component starts at start_level and
// moves one level per pass toward the image's own (target) colour.
QImage transition_genesis_cram_image_from_level(const QImage& image,
                                                std::uint8_t start_level,
                                                std::uint8_t passes_completed);

// The field HUD extraction is a full 320x224 view of the source HUD layer.
// 0x334C installs a six-tile (48px) right-hand chrome column at x=272. The
// plane's color-zero cells are baked as alpha 0 everywhere, so the host
// restores the chrome column's black panel (the Genesis VDP backdrop) while
// leaving the 272px playfield as Plane-A color-zero holes.
void make_field_hud_layer_transparent_outside_chrome(QImage& image);

QImage apply_scanline_mask_band(const QImage& image, int image_top,
                                int first_scanline,
                                const std::vector<int>& row_masks,
                                int mask_width);

} // namespace shadowrun::ghidra_conversion::qt_runtime
