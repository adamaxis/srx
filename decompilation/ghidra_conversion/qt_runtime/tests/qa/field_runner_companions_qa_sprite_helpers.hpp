#pragma once

#include "genesis_image_compositor.hpp"

#include <QImage>

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <utility>

namespace shadowrun::ghidra_conversion::qt_runtime {

struct SpritePixelMatch {
    int matched = 0;
    int expected = 0;
    int direction = -1;
    int frame = -1;
};

inline std::pair<int, int> matching_field_sprite_pixels(
    const QImage& frame, const QImage& sprite, const int left,
    const int top) {
    int matched = 0;
    int expected = 0;
    for (int y = 0; y < sprite.height(); ++y) {
        for (int x = 0; x < sprite.width(); ++x) {
            const auto source = sprite.pixelColor(x, y);
            const int screen_x = left + x;
            const int screen_y = top + y;
            if (source.alpha() == 0 || screen_x < 0 || screen_x >= 272 ||
                screen_y < 0 || screen_y >= 176) {
                continue;
            }
            ++expected;
            if (frame.pixelColor(screen_x, screen_y).rgb() == source.rgb()) {
                ++matched;
            }
        }
    }
    return {matched, expected};
}

inline std::optional<std::pair<int, int>> resource_image_origin(
    const std::filesystem::path& asset_root, const std::string& asset_path) {
    const auto catalog_path = asset_root.parent_path().parent_path().parent_path() /
        "resources.tsv";
    std::ifstream catalog(catalog_path);
    std::string line;
    while (std::getline(catalog, line)) {
        std::istringstream row(line);
        std::string id, path, kind, x, y;
        if (!std::getline(row, id, '\t') || !std::getline(row, path, '\t') ||
            !std::getline(row, kind, '\t') || !std::getline(row, x, '\t') ||
            !std::getline(row, y, '\t')) {
            continue;
        }
        if (path == asset_path) {
            return std::pair<int, int>{std::stoi(x), std::stoi(y)};
        }
    }
    return std::nullopt;
}

inline SpritePixelMatch match_companion_rom_sprite(
    const QImage& frame, const std::filesystem::path& asset_root,
    const std::string& stem, const bool walking,
    const int screen_x, const int screen_y) {
    SpritePixelMatch best;
    const std::size_t frame_count = walking ? 4U : 1U;
    for (std::size_t dir = 0U; dir < 8U; ++dir) {
        for (std::size_t f = 0U; f < frame_count; ++f) {
            const auto name = walking
                ? stem + "-walk-dir-" + std::to_string(dir) + "-frame-" + std::to_string(f) + ".bmp"
                : stem + "-idle" + (dir == 0U ? std::string{} : "-dir-" + std::to_string(dir)) + ".bmp";
            QImage sprite(QString::fromStdWString((asset_root / name).wstring()));
            const auto origin = resource_image_origin(asset_root, "field/entities/actors/" + name);
            if (sprite.isNull() || !origin.has_value()) continue;
            sprite = convert_legacy_expanded_genesis_image_to_gpgx_rgb565(sprite);
            if (dir >= 5U) sprite = sprite.flipped(Qt::Horizontal);
            const auto [matched, expected] = matching_field_sprite_pixels(
                frame, sprite, screen_x - 128 + origin->first, screen_y - 128 + origin->second);
            if (expected > 0 && matched == expected) {
                return SpritePixelMatch{matched, expected, static_cast<int>(dir), static_cast<int>(f)};
            }
            if (matched > best.matched) {
                best = SpritePixelMatch{matched, expected, static_cast<int>(dir), static_cast<int>(f)};
            }
        }
    }
    return best;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
