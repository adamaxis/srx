#include "field_scene_runtime.hpp"
#include "field_scene_runtime_internal.hpp"
#include "field_inventory_source.hpp"

#include <algorithm>
#include <variant>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

std::optional<bool> consume_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    const std::uint8_t item_code,
    const std::optional<std::size_t> selected_slot) {
    std::vector<std::int64_t> arguments{
        item_code, selected_slot ? static_cast<std::int64_t>(*selected_slot) : -1};
    arguments.insert(arguments.end(), runner.inventory_item_codes.begin(),
                     runner.inventory_item_codes.end());
    arguments.insert(arguments.end(), runner.inventory_phase_bytes.begin(),
                     runner.inventory_phase_bytes.end());
    const auto result = scripts.call_integers(
        "menu.rules.inventory_source", "consume_source_item", arguments);
    if (!result.has_value() || result->size() != 3U ||
        result->at(0U) < 0 || result->at(0U) > 8 ||
        result->at(1U) < 0 || result->at(1U) > 0xFF ||
        result->at(2U) < 0 || result->at(2U) > 0xFF) {
        return std::nullopt;
    }
    if (result->at(0U) == 0) return false;
    const auto slot = static_cast<std::size_t>(result->at(0U) - 1);
    runner.inventory_item_codes[slot] =
        static_cast<std::uint8_t>(result->at(1U));
    runner.inventory_phase_bytes[slot] =
        static_cast<std::uint8_t>(result->at(2U));
    if (runner.equipped_inventory_slot == static_cast<std::int8_t>(slot) &&
        result->at(1U) == 0) {
        runner.equipped_inventory_slot = -1;
        runner.equipped_item_code = 0U;
    }
    return true;
}

std::optional<InventorySourceFieldProfile> inspect_inventory_source_profile(
    scripting::GameScriptRuntime& scripts, const RunnerRecordFields& runner,
    const std::string_view profile) {
    InventorySourceFieldProfile best{0U, -1};
    const scripting::ScriptPersistentValue name{std::string(profile)};
    const scripting::ScriptPersistentValue pending{false};
    for (std::size_t index = runner.inventory_item_codes.size(); index > 0U;
         --index) {
        const auto slot = index - 1U;
        const auto code = runner.inventory_item_codes[slot];
        if (code == 0U) continue;
        const scripting::ScriptPersistentValue item_code{
            static_cast<std::int64_t>(code)};
        const scripting::ScriptPersistentValue phase{
            static_cast<std::int64_t>(runner.inventory_phase_bytes[slot])};
        const auto result = scripts.call_value(
            "menu.rules.inventory_source", "inspect_source_item",
            {item_code, pending, name, phase});
        const auto* values = result.has_value()
            ? std::get_if<scripting::ScriptPersistentValue::Array>(
                  &result->value)
            : nullptr;
        if (values == nullptr || values->size() != 4U) return std::nullopt;
        const auto* value = std::get_if<std::int64_t>(&values->at(3U).value);
        if (value == nullptr || *value < -1 || *value > 0xFF) {
            return std::nullopt;
        }
        if (*value >= 0) {
            best.value = std::max(best.value, static_cast<std::uint8_t>(*value));
            if (best.selected_slot < 0) {
                best.selected_slot = static_cast<std::int8_t>(slot);
            }
        }
    }
    return best;
}

std::optional<bool> remove_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    const std::size_t slot, const bool discard, const bool preview) {
    if (slot >= runner.inventory_item_codes.size()) return false;
    std::vector<std::int64_t> arguments{
        static_cast<std::int64_t>(slot), runner.inventory_item_codes[slot], -1,
        runner.equipped_inventory_slot, runner.equipped_item_code,
        runner.ammo_rounds, runner.equipped_armor_index, preview ? 1 : 0,
        discard ? 1 : 0};
    append_inventory_view(arguments, runner);
    RunnerRecordFields empty{};
    append_inventory_view(arguments, empty);
    const auto result = scripts.call_integers(
        "menu.rules.inventory_source", "transfer_source_item", arguments);
    if (!result.has_value() || result->empty()) return std::nullopt;
    if (result->at(0U) == 0) return false;
    if (result->at(0U) != 1) return std::nullopt;
    if (preview) return result->size() == 1U
                          ? std::optional<bool>(true)
                          : std::nullopt;
    if (result->size() != 8U || result->at(1U) < -1 ||
        result->at(1U) > 7 || result->at(2U) < 0 ||
        result->at(2U) > 0xFF || result->at(3U) < 0 ||
        result->at(3U) > 0xFF || result->at(4U) < 0 ||
        result->at(4U) > 0xFF || result->at(5U) != 0 ||
        result->at(6U) != 0 || result->at(7U) != 0) {
        return std::nullopt;
    }
    runner.inventory_item_codes[slot] = 0U;
    runner.inventory_phase_bytes[slot] = 0U;
    runner.inventory_newly_purchased_firearms[slot] = 0U;
    runner.equipped_inventory_slot = static_cast<std::int8_t>(result->at(1U));
    runner.equipped_item_code = static_cast<std::uint8_t>(result->at(2U));
    runner.ammo_rounds = static_cast<std::uint8_t>(result->at(3U));
    runner.equipped_armor_index = static_cast<std::uint8_t>(result->at(4U));
    return true;
}

