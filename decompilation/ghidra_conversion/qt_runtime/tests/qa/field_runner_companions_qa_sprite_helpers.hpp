#pragma once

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
    int left = 0;
    int top = 0;
    QImage sprite;
};

struct CompositeSpritePixelMatch {
    int matched = 0;
    int expected = 0;
    int covered = 0;
};

std::pair<int, int> matching_field_sprite_pixels(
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

std::optional<std::pair<int, int>> resource_image_origin(
    const std::filesystem::path& asset_root, const std::string& asset_path) {
    const auto catalog_path = asset_root.parent_path().parent_path().parent_path() /
        "resources.tsv";
    std::ifstream catalog(catalog_path);
    std::string line;
    while (std::getline(catalog, line)) {
        std::istringstream row(line);
        std::string id, path, kind, x, y;
        if (!std::getline(row, id, '\t') ||
            !std::getline(row, path, '\t') ||
            !std::getline(row, kind, '\t') ||
            !std::getline(row, x, '\t') ||
            !std::getline(row, y, '\t')) {
            continue;
        }
        if (path == asset_path) {
            return std::pair<int, int>{std::stoi(x), std::stoi(y)};
        }
    }
    return std::nullopt;
}

CompositeSpritePixelMatch match_composited_sprite_pixels(
    const QImage& frame, const SpritePixelMatch& subject,
    const SpritePixelMatch& covering_sprite, const bool covering_is_front) {
    CompositeSpritePixelMatch result;
    for (int y = 0; y < subject.sprite.height(); ++y) {
        for (int x = 0; x < subject.sprite.width(); ++x) {
            const auto source = subject.sprite.pixelColor(x, y);
            const int screen_x = subject.left + x;
            const int screen_y = subject.top + y;
            if (source.alpha() == 0 || screen_x < 0 || screen_x >= 272 ||
                screen_y < 0 || screen_y >= 176) {
                continue;
            }
            auto expected = source.rgb();
            const int overlay_x = screen_x - covering_sprite.left;
            const int overlay_y = screen_y - covering_sprite.top;
            if (covering_is_front && overlay_x >= 0 &&
                overlay_x < covering_sprite.sprite.width() && overlay_y >= 0 &&
                overlay_y < covering_sprite.sprite.height()) {
                const auto overlay =
                    covering_sprite.sprite.pixelColor(overlay_x, overlay_y);
                if (overlay.alpha() != 0) {
                    expected = overlay.rgb();
                    ++result.covered;
                }
            }
            ++result.expected;
            if (frame.pixelColor(screen_x, screen_y).rgb() == expected) {
                ++result.matched;
            }
        }
    }
    return result;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
