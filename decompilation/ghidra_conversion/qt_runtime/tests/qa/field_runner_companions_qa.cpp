#include "field_scene_runtime.hpp"

#include <QImage>
#include <QPainter>
#include <QString>

#include <filesystem>
#include <iostream>

namespace shadowrun::ghidra_conversion::qt_runtime {

int run_field_runner_companions_qa(FieldSceneRuntime& field_scene,
                                   const std::filesystem::path& output_path) {
    const auto fail = [](const char* msg) {
        std::cerr << "Runner companions QA: " << msg << "\n";
        return 3;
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
    const auto before_hire = render(false);
    auto ricky = field_scene.active_runner_record();
    ricky.kind = 11U;
    ricky.flags = static_cast<std::uint16_t>((ricky.flags | 0x0100U) & ~0x0200U);
    auto freya = ricky;
    freya.kind = 6U;
    freya.archetype_index = 0U;
    freya.magic_table_index = 3U;
    field_scene.install_party_member_for_dump(1U, ricky, "Ricky", 3U);
    field_scene.install_party_member_for_dump(2U, freya, "Freya", 10U);
    field_scene.advance_frame();
    const auto after_hire = render(false);
    const auto field_before = before_hire.copy(0, 0, 272, 176);
    if (field_before == after_hire.copy(0, 0, 272, 176)) {
        return fail("Ricky/Freya have no visible field sprite pixels");
    }
    const auto p1_start = field_scene.field_party_companion_position_for_dump(1U);
    const auto p2_start = field_scene.field_party_companion_position_for_dump(2U);
    if (!p1_start.has_value() || !p2_start.has_value()) return fail("hired companions did not spawn");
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
    const auto press_c = [&] {
        field_scene.set_controller_port_byte(0x20U);
        field_scene.advance_frame();
        field_scene.set_controller_port_byte(0U);
        field_scene.advance_frame();
    };
    press_c();
    if (field_scene.field_active_party_slot_for_dump() != 1U || !field_scene.field_party_companion_position_for_dump(0U).has_value() ||
        field_scene.field_entity_world_position().x != p1_moved->x || field_scene.field_entity_world_position().y != p1_moved->y) return fail("C-switch 0->1 failed");
    press_c();
    if (field_scene.field_active_party_slot_for_dump() != 2U || !field_scene.field_party_companion_position_for_dump(1U).has_value()) return fail("C-switch 1->2 failed");
    press_c();
    if (field_scene.field_active_party_slot_for_dump() != 0U) return fail("C-switch 2->0 failed");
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
    press_c();
    if (field_scene.field_active_party_slot_for_dump() != 2U) return fail("C-switch did not skip downed companion");
    press_c();
    // Revived companion clears down flag, stands up, and becomes selectable again.
    auto ricky_rev = field_scene.field_party_records_for_dump()[1];
    ricky_rev.delay_meter = 6U;
    ricky_rev.flags = static_cast<std::uint16_t>((ricky_rev.flags & ~0x5000U) | 0x0100U);
    field_scene.install_party_member_for_dump(1U, ricky_rev, "Ricky", 3U);
    field_scene.advance_frame();
    if (field_scene.field_party_companion_animation_id_for_dump(1U) == "down") return fail("revived companion stayed down");
    press_c();
    if (field_scene.field_active_party_slot_for_dump() != 1U) return fail("C-switch did not select revived companion");
    press_c();
    press_c();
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