std::optional<bool> transfer_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& source,
    const std::size_t source_slot, const std::uint8_t item_code,
    RunnerRecordFields& destination, const std::size_t destination_slot) {
    if (source_slot >= source.inventory_item_codes.size() ||
        destination_slot >= destination.inventory_item_codes.size()) {
        return false;
    }
    std::vector<std::int64_t> arguments{
        static_cast<std::int64_t>(source_slot), item_code,
        static_cast<std::int64_t>(destination_slot),
        source.equipped_inventory_slot, source.equipped_item_code,
        source.ammo_rounds, source.equipped_armor_index, 0, 0};
    append_inventory_view(arguments, source);
    append_inventory_view(arguments, destination);
    const auto result = scripts.call_integers(
        "menu.rules.inventory_source", "transfer_source_item", arguments);
    if (!result.has_value() || result->empty()) return std::nullopt;
    if (result->at(0U) == 0) return false;
    if (result->at(0U) != 1 || result->size() != 8U ||
        result->at(1U) < -1 || result->at(1U) > 7 ||
        result->at(2U) < 0 || result->at(2U) > 0xFF ||
        result->at(3U) < 0 || result->at(3U) > 0xFF ||
        result->at(4U) < 0 || result->at(4U) > 0xFF ||
        result->at(5U) <= 0 || result->at(5U) > 0xFF ||
        result->at(6U) < 0 || result->at(6U) > 0xFF ||
        result->at(7U) < 0 || result->at(7U) > 1) {
        return std::nullopt;
    }
    source.inventory_item_codes[source_slot] = 0U;
    source.inventory_phase_bytes[source_slot] = 0U;
    source.inventory_newly_purchased_firearms[source_slot] = 0U;
    source.equipped_inventory_slot = static_cast<std::int8_t>(result->at(1U));
    source.equipped_item_code = static_cast<std::uint8_t>(result->at(2U));
    source.ammo_rounds = static_cast<std::uint8_t>(result->at(3U));
    source.equipped_armor_index = static_cast<std::uint8_t>(result->at(4U));
    destination.inventory_item_codes[destination_slot] =
        static_cast<std::uint8_t>(result->at(5U));
    destination.inventory_phase_bytes[destination_slot] =
        static_cast<std::uint8_t>(result->at(6U));
    destination.inventory_newly_purchased_firearms[destination_slot] =
        static_cast<std::uint8_t>(result->at(7U));
    return true;
}

std::optional<InventorySourceItemProfile> inspect_inventory_source_item(
    scripting::GameScriptRuntime& scripts, const std::uint8_t item_code,
    const bool pending_medical) {
    const auto result = scripts.call_integers(
        "menu.rules.inventory_source", "inspect_source_item",
        {item_code, pending_medical ? 1 : 0});
    if (!result.has_value() || result->size() != 4U ||
        result->at(0U) < 1 || result->at(0U) > 4 ||
        result->at(1U) < 0 || result->at(1U) > 1 ||
        result->at(2U) < 0 || result->at(2U) > 1 ||
        result->at(3U) < 0 || result->at(3U) > 5) return std::nullopt;
    const auto combat_action = result->at(0U) == 3 && result->at(3U) == 4
        ? FieldCombatActionKind::weapon_ammo
        : result->at(0U) == 3 && result->at(3U) == 5
            ? FieldCombatActionKind::throwable
            : FieldCombatActionKind::unsupported;
    return InventorySourceItemProfile{
        static_cast<SelectedItemBranch>(result->at(0U) - 1),
        result->at(0U) == 1
            ? static_cast<FirstAidItemEffect>(result->at(3U))
            : FirstAidItemEffect::none,
        combat_action,
        result->at(1U) != 0, result->at(2U) != 0};
}

