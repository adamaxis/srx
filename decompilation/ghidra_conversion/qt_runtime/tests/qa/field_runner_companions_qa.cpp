#include "field_scene_runtime.hpp"

#include <QImage>
#include <QPainter>
#include <QString>

#include <filesystem>
#include <iostream>

namespace shadowrun::ghidra_conversion::qt_runtime {

int run_field_runner_companions_qa(FieldSceneRuntime& field_scene,
                                   const std::filesystem::path& output_path) {
    auto ricky = field_scene.active_runner_record();
    ricky.kind = 11U;
    ricky.flags = static_cast<std::uint16_t>((ricky.flags | 0x0100U) & ~0x0200U);
    auto phantom = ricky;
    phantom.kind = 9U;
    field_scene.install_party_member_for_dump(1U, ricky, "Ricky", 3U);
    field_scene.install_party_member_for_dump(2U, phantom, "Phantom", 3U);
    field_scene.advance_frame();
    const auto p1_start = field_scene.field_party_companion_position_for_dump(1U);
    const auto p2_start = field_scene.field_party_companion_position_for_dump(2U);
    if (!p1_start.has_value() || !p2_start.has_value()) {
        std::cerr << "Runner companions QA: hired companions did not spawn\n";
        return 3;
    }
    const auto leader_start = field_scene.field_entity_world_position();
    field_scene.set_controller_port_byte(0x02U);
    for (int f = 0; f < 60; ++f) field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    for (int f = 0; f < 60; ++f) field_scene.advance_frame();
    const auto leader_moved = field_scene.field_entity_world_position();
    const auto p1_moved = field_scene.field_party_companion_position_for_dump(1U);
    const auto p2_moved = field_scene.field_party_companion_position_for_dump(2U);
    if (!p1_moved.has_value() || !p2_moved.has_value() ||
        (leader_moved.x == leader_start.x && leader_moved.y == leader_start.y) ||
        (p1_moved->x == p1_start->x && p1_moved->y == p1_start->y)) {
        std::cerr << "Runner companions QA: leader (" << leader_start.x << "," << leader_start.y << ")->(" << leader_moved.x << "," << leader_moved.y << ") p1 (" << p1_start->x << "," << p1_start->y << ")->(" << p1_moved->x << "," << p1_moved->y << ")\n";
        return 3;
    }
    QImage img(320, 224, QImage::Format_RGB32);
    img.fill(Qt::black);
    QPainter painter(&img);
    field_scene.paint(painter);
    painter.end();
    if (img.isNull() || !img.save(QString::fromStdWString(output_path.wstring()))) {
        std::cerr << "Runner companions QA: render/save failed\n";
        return 3;
    }
    const auto press_c = [&] {
        field_scene.set_controller_port_byte(0x20U);
        field_scene.advance_frame();
        field_scene.set_controller_port_byte(0U);
        field_scene.advance_frame();
    };
    press_c();
    const auto p0_after_c1 = field_scene.field_party_companion_position_for_dump(0U);
    if (field_scene.field_active_party_slot_for_dump() != 1U ||
        !p0_after_c1.has_value() ||
        field_scene.field_entity_world_position().x != p1_moved->x ||
        field_scene.field_entity_world_position().y != p1_moved->y) {
        std::cerr << "Runner companions QA: slot=" << field_scene.field_active_party_slot_for_dump() << " p0=" << p0_after_c1.has_value() << " ent=(" << field_scene.field_entity_world_position().x << "," << field_scene.field_entity_world_position().y << ") p1_moved=(" << p1_moved->x << "," << p1_moved->y << ") f0=0x" << std::hex << field_scene.field_party_records_for_dump()[0].flags << " f1=0x" << field_scene.field_party_records_for_dump()[1].flags << std::dec << " inter=" << field_scene.field_interaction_open() << " cmd=" << field_scene.command_overview_open() << "\n";
        return 3;
    }
    press_c();
    if (field_scene.field_active_party_slot_for_dump() != 2U ||
        !field_scene.field_party_companion_position_for_dump(1U).has_value()) {
        std::cerr << "Runner companions QA: C-switch 1->2 failed\n";
        return 3;
    }
    press_c();
    if (field_scene.field_active_party_slot_for_dump() != 0U) {
        std::cerr << "Runner companions QA: C-switch 2->0 failed\n";
        return 3;
    }
    QString save_err;
    auto snap = field_scene.capture_game_save_snapshot_for_dump(&save_err);
    if (!snap.has_value() ||
        !field_scene.restore_game_save_snapshot_for_dump(*snap, &save_err) ||
        !field_scene.field_party_companion_position_for_dump(1U).has_value() ||
        !field_scene.field_party_companion_position_for_dump(2U).has_value()) {
        std::cerr << "Runner companions QA: save/load did not preserve companions\n";
        return 3;
    }
    std::cout << "field_runner_companions_qa=passed\n";
    return 0;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
