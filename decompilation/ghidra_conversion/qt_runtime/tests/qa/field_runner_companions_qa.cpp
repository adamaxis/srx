#include "field_scene_runtime.hpp"
#include "genesis_image_compositor.hpp"
#include "shadowrun_ghidra/entities/entity_route_primitives_conversion.hpp"

#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainter>
#include <QString>

#include <array>
#include <filesystem>
#include <iostream>
#include <string>
#include <utility>

namespace shadowrun::ghidra_conversion::qt_runtime {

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

int run_field_runner_companions_qa(FieldSceneRuntime& field_scene,
                                   const std::filesystem::path& output_path) {
    constexpr std::uint8_t kPadRight = 0x08U;
    constexpr std::uint8_t kPadA = 0x40U;
    constexpr std::uint8_t kPadB = 0x10U;
    constexpr std::uint8_t kPadC = 0x20U;
    const auto fail = [](const char* msg) {
        std::cerr << "Runner companions QA: " << msg << "\n";
        return 3;
    };
    const auto tap_button = [&field_scene](const std::uint8_t button) {
        field_scene.set_controller_port_byte(0U);
        while (field_scene.dialogue_input_locked()) field_scene.advance_frame();
        field_scene.advance_frame();
        field_scene.set_controller_port_byte(button);
        field_scene.advance_frame();
        field_scene.set_controller_port_byte(0U);
        field_scene.advance_frame();
    };
    const auto render = [&](const bool save) {
        QImage img(320, 224, QImage::Format_RGB32);
        img.fill(Qt::black);
        QPainter painter(&img);
        field_scene.paint(painter);
        painter.end();
        if (save && !img.save(QString::fromStdWString(output_path.wstring()))) return QImage{};
        return img;
    };
    if (!field_scene.reenter_field_scene_for_dump(19U)) return fail("Scene 19 entry failed");
    field_scene.set_compact_runner_markers_for_dump(0xFFU, 0xFFU);
    QString startup_error;
    auto startup_save = field_scene.capture_game_save_snapshot_for_dump(&startup_error);
    if (!startup_save.has_value()) return fail("new-game runner state capture failed");
    auto startup_story = startup_save->value(QStringLiteral("story")).toObject();
    startup_story.insert(QStringLiteral("runner_contact_progress_counters"),
                         QJsonArray{0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    startup_story.insert(QStringLiteral("runner_information_flags"), 0);
    startup_save->insert(QStringLiteral("story"), startup_story);
    if (!field_scene.restore_game_save_snapshot_for_dump(*startup_save, &startup_error)) return fail("new-game runner state restore failed");
    const auto contact = field_scene.world_activity_script_actor_projection_for_dump(0U);
    if (!contact.has_value() || contact->activity_id != "scene_19_script" || contact->world_position.x < 0x0040U) {
        return fail("Ricky contact was not published");
    }
    field_scene.set_field_entity_world_position_for_dump(
        static_cast<std::uint16_t>(contact->world_position.x - 0x0040U),
        static_cast<std::uint16_t>(contact->world_position.y + 0x0040U));
    for (int frame = 0; frame < 24 && !field_scene.dialogue_open(); ++frame) {
        field_scene.set_controller_port_byte(kPadRight);
        field_scene.advance_frame();
    }
    field_scene.set_controller_port_byte(0U);
    for (int frame = 0; frame < 30 && !field_scene.dialogue_open(); ++frame) field_scene.advance_frame();
    if (!field_scene.dialogue_open() ||
        field_scene.dialogue_panel().actor_name != "Ricky") {
        return fail("normal movement did not open Ricky contact");
    }
    field_scene.set_field_funds_for_dump(1000000U);
    tap_button(kPadB);
    if (!field_scene.dialogue_open() || field_scene.dialogue_panel().option_count != 2U) return fail("ordinary B did not open Ricky hire offer");
    field_scene.set_field_entity_heading_for_dump(0U);
    tap_button(kPadB);
    if (!field_scene.field_party_slot_active_for_dump(1U)) return fail("normal service did not hire Ricky");
    tap_button(kPadA);
    for (int frame = 0; frame < 60 && field_scene.dialogue_open(); ++frame) field_scene.advance_frame();
    if (field_scene.dialogue_open()) return fail("Ricky hire confirmation did not return to field");
    for (int frame = 0; frame < 60; ++frame) field_scene.advance_frame();
    auto ricky = field_scene.field_party_records_for_dump()[1U];
    const auto p1_start = field_scene.field_party_companion_position_for_dump(1U);
    if (ricky.kind != 11U || !p1_start.has_value()) {
        return fail("normal Ricky hire did not initialize its field position");
    }
    const auto asset_root = std::filesystem::absolute(output_path)
                                .parent_path()
                                .parent_path()
                                .parent_path()
                                .parent_path() /
                            "decompilation/assets/field/entities/actors";
    constexpr std::array<int, 8U> kRickySpriteOriginX{
        -14, -10, -9, -11, -13, -13, -15, -14};
    constexpr std::array<int, 8U> kRickySpriteOriginY{
        -24, -26, -25, -24, -23, -24, -25, -26};
    std::array<QImage, 8U> ricky_idle_sprites;
    for (std::size_t direction = 0U;
         direction < ricky_idle_sprites.size(); ++direction) {
        const auto suffix = direction == 0U
            ? std::string{}
            : "-dir-" + std::to_string(direction);
        const auto path = asset_root /
            ("actor-kind-11-palette-1-idle" + suffix + ".bmp");
        QImage sprite(QString::fromStdWString(path.wstring()));
        if (sprite.isNull()) return fail("ROM Ricky directional art is unavailable");
        ricky_idle_sprites[direction] =
            convert_legacy_expanded_genesis_image_to_gpgx_rgb565(sprite);
    }
    const auto ricky_sprite_match = [&] {
        const auto position = field_scene.field_party_companion_position_for_dump(1U);
        if (!position.has_value()) return std::pair<int, int>{};
        EntityProjectionState projection{};
        projection.world_x = position->x;
        projection.world_y = position->y;
        projection.sprite_offset_y = ricky.projection_word_08;
        const auto& camera = field_scene.field_camera_follow_for_dump();
        if (!project_entity_screen_position_standard(
                projection, camera.camera_x, camera.camera_y).visible) {
            return std::pair<int, int>{};
        }
        const auto frame = render(false);
        std::pair<int, int> best{};
        for (std::size_t direction = 0U;
             direction < ricky_idle_sprites.size(); ++direction) {
            const auto sprite = direction >= 5U
                ? ricky_idle_sprites[direction].flipped(Qt::Horizontal)
                : ricky_idle_sprites[direction];
            const auto [matched, expected] = matching_field_sprite_pixels(
                frame, sprite,
                static_cast<int>(projection.screen_x) - 128 +
                    kRickySpriteOriginX[direction],
                static_cast<int>(projection.screen_y) - 128 +
                    kRickySpriteOriginY[direction]);
            if (expected > 0 && matched == expected) {
                return std::pair<int, int>{matched, expected};
            }
            if (matched > best.first) {
                best = {matched, expected};
            }
        }
        return best;
    };
    const auto [ricky_pixels, ricky_expected] = ricky_sprite_match();
    if (ricky_pixels != ricky_expected || ricky_expected == 0 || render(true).isNull()) {
        return fail("Ricky ROM sprite is missing at its follow position");
    }
    auto freya = ricky;
    freya.kind = 6U;
    freya.archetype_index = 0U;
    freya.magic_table_index = 3U;
    field_scene.install_party_member_for_dump(2U, freya, "Freya", 10U);
    field_scene.advance_frame();
    const auto p2_start = field_scene.field_party_companion_position_for_dump(2U);
    if (!p1_start.has_value() || !p2_start.has_value()) {
        return fail("hired companions did not spawn");
    }
    const auto leader_start = field_scene.field_entity_world_position();
    field_scene.set_controller_port_byte(0x02U);
    for (int f = 0; f < 60; ++f) field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    for (int f = 0; f < 60; ++f) field_scene.advance_frame();
    const auto leader_moved = field_scene.field_entity_world_position();
    const auto p1_moved = field_scene.field_party_companion_position_for_dump(1U);
    if (!p1_moved.has_value() || (leader_moved.x == leader_start.x && leader_moved.y == leader_start.y) ||
        (p1_moved->x == p1_start->x && p1_moved->y == p1_start->y)) return fail("companions did not follow leader");
    if (render(true).isNull()) return fail("render/save failed");
    tap_button(kPadC);
    if (field_scene.field_active_party_slot_for_dump() != 1U || !field_scene.field_party_companion_position_for_dump(0U).has_value() ||
        field_scene.field_entity_world_position().x != p1_moved->x || field_scene.field_entity_world_position().y != p1_moved->y) return fail("C-switch 0->1 failed");
    tap_button(kPadC);
    if (field_scene.field_active_party_slot_for_dump() != 2U || !field_scene.field_party_companion_position_for_dump(1U).has_value()) return fail("C-switch 1->2 failed");
    tap_button(kPadC);
    if (field_scene.field_active_party_slot_for_dump() != 0U) return fail("C-switch 2->0 failed");
    if (!field_scene.enter_field_destination_for_dump(0U, "taxi")) {
        return fail("Ricky scene change did not load Downtown");
    }
    for (int frame = 0; frame < 60; ++frame) field_scene.advance_frame();
    field_scene.set_controller_port_byte(0x02U);
    for (int frame = 0; frame < 60; ++frame) field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    for (int frame = 0; frame < 60; ++frame) field_scene.advance_frame();
    const auto leader_before_restore = field_scene.field_entity_world_position();
    const auto ricky_before_restore =
        field_scene.field_party_companion_position_for_dump(1U);
    const auto [downtown_pixels, downtown_expected] = ricky_sprite_match();
    if (downtown_pixels != downtown_expected || downtown_expected == 0) {
        return fail("Ricky ROM sprite is missing after Downtown movement");
    }
    QString downtown_save_error;
    const auto downtown_save =
        field_scene.capture_game_save_snapshot_for_dump(&downtown_save_error);
    if (!downtown_save.has_value() || !ricky_before_restore.has_value()) {
        return fail("Downtown Ricky save snapshot failed");
    }
    if (!field_scene.restore_game_save_snapshot_for_dump(
            *downtown_save, &downtown_save_error)) {
        return fail("Downtown Ricky save restore failed");
    }
    for (int frame = 0; frame < 60; ++frame) field_scene.advance_frame();
    const auto leader_after_restore = field_scene.field_entity_world_position();
    const auto ricky_after_restore =
        field_scene.field_party_companion_position_for_dump(1U);
    if (!ricky_after_restore.has_value() ||
        (ricky_after_restore->x == leader_after_restore.x &&
         ricky_after_restore->y == leader_after_restore.y)) {
        return fail("Downtown save/load collapsed Ricky onto the leader");
    }
    const auto [restore_pixels, restore_expected] = ricky_sprite_match();
    if (restore_pixels == 0 || restore_expected == 0 || render(true).isNull()) {
        return fail("Downtown save/load did not draw Ricky at the follow position");
    }
    std::cout << "Ricky Downtown restore leader=(" << leader_before_restore.x
              << ',' << leader_before_restore.y << ")->("
              << leader_after_restore.x << ',' << leader_after_restore.y
              << ") follower=(" << ricky_before_restore->x << ','
              << ricky_before_restore->y << ")->(" << ricky_after_restore->x
              << ',' << ricky_after_restore->y << ") matching pixels="
              << restore_pixels << '/' << restore_expected << '\n';
    field_scene.set_controller_port_byte(0x02U);
    for (int frame = 0; frame < 60; ++frame) field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    for (int frame = 0; frame < 60; ++frame) field_scene.advance_frame();
    const auto [moved_pixels, moved_expected] = ricky_sprite_match();
    if (moved_pixels != moved_expected || moved_expected == 0) {
        return fail("Ricky ROM sprite is missing after Downtown save/load movement");
    }
    // Downed companion enters down pose, renders C0B2 downed art, and is skipped by Lua C-switch.
    auto ricky_down = field_scene.field_party_records_for_dump()[1];
    ricky_down.delay_meter = 0U;
    field_scene.install_party_member_for_dump(1U, ricky_down, "Ricky", 3U);
    field_scene.advance_frame();
    field_scene.advance_frame();
    if ((field_scene.field_party_records_for_dump()[1].flags & 0x1000U) == 0U ||
        field_scene.field_party_companion_animation_id_for_dump(1U) != "down" ||
        render(true).isNull()) {
        return fail("downed companion state/pose failed");
    }
    tap_button(kPadC);
    if (field_scene.field_active_party_slot_for_dump() != 2U) return fail("C-switch did not skip downed companion");
    tap_button(kPadC);
    // Revived companion clears down flag, stands up, and becomes selectable again.
    auto ricky_rev = field_scene.field_party_records_for_dump()[1];
    ricky_rev.delay_meter = 6U;
    ricky_rev.flags = static_cast<std::uint16_t>((ricky_rev.flags & ~0x5000U) | 0x0100U);
    field_scene.install_party_member_for_dump(1U, ricky_rev, "Ricky", 3U);
    field_scene.advance_frame();
    if (field_scene.field_party_companion_animation_id_for_dump(1U) == "down") return fail("revived companion stayed down");
    tap_button(kPadC);
    if (field_scene.field_active_party_slot_for_dump() != 1U) return fail("C-switch did not select revived companion");
    tap_button(kPadC);
    tap_button(kPadC);
    QString save_err;
    auto snap = field_scene.capture_game_save_snapshot_for_dump(&save_err);
    if (!snap.has_value() || !field_scene.restore_game_save_snapshot_for_dump(*snap, &save_err) ||
        !field_scene.field_party_companion_position_for_dump(1U).has_value() ||
        !field_scene.field_party_companion_position_for_dump(2U).has_value()) {
        return fail("save/load did not preserve companions");
    }
    std::cout << "field_runner_companions_qa=passed\n";
    return 0;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
