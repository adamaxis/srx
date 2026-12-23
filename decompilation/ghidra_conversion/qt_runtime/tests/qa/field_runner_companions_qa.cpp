#include "field_scene_runtime.hpp"
#include "field_runner_companions_qa_sprite_helpers.hpp"

#include <QImage>
#include <QPainter>
#include <QString>

#include <filesystem>
#include <iostream>

namespace shadowrun::ghidra_conversion::qt_runtime {

int run_field_runner_companions_qa(FieldSceneRuntime& field_scene,
                                   const std::filesystem::path& output_path) {
    constexpr std::uint8_t kPadStart = 0x80U;
    const auto fail = [](const char* message) {
        std::cerr << "Runner companions QA: " << message << "\n";
        return 3;
    };
    if (!enter_ares_shop_with_pad(field_scene)) {
        return fail("pad-driven Scene 2 route did not open the Ares shop");
    }
    if (!open_shop_sell_panel_with_pad(field_scene) ||
        !sell_shop_inventory_slot_with_pad(field_scene, 2U) ||
        !sell_shop_inventory_slot_with_pad(field_scene, 3U) ||
        !sell_shop_inventory_slot_with_pad(field_scene, 1U)) {
        return fail("pad-driven Ares sales did not cover Stoker's debt");
    }
    const auto sale_funds = field_scene.field_funds_for_dump().value_or(0U);
    if (sale_funds < 250U) {
        return fail("Ares sales did not provide the 250 nuyen for Stoker");
    }
    tap_dialogue_button(field_scene, kPadStart);
    if (!walk_to_stoker_with_pad(field_scene) ||
        !field_scene.dialogue_open()) {
        return fail("ordinary movement did not reach Stoker's dialogue");
    }
    if (!pay_stoker_debt_with_pad(field_scene)) {
        return fail("ordinary Stoker dialogue did not complete the debt service");
    }
    QImage image(320, 224, QImage::Format_RGB32);
    image.fill(Qt::black);
    QPainter painter(&image);
    field_scene.paint(painter);
    painter.end();
    if (!image.save(QString::fromStdWString(output_path.wstring()))) {
        return fail("could not save the post-Stoker field frame");
    }
    std::cout << "field_runner_companions_qa=passed sale_funds=" << sale_funds
              << " post_stoker_funds="
              << field_scene.field_funds_for_dump().value_or(0U) << '\n';
    return 0;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