std::optional<bool> can_trade_inventory_source_item(
    scripting::GameScriptRuntime& scripts, const std::uint8_t item_code,
    const bool selling) {
    const auto item = inspect_inventory_source_item(scripts, item_code, false);
    if (!item.has_value()) return std::nullopt;
    return selling ? item->sellable : item->tradeable;
}

std::optional<EquipmentMutation> toggle_inventory_source_equipment(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    const std::size_t selected_slot, const std::uint8_t item_code) {
    if (selected_slot >= runner.inventory_item_codes.size()) return std::nullopt;
    std::vector<std::int64_t> arguments{
        static_cast<std::int64_t>(selected_slot), item_code,
        runner.equipped_inventory_slot, runner.equipped_item_code,
        runner.ammo_rounds, runner.equipped_armor_index,
        runner.inventory_phase_bytes[selected_slot],
        runner.inventory_newly_purchased_firearms[selected_slot]};
    const auto result = scripts.call_integers(
        "menu.rules.inventory_source", "toggle_source_equipment", arguments);
    if (!result.has_value() || result->size() != 7U ||
        result->at(0U) < 1 || result->at(0U) > 6 ||
        result->at(1U) < -1 || result->at(1U) > 7 ||
        result->at(2U) < 0 || result->at(2U) > 0xFF ||
        result->at(3U) < 0 || result->at(3U) > 0xFF ||
        result->at(4U) < 0 || result->at(4U) > 0xFF ||
        result->at(5U) < 0 || result->at(5U) > 0xFF ||
        result->at(6U) < 0 || result->at(6U) > 1) {
        return std::nullopt;
    }
    runner.equipped_inventory_slot = static_cast<std::int8_t>(result->at(1U));
    runner.equipped_item_code = static_cast<std::uint8_t>(result->at(2U));
    runner.ammo_rounds = static_cast<std::uint8_t>(result->at(3U));
    runner.equipped_armor_index = static_cast<std::uint8_t>(result->at(4U));
    runner.inventory_phase_bytes[selected_slot] =
        static_cast<std::uint8_t>(result->at(5U));
    runner.inventory_newly_purchased_firearms[selected_slot] =
        static_cast<std::uint8_t>(result->at(6U));
    return static_cast<EquipmentMutation>(result->at(0U));
}

