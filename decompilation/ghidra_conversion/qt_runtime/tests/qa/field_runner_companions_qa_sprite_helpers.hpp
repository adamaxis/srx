#pragma once

#include "field_scene_runtime.hpp"

#include <cstdint>
#include <string_view>
#include <utility>

namespace shadowrun::ghidra_conversion::qt_runtime {

bool enter_ares_shop_with_pad(FieldSceneRuntime& field_scene) {
    constexpr std::uint8_t kPadRight = 0x08U;
    constexpr std::uint8_t kPadUp = 0x01U;
    constexpr std::uint8_t kPadA = 0x40U;
    constexpr std::uint16_t kAresDoorWestWorldPixel = 0x04C0U;
    const auto world_position = [&field_scene] {
        const auto position = field_scene.field_entity_world_position();
        return std::pair<std::uint16_t, std::uint16_t>{
            static_cast<std::uint16_t>(position.x >> 4U),
            static_cast<std::uint16_t>(position.y >> 4U)};
    };
    auto position = world_position();
    for (std::uint16_t frame = 0U;
         frame < 300U && position.first < kAresDoorWestWorldPixel;
         ++frame) {
        field_scene.set_controller_port_byte(kPadRight);
        field_scene.advance_frame();
        position = world_position();
    }
    field_scene.set_controller_port_byte(0U);
    field_scene.advance_frame();
    for (std::uint16_t frame = 0U;
         frame < 240U &&
         !field_scene.field_interaction_transition_active_for_dump() &&
         !field_scene.field_transition_pending_for_dump() &&
         !field_scene.field_mode_text_open_for_dump() &&
         !field_scene.shop_menu_open();
         ++frame) {
        field_scene.set_controller_port_byte(kPadUp);
        field_scene.advance_frame();
    }
    field_scene.set_controller_port_byte(0U);
    for (std::uint16_t frame = 0U;
         frame < 60U && !field_scene.field_mode_text_open_for_dump();
         ++frame) {
        field_scene.advance_frame();
    }
    if (!field_scene.field_mode_text_open_for_dump()) return false;
    for (std::uint8_t frame = 0U; frame < 30U; ++frame) {
        field_scene.advance_frame();
    }
    field_scene.set_controller_port_byte(kPadA);
    field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    field_scene.advance_frame();
    return field_scene.shop_menu_open();
}

void tap_shop_button(FieldSceneRuntime& field_scene,
                     const std::uint8_t button) {
    field_scene.set_controller_port_byte(0U);
    field_scene.advance_frame();
    field_scene.set_controller_port_byte(button);
    field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    field_scene.advance_frame();
}

bool open_shop_sell_panel_with_pad(FieldSceneRuntime& field_scene) {
    for (std::uint8_t tab = 0U; tab < 5U; ++tab) {
        tap_shop_button(field_scene, 0x08U);
    }
    tap_shop_button(field_scene, 0x40U);
    tap_shop_button(field_scene, 0x02U);
    return field_scene.shop_menu_offers_active();
}

bool sell_shop_inventory_slot_with_pad(FieldSceneRuntime& field_scene,
                                       const std::size_t slot) {
    auto& record = field_scene.active_runner_record();
    if (slot >= record.inventory_item_codes.size() ||
        record.inventory_item_codes[slot] == 0U) {
        return false;
    }
    while (field_scene.shop_menu_cursor() < slot) {
        tap_shop_button(field_scene, 0x08U);
    }
    while (field_scene.shop_menu_cursor() > slot) {
        tap_shop_button(field_scene, 0x04U);
    }
    const auto previous_funds = field_scene.field_funds_for_dump();
    tap_shop_button(field_scene, 0x40U);
    if (!field_scene.shop_transaction_confirmation_open()) return false;
    tap_shop_button(field_scene, 0x01U);
    tap_shop_button(field_scene, 0x40U);
    const auto current_funds = field_scene.field_funds_for_dump();
    return record.inventory_item_codes[slot] == 0U && previous_funds &&
           current_funds && *current_funds > *previous_funds;
}

bool dialogue_contains(FieldSceneRuntime& field_scene,
                       const std::string_view text) {
    const auto& panel = field_scene.dialogue_panel();
    for (std::size_t index = 0U; index < panel.text_segment_count; ++index) {
        if (panel.text_segments[index].find(text) != std::string_view::npos) {
            return true;
        }
    }
    return false;
}

void tap_dialogue_button(FieldSceneRuntime& field_scene,
                         const std::uint8_t button) {
    field_scene.set_controller_port_byte(0U);
    while (field_scene.dialogue_input_locked()) field_scene.advance_frame();
    field_scene.advance_frame();
    field_scene.set_controller_port_byte(button);
    field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    field_scene.advance_frame();
}

bool wait_for_dialogue_text(FieldSceneRuntime& field_scene,
                            const std::string_view text) {
    for (std::uint16_t frame = 0U;
         frame < 180U && !dialogue_contains(field_scene, text);
         ++frame) {
        field_scene.advance_frame();
    }
    return field_scene.dialogue_open() && dialogue_contains(field_scene, text);
}

bool walk_to_stoker_with_pad(FieldSceneRuntime& field_scene) {
    constexpr std::uint8_t kPadLeft = 0x04U;
    constexpr std::uint8_t kPadDown = 0x02U;
    constexpr std::uint16_t kStokerWestApproach = 0x03D0U;
    constexpr std::uint16_t kStokerSouthApproach = 0x02C0U;
    constexpr std::uint16_t kStokerDoorSouthEdge = 0x0290U;
    const auto position = [&field_scene] {
        const auto runner = field_scene.field_entity_world_position();
        return std::pair<std::uint16_t, std::uint16_t>{
            static_cast<std::uint16_t>(runner.x >> 4U),
            static_cast<std::uint16_t>(runner.y >> 4U)};
    };
    auto runner = position();
    for (std::uint16_t frame = 0U;
         frame < 480U && runner.first > kStokerWestApproach &&
         !field_scene.dialogue_open();
         ++frame) {
        field_scene.set_controller_port_byte(kPadLeft);
        field_scene.advance_frame();
        runner = position();
    }
    field_scene.set_controller_port_byte(0U);
    for (std::uint16_t frame = 0U;
         frame < 360U && runner.second < kStokerSouthApproach &&
         !field_scene.dialogue_open();
         ++frame) {
        field_scene.set_controller_port_byte(kPadDown);
        field_scene.advance_frame();
        runner = position();
    }
    field_scene.set_controller_port_byte(0U);
    for (std::uint16_t frame = 0U;
         frame < 480U && runner.first > kStokerWestApproach &&
         !field_scene.dialogue_open();
         ++frame) {
        field_scene.set_controller_port_byte(kPadLeft);
        field_scene.advance_frame();
        runner = position();
    }
    field_scene.set_controller_port_byte(0U);
    for (std::uint16_t frame = 0U;
         frame < 180U && runner.second > kStokerDoorSouthEdge &&
         !field_scene.dialogue_open();
         ++frame) {
        field_scene.set_controller_port_byte(0x01U);
        field_scene.advance_frame();
        runner = position();
    }
    field_scene.set_controller_port_byte(0U);
    for (std::uint16_t frame = 0U;
         frame < 180U && !field_scene.dialogue_open() &&
         !field_scene.field_mode_text_open_for_dump();
         ++frame) {
        field_scene.advance_frame();
    }
    return field_scene.dialogue_open() &&
           field_scene.dialogue_panel().actor_name == "Stoker";
}

bool pay_stoker_debt_with_pad(FieldSceneRuntime& field_scene) {
    tap_dialogue_button(field_scene, 0x40U);
    if (!wait_for_dialogue_text(field_scene, "The manager yawns.")) {
        return false;
    }
    tap_dialogue_button(field_scene, 0x20U);
    if (!wait_for_dialogue_text(field_scene, "Michael's brother")) {
        return false;
    }
    tap_dialogue_button(field_scene, 0x40U);
    if (!wait_for_dialogue_text(field_scene, "crumpled plastic box")) {
        return false;
    }
    for (std::uint8_t page = 0U;
         page < 16U && field_scene.dialogue_open();
         ++page) {
        tap_dialogue_button(field_scene, 0x40U);
    }
    if (field_scene.dialogue_open()) return false;
    for (std::uint16_t frame = 0U;
         frame < 180U &&
         (field_scene.field_interaction_transition_active_for_dump() ||
          field_scene.field_transition_pending_for_dump() ||
          field_scene.field_mode_text_open_for_dump());
         ++frame) {
        field_scene.advance_frame();
    }
    return field_scene.field_funds_for_dump().value_or(0U) >= 155U;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
