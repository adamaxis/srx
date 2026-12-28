#include "field_scene_runtime.hpp"
#include "field_runner_companions_qa_sprite_helpers.hpp"
#include "shadowrun_ghidra/entities/entity_route_primitives_conversion.hpp"
#include "shadowrun_ghidra/session/runner_record_access_conversion.hpp"
#include "shadowrun_ghidra/session/recruited_runner_service_conversion.hpp"

#include <QByteArray>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainter>
#include <QString>

#include <filesystem>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

int run_field_runner_companions_qa(FieldSceneRuntime& field_scene,
                                   const std::filesystem::path& output_path) {
    constexpr int kMinimumColoredFollowPixels = 80;
    constexpr std::uint8_t kPadDown = 0x02U;
    constexpr std::uint8_t kPadA = 0x40U;
    constexpr std::uint8_t kPadB = 0x10U;
    constexpr std::uint8_t kPadC = 0x20U;
    constexpr std::uint8_t kPadStart = 0x80U;
    const auto fail = [](const char* msg) {
        std::cerr << "Runner companions QA: " << msg << "\n";
        return 3;
    };
    const auto tap = [&field_scene](const std::uint8_t button) {
        field_scene.set_controller_port_byte(0U);
        while (field_scene.dialogue_input_locked()) field_scene.advance_frame();
        field_scene.advance_frame();
        field_scene.set_controller_port_byte(button);
        field_scene.advance_frame();
        field_scene.set_controller_port_byte(0U);
        field_scene.advance_frame();
        for (int frame = 0; frame < 64 &&
                            field_scene.menu_display_blank_active_for_dump();
             ++frame) {
            field_scene.advance_frame();
        }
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
    const auto asset_root = std::filesystem::absolute(output_path)
                                .parent_path().parent_path().parent_path().parent_path() /
                            "decompilation/assets/field/entities/actors";
    const auto check_slot_sprite = [&](const std::size_t slot, const std::string& stem,
                                       const QImage& frame) -> SpritePixelMatch {
        const auto pos = field_scene.field_party_companion_position_for_dump(slot);
        if (!pos.has_value()) return {};
        EntityProjectionState proj{};
        proj.world_x = pos->x;
        proj.world_y = pos->y;
        proj.sprite_offset_y = field_scene.field_party_records_for_dump()[slot].projection_word_08;
        const auto& cam = field_scene.field_camera_follow_for_dump();
        if (!project_entity_screen_position_standard(proj, cam.camera_x, cam.camera_y).visible) return {};
        const bool walking = field_scene.field_party_companion_animation_id_for_dump(slot) == "walk";
        return match_companion_rom_sprite(frame, asset_root, stem, walking,
                                          static_cast<int>(proj.screen_x),
                                          static_cast<int>(proj.screen_y));
    };
    const auto sprite_ok = [&](const std::size_t slot, const std::string& stem, const QImage& frame) {
        const auto match = check_slot_sprite(slot, stem, frame);
        return match.matched >= kMinimumColoredFollowPixels;
    };
    const auto hire_in_scene = [&](const std::uint16_t scene_id, const char* expected_name,
                                   const std::size_t expected_slot) -> bool {
        if (!field_scene.reenter_field_scene_for_dump(scene_id)) return false;
        const auto contact = field_scene.world_activity_script_actor_projection_for_dump(0U);
        if (!contact.has_value()) return false;
        field_scene.set_field_entity_world_position_for_dump(
            contact->world_position.x, contact->world_position.y);
        field_scene.set_controller_port_byte(0U);
        for (int f = 0; f < 120 && field_scene.world_activity_request_timeout_for_dump() != 0U; ++f)
            field_scene.advance_frame();
        if (field_scene.world_activity_request_timeout_for_dump() != 0U) return false;
        tap(kPadA);
        for (int f = 0; f < 100 && !field_scene.dialogue_open(); ++f) field_scene.advance_frame();
        if (!field_scene.dialogue_open() || field_scene.dialogue_panel().actor_name != expected_name) {
            return false;
        }
        tap(kPadB);
        if (!field_scene.dialogue_open() || field_scene.dialogue_panel().option_count < 2U) return false;
        tap(kPadB);
        if (!field_scene.field_party_slot_active_for_dump(expected_slot)) return false;
        tap(kPadA);
        for (int f = 0; f < 60 && field_scene.dialogue_open(); ++f) field_scene.advance_frame();
        for (int f = 0; f < 140; ++f) field_scene.advance_frame();
        return !field_scene.dialogue_open();
    };

    // Initialize clean new-game runner contact state and set nuyen via the debug console.
    field_scene.set_compact_runner_markers_for_dump(0xFFU, 0xFFU);
    QString save_error;
    auto init_save = field_scene.capture_game_save_snapshot_for_dump(&save_error);
    if (!init_save.has_value()) return fail("startup save capture failed");
    const auto original_party = init_save->value(QStringLiteral("party")).toObject();
    if (original_party.contains(QStringLiteral("compact_runner_records"))) {
        return fail("old save format gained compact runner records");
    }
    auto init_story = init_save->value(QStringLiteral("story")).toObject();
    init_story.insert(QStringLiteral("runner_contact_progress_counters"),
                      QJsonArray{0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    init_story.insert(QStringLiteral("runner_information_flags"), 0);
    init_save->insert(QStringLiteral("story"), init_story);
    if (!field_scene.restore_game_save_snapshot_for_dump(*init_save, &save_error)) {
        return fail("startup save restore failed");
    }
    const auto old_save_roundtrip =
        field_scene.capture_game_save_snapshot_for_dump(&save_error);
    if (!old_save_roundtrip.has_value() ||
        old_save_roundtrip->value(QStringLiteral("party")).toObject() !=
            original_party) {
        return fail("old save party format changed after restore");
    }
    if (field_scene.execute_console_lua("game.set_nuyen(1000000)\nreturn game.nuyen()") != "1000000") {
        return fail("debug console did not set nuyen");
    }

    // 1. Hire Ricky (kind 11, family 3 -> actor-kind-11-palette-1) and verify rendered pixels.
    if (!hire_in_scene(19U, "Ricky", 1U)) return fail("could not hire Ricky in Scene 19");
    if (check_slot_sprite(1U, "actor-kind-11-palette-1", render(false)).matched == 0) return fail("Ricky ROM sprite pixels missing after hire");
    const auto post_ricky_save = field_scene.capture_game_save_snapshot_for_dump(&save_error);
    if (!post_ricky_save.has_value()) return fail("post-Ricky save capture failed");
    const auto post_ricky_party =
        post_ricky_save->value(QStringLiteral("party")).toObject();
    if (post_ricky_party.contains(QStringLiteral("compact_runner_records"))) {
        return fail("active Ricky save added an unnecessary compact record payload");
    }
    const auto ricky_record = field_scene.field_party_records_for_dump()[1U];

    // 2. Scene change to Scene 17 (Freya, mage kind 6 -> actor-kind-6-palette-1).
    if (!hire_in_scene(17U, "Freya", 2U)) return fail("could not hire Freya in Scene 17");
    for (int f = 0; f < 24; ++f) tap(kPadDown);
    const auto scene17_frame = render(false);
    if (!sprite_ok(1U, "actor-kind-11-palette-1", scene17_frame) || !sprite_ok(2U, "actor-kind-6-palette-1", scene17_frame)) {
        return fail("Ricky or Freya ROM sprite pixels missing after Scene 17 hire");
    }

    // 3. Scene change to Downtown (Scene 0), walk away from spawn, save and reload.
    if (!field_scene.reenter_field_scene_for_dump(0U)) return fail("Scene 0 entry failed");
    field_scene.set_controller_port_byte(kPadDown);
    for (int f = 0; f < 45; ++f) field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    for (int f = 0; f < 60; ++f) field_scene.advance_frame();
    const auto snapshot = field_scene.capture_game_save_snapshot_for_dump(&save_error);
    if (!snapshot.has_value() ||
        !field_scene.restore_game_save_snapshot_for_dump(*snapshot, &save_error)) {
        return fail("Downtown save/load failed");
    }
    for (int f = 0; f < 60; ++f) field_scene.advance_frame();
    const auto restored_frame = render(true);
    if (restored_frame.isNull()) return fail("could not save restored field frame");
    if (!sprite_ok(1U, "actor-kind-11-palette-1", restored_frame) || !sprite_ok(2U, "actor-kind-6-palette-1", restored_frame)) {
        return fail("Ricky or Freya ROM sprite pixels missing after Downtown save/load");
    }

    // 4. Restore post-Ricky save (slot 2 free) and hire Rianna (mage kind 6, palette 2 -> actor-kind-6-palette-2).
    if (!field_scene.restore_game_save_snapshot_for_dump(*post_ricky_save, &save_error)) {
        return fail("post-Ricky save restore failed");
    }
    if (!hire_in_scene(18U, "Rianna", 2U)) return fail("could not hire Rianna in Scene 18");
    const auto rianna_frame = render(false);
    const auto rianna_match = check_slot_sprite(2U, "actor-kind-6-palette-2", rianna_frame);
    if (rianna_match.expected == 0 || rianna_match.matched == 0) return fail("Rianna ROM sprite (actor-kind-6-palette-2) missing after hire");

    // 5. Stark's Scene 15 contact (after heart_delivered) offers the runner hire menu.
    if (!field_scene.restore_game_save_snapshot_for_dump(*init_save, &save_error)) return fail("init restore failed");
    field_scene.set_story_flag_for_dump(29U, true);
    if (!hire_in_scene(15U, "Stark", 1U)) return fail("Stark Scene 15 contact did not offer the hire menu");

    if (!field_scene.restore_game_save_snapshot_for_dump(*post_ricky_save, &save_error)) return fail("post-Ricky state restore failed before the portrait check");
    tap(kPadStart);
    if (!field_scene.command_overview_open()) return fail("Start did not open the command/status menu");
    for (int frame = 0; frame < 60; ++frame) field_scene.advance_frame();
    const auto leader_portrait = render(false).copy(QRect(16, 16, 64, 80));
    tap(kPadC);
    if (field_scene.field_active_party_slot_for_dump() != 1U) return fail("C did not select Ricky as the active runner");
    for (int frame = 0; frame < 4; ++frame) field_scene.advance_frame();
    if (render(true).copy(QRect(16, 16, 64, 80)) == leader_portrait) return fail("status menu left portrait did not change to Ricky");

    std::cout << "field_runner_companions_qa=passed\n";
    return 0;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