void FieldSceneRuntime::dispatch_command_overview_inventory_action(
    const InventoryActionResult& result) {
    if (!result.item.has_value() || !result.choice.has_value()) {
        source_boundary("field.command_overview.inventory_action.missing_dispatch");
        command_overview_inventory_action_active_ = false;
        command_overview_selected_inventory_item_.reset();
        return;
    }

    command_overview_selected_inventory_item_ = result.item;
    const auto source_choice = static_cast<std::uint8_t>(*result.choice);
    if (source_choice < 2U) {
        source_boundary(
            "field.command_overview.inventory_action.choice_unresolved");
        command_overview_inventory_action_active_ = false;
        command_overview_selected_inventory_item_.reset();
        return;
    }
    const auto choice_index = static_cast<std::size_t>(source_choice - 2U);
    if (choice_index >=
        field_menu_text_.inventory_action_choice_ids.size()) {
        source_boundary(
            "field.command_overview.inventory_action.choice_unresolved");
        command_overview_inventory_action_active_ = false;
        command_overview_selected_inventory_item_.reset();
        return;
    }
    const auto& choice_id =
        field_menu_text_.inventory_action_choice_ids[choice_index];
    if (choice_id == "equip_or_use") {
        const auto item = inspect_inventory_source_item(
            game_scripts_, result.item->item_code, true);
        if (!item.has_value()) {
            failure_ = game_scripts_.failure();
            command_overview_inventory_action_active_ = false;
            command_overview_selected_inventory_item_.reset();
            return;
        }
        if (item->branch == SelectedItemBranch::weapon_or_gear ||
            item->branch == SelectedItemBranch::armor) {
            const auto mutation = toggle_inventory_source_equipment(
                game_scripts_, active_runner_record(), result.item->slot,
                result.item->item_code);
            if (!mutation.has_value()) {
                failure_ = game_scripts_.failure();
                source_boundary(
                    "field.command_overview.inventory_action.equipment_script_failed");
            } else if (*mutation == EquipmentMutation::invalid_selection ||
                       *mutation == EquipmentMutation::rejected_item_action) {
                source_boundary(
                    "field.command_overview.inventory_action.equipment_rejected");
            } else {
                source_boundary(
                    "field.command_overview.inventory_action.equipment_mutated");
                refresh_field_hud_runner_slot();
                refresh_command_overview_combat_bars();
                refresh_command_overview_item_detail();
            }
        } else if (item->branch == SelectedItemBranch::first_aid) {
            begin_command_overview_first_aid();
            // First Aid spans multiple controller frames, so its target and
            // result states retain the selected slot until the nested menu
            // returns. Other one-shot item actions clear it below.
            command_overview_inventory_action_active_ = false;
            return;
        } else if (item->branch == SelectedItemBranch::automatic_use) {
            command_overview_automatic_use_state_ =
                CommandOverviewAutomaticUseState::result_wait;
            command_overview_inventory_action_active_ = false;
            source_boundary(
                "field.command_overview.inventory_action.automatic_use_opened");
            return;
        }
        command_overview_inventory_action_active_ = false;
        command_overview_selected_inventory_item_.reset();
        return;
    }

    if (choice_id == "discard") {
        if (!remove_inventory_source_item(
                game_scripts_, active_runner_record(), result.item->slot,
                true, true).value_or(false)) {
            command_overview_action_message_ =
                CommandOverviewActionMessage::cannot_discard;
            command_overview_inventory_action_active_ = false;
            source_boundary(
                "field.command_overview.inventory_action.discard_rejected");
            return;
        }
        // ROM 0x12634 enters the source two-choice prompt before 0x1275C
        // clears possession. The converted MenuConfirmationState is retained
        // as typed host state; this is advanced one source frame at a time in
        // the Qt loop instead of blocking the event loop.
        command_overview_discard_confirmation_ = MenuConfirmationState{};
        command_overview_discard_confirmation_active_ = true;
        command_overview_inventory_action_active_ = true;
        source_boundary(
            "field.command_overview.inventory_action.discard_confirmation_opened");
        return;
    }

    if (choice_id == "trade") {
        const auto tradeable = can_trade_inventory_source_item(
            game_scripts_, result.item->item_code);
        if (!tradeable.has_value()) {
            failure_ = game_scripts_.failure();
            command_overview_inventory_action_active_ = false;
            command_overview_selected_inventory_item_.reset();
            return;
        }
        if (!*tradeable) {
            command_overview_action_message_ =
                CommandOverviewActionMessage::cannot_trade;
            command_overview_inventory_action_active_ = false;
            source_boundary(
                "field.command_overview.inventory_action.trade_rejected");
            return;
        }

        std::array<bool, kInventoryTradePartySlotCount> active_slots{};
        for (std::size_t slot = 0; slot < active_slots.size(); ++slot) {
            active_slots[slot] = field_party_roster_.slot_active(slot);
        }
        const auto trade = begin_inventory_trade(
            field_party_roster_.records(), active_slots,
            field_party_roster_.active_slot(), *result.item,
            command_overview_inventory_trade_);
        command_overview_inventory_action_active_ = false;
        if (trade.event == InventoryTradeEvent::no_recipient) {
            command_overview_selected_inventory_item_.reset();
            source_boundary(
                "field.command_overview.inventory_action.trade_no_recipient");
            return;
        }
        if (trade.event != InventoryTradeEvent::recipient_opened) {
            command_overview_selected_inventory_item_.reset();
            source_boundary(
                "field.command_overview.inventory_action.trade_open_failed");
            return;
        }
        source_boundary(
            trade.recipient_inventory_full
                ? "field.command_overview.inventory_action.trade_recipient_full"
                : "field.command_overview.inventory_action.trade_recipient_opened");
        return;
    }

    if (choice_id != "cancel") {
        source_boundary(
            "field.command_overview.inventory_action.choice_unresolved");
    }
    command_overview_inventory_action_active_ = false;
    command_overview_selected_inventory_item_.reset();
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
