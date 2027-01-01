#pragma once

#include "shadowrun_ghidra/session/runner_record_access_conversion.hpp"
#include "shadowrun_ghidra/menus/inventory_action_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <optional>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

enum class EquipmentMutation : std::uint8_t {
    no_change,
    equipped,
    unequipped,
    armor_equipped,
    armor_unequipped,
    rejected_item_action,
    invalid_selection,
};

enum class SelectedItemBranch : std::uint8_t {
    first_aid,
    automatic_use,
    weapon_or_gear,
    armor,
};

inline void append_inventory_view(std::vector<std::int64_t>& arguments,
                                  const RunnerRecordFields& runner) {
    arguments.insert(arguments.end(), runner.inventory_item_codes.begin(),
                     runner.inventory_item_codes.end());
    arguments.insert(arguments.end(), runner.inventory_phase_bytes.begin(),
                     runner.inventory_phase_bytes.end());
    arguments.insert(
        arguments.end(), runner.inventory_newly_purchased_firearms.begin(),
        runner.inventory_newly_purchased_firearms.end());
}

void apply_inventory_source_view(
    RunnerRecordFields& runner,
    const std::array<std::uint8_t, 8>& item_codes,
    const std::array<std::uint8_t, 8>& item_phases,
    const std::array<std::uint8_t, 8>* purchase_flags = nullptr);

enum class InventorySourcePurchaseResult : std::uint8_t {
    purchased,
    insufficient_funds,
    inventory_full,
};

inline std::optional<std::vector<std::int64_t>>
request_inventory_source_purchase(
    scripting::GameScriptRuntime& scripts, const RunnerRecordFields& runner,
    std::optional<std::uint32_t>& funds, const std::uint8_t item_code,
    const std::uint8_t phase, const std::uint32_t price) {
    std::vector<std::int64_t> arguments{
        item_code, phase, funds.value_or(0U), price, funds.has_value() ? 1 : 0};
    arguments.insert(arguments.end(), runner.inventory_item_codes.begin(),
                     runner.inventory_item_codes.end());
    return scripts.call_integers(
        "menu.rules.inventory_source", "purchase_item", arguments);
}

std::optional<InventorySourcePurchaseResult> apply_inventory_source_purchase(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::optional<std::uint32_t>& funds, std::uint8_t item_code,
    std::uint8_t phase, std::uint32_t price);

std::optional<bool> consume_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::uint8_t item_code,
    std::optional<std::size_t> selected_slot = std::nullopt);

std::optional<bool> remove_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::size_t slot, bool discard, bool preview);

std::optional<bool> transfer_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& source,
    std::size_t source_slot, std::uint8_t item_code,
    RunnerRecordFields& destination, std::size_t destination_slot);

std::optional<SelectedItemBranch> classify_inventory_source_item(
    scripting::GameScriptRuntime& scripts, std::uint8_t item_code,
    bool pending_medical);

std::optional<bool> can_trade_inventory_source_item(
    scripting::GameScriptRuntime& scripts, std::uint8_t item_code);

std::optional<EquipmentMutation> toggle_inventory_source_equipment(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::size_t selected_slot, std::uint8_t item_code);

} // namespace shadowrun::ghidra_conversion::qt_runtime
